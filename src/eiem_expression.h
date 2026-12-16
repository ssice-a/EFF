#pragma once
#include <string>
#include <memory>
#include <unordered_map>
#include <cctype>
#include <cstdlib>
#include <cerrno>
#include <cmath>
#include <vector>
#include <stdexcept>
#include <algorithm>
#include <iterator>

using EiemVariables = std::unordered_map<std::string, double>;

struct EiemExpression {
  // Binary controls.effres persists Op values 0..Modulo directly on disk;
  // never reorder or insert before Lerp — append new AST ops before Truth.
  enum Op { Number = 0, Variable = 1, Not = 2, Negative = 3,
            Equal = 4, NotEqual = 5, Less = 6, LessEqual = 7,
            Greater = 8, GreaterEqual = 9, And = 10, Or = 11,
            Add = 12, Subtract = 13, Multiply = 14, Divide = 15, Modulo = 16,
            Min = 17, Max = 18, Clamp = 19, Lerp = 20,
            Abs = 21, Sqrt = 22, Smoothstep = 23,
            Truth = 24, JumpFalse = 25, JumpTrue = 26 } op = Number;
  static_assert(Equal == 4 && NotEqual == 5 && And == 10 && Or == 11 && Modulo == 16 && Lerp == 20,
                "EiemExpression::Op wire values 0..Lerp are persisted in binary controls.effres");
  double number = 0;
  std::string variable;
  size_t localSlot=size_t(-1);
  std::shared_ptr<EiemExpression> left, right, third;

  // Last-reference releases drain an intrusive queue. Long expressions never
  // recurse through shared_ptr destruction and need no extra release allocation.
  static std::shared_ptr<EiemExpression> Make() {
    return std::shared_ptr<EiemExpression>(new EiemExpression, Release);
  }

 private:
  struct Instruction { Op op; size_t operand=0; double number=0; };
  std::vector<Instruction> code_;
  size_t stackSize_=0;
  EiemExpression* releaseNext_ = nullptr;
  static void Release(EiemExpression* node) noexcept {
    thread_local EiemExpression* pending = nullptr;
    thread_local bool draining = false;
    node->releaseNext_ = pending; pending = node;
    if (draining) return;
    draining = true;
    while (pending) {
      auto current = pending; pending = current->releaseNext_;
      delete current;
    }
    draining = false;
  }

 public:

  template<class Root,class Visit> static void VisitTree(Root* root,const Visit& visit) {
    std::vector<Root*> pending{root};
    while(!pending.empty()) {
      auto node=pending.back();
      pending.pop_back();
      visit(*node);
      if(node->third)pending.push_back(node->third.get());
      if(node->right)pending.push_back(node->right.get());
      if(node->left)pending.push_back(node->left.get());
    }
  }
  template<class Visit> void VisitNodes(const Visit& visit) const {VisitTree(this,visit);}
  template<class Visit> void VisitNodes(const Visit& visit) {VisitTree(this,visit);}
  static double Calculate(Op op, double lhs, double rhs, double third=0) {
    double result;
    switch(op) {
      case Not:return !lhs;
      case Negative:return -lhs;
      case Abs:return std::abs(lhs);
      case Sqrt:if(lhs<0)throw std::runtime_error("expression sqrt of negative number");return std::sqrt(lhs);
      case And:case Or:case Truth:return bool(rhs);
      case Equal:return lhs==rhs;
      case NotEqual:return lhs!=rhs;
      case Less:return lhs<rhs;
      case LessEqual:return lhs<=rhs;
      case Greater:return lhs>rhs;
      case GreaterEqual:return lhs>=rhs;
      case Add:result=lhs+rhs;break;
      case Subtract:result=lhs-rhs;break;
      case Multiply:result=lhs*rhs;break;
      case Divide:if(rhs==0)throw std::runtime_error("expression division by zero");result=lhs/rhs;break;
      case Modulo:if(rhs==0)throw std::runtime_error("expression modulo by zero");result=std::fmod(lhs,rhs);break;
      case Min:return (std::min)(lhs,rhs);
      case Max:return (std::max)(lhs,rhs);
      case Clamp:
        if(rhs>third)throw std::runtime_error("clamp minimum exceeds maximum");
        return std::clamp(lhs,rhs,third);
      case Lerp:result=lhs+(rhs-lhs)*third;break;
      case Smoothstep: {
        if(lhs==rhs)return third>=rhs?1.0:0.0;
        const double t=std::clamp((third-lhs)/(rhs-lhs),0.0,1.0);
        return t*t*(3.0-2.0*t);
      }
      default:throw std::logic_error("invalid expression opcode");
    }
    if(!std::isfinite(result))throw std::runtime_error("expression result is nonfinite");
    return result;
  }

  template<class Index> void CompileSlots(const Index& index) {
    struct Frame { const EiemExpression* node; unsigned phase=0; size_t jump=0; };
    std::vector<Frame> pending{{this}};
    size_t depth=0;
    code_.clear();
    stackSize_=0;
    while(!pending.empty()) {
      auto& frame=pending.back();
      const auto node=frame.node;
      const auto operation=node->op;
      if(operation==Number||operation==Variable) {
        code_.push_back({operation,operation==Variable?index(*node):0,node->number});
        stackSize_=(std::max)(stackSize_,++depth);
      } else if(frame.phase==0) {
        frame.phase=1;
        pending.push_back({node->left.get()});
        continue;
      } else if(frame.phase==1&&node->right) {
        if(operation==And||operation==Or) {
          frame.jump=code_.size();
          code_.push_back({operation==And?JumpFalse:JumpTrue});
          --depth;
        }
        frame.phase=2;
        pending.push_back({node->right.get()});
        continue;
      } else if(frame.phase==2&&node->third) {
        frame.phase=3;
        pending.push_back({node->third.get()});
        continue;
      } else if(operation==And||operation==Or) {
        code_.push_back({Truth});
        code_[frame.jump].operand=code_.size();
      } else {
        code_.push_back({operation});
        depth-=frame.phase-1;
      }
      pending.pop_back();
    }
  }

  bool Validate(const EiemVariables &variables, std::string &error) const {
    std::vector<const EiemExpression*> pending{this};
    while(!pending.empty()) {
      auto node=pending.back();pending.pop_back();
      if(node->op==Variable&&!variables.count(node->variable)){
        error="Undeclared variable: "+node->variable;return false;
      }
      if(node->right)pending.push_back(node->right.get());
      if(node->left)pending.push_back(node->left.get());
      if(node->third)pending.push_back(node->third.get());
    }
    return true;
  }
  template<class Read> double EvaluateWith(const Read& read) const {
    if (op == Number) return number;
    if (op == Variable) return read(*this);
    struct Frame {const EiemExpression* node;unsigned phase=0;double lhs=0,rhs=0;};
    thread_local std::vector<Frame> stack;stack.clear();stack.push_back({this});double value=0;
    while(!stack.empty()) {
      auto& frame=stack.back();auto node=frame.node;
      if(node->op==Number||node->op==Variable){value=node->op==Number?node->number:read(*node);stack.pop_back();continue;}
      if(frame.phase==0){frame.phase=1;stack.push_back({node->left.get()});continue;}
      if(frame.phase==1){
        if(node->op==Not||node->op==Negative||node->op==Abs||node->op==Sqrt){
          value=Calculate(node->op,value,0);stack.pop_back();continue;
        }
        if((node->op==And&&!value)||(node->op==Or&&value)){value=node->op==Or;stack.pop_back();continue;}
        frame.lhs=value;frame.phase=2;stack.push_back({node->right.get()});continue;
      }
      if(frame.phase==2&&node->third) {
        frame.rhs=value;frame.phase=3;stack.push_back({node->third.get()});continue;
      }
      value=node->third?Calculate(node->op,frame.lhs,frame.rhs,value):Calculate(node->op,frame.lhs,value);
      stack.pop_back();
    }
    return value;
  }
  double Evaluate(const EiemVariables& variables) const {
    return EvaluateWith([&](const EiemExpression& node){return variables.at(node.variable);});
  }
  bool Indexed() const {return !code_.empty();}
  template<class Read> double EvaluateIndexed(const Read& read) const {
    const auto& first=code_.front();
    if(code_.size()==1)return first.op==Number?first.number:read(first.operand);
    double inlineStack[16];
    auto values=inlineStack;
    if(stackSize_>std::size(inlineStack)) {
      thread_local std::vector<double> large;
      large.resize(stackSize_);
      values=large.data();
    }
    size_t count=0;
    for(size_t pc=0;pc<code_.size();) {
      const auto& n=code_[pc++];
      switch(n.op) {
        case Number:values[count++]=n.number;break;
        case Variable:values[count++]=read(n.operand);break;
        case JumpFalse:case JumpTrue:
          if(bool(values[count-1])==(n.op==JumpTrue)) {
            values[count-1]=n.op==JumpTrue;
            pc=n.operand;
          }else --count;
          break;
        case Truth:values[count-1]=bool(values[count-1]);break;
        case Not:values[count-1]=!values[count-1];break;
        case Negative:values[count-1]=-values[count-1];break;
        case Abs:case Sqrt:
          values[count-1]=Calculate(n.op,values[count-1],0);
          break;
        case Clamp:case Lerp:case Smoothstep:
          count-=2;
          values[count-1]=Calculate(n.op,values[count-1],values[count],values[count+1]);
          break;
        default:
          --count;
          values[count-1]=Calculate(n.op,values[count-1],values[count]);
          break;
      }
    }
    return values[0];
  }
  double EvaluateSlots(const std::vector<double>& values) const {
    return EvaluateIndexed([&](size_t slot){return values[slot];});
  }
};

static bool EiemVariableName(const std::string &name) {
  if (name.size() < 2 || name[0] != '$' ||
      !(std::isalpha((unsigned char)name[1]) || name[1] == '_')) return false;
  for (size_t i = 2; i < name.size(); ++i)
    if (!(std::isalnum((unsigned char)name[i]) || name[i] == '_')) return false;
  return true;
}

static bool EiemNumber(const std::string &text, double *out) {
  if (text == "true") { *out = 1; return true; }
  if (text == "false") { *out = 0; return true; }
  char *end = nullptr;
  errno = 0;
  double n = std::strtod(text.c_str(), &end);
  if (errno || end == text.c_str() || *end || !std::isfinite(n)) return false;
  *out = n;
  return true;
}

// Small precedence parser. Syntax is parsed once; evaluating it never calls Unity.
class EiemExpressionParser {
  using Node = std::shared_ptr<EiemExpression>;
  struct Operator {
    const char* text;int precedence;EiemExpression::Op op;bool unary=false;
    size_t base=0, commas=0, arity=0;
  };
  const std::string &text_;size_t pos_=0;std::string &error_;
  std::vector<Node> values_;std::vector<Operator> operators_;
  const EiemVariables* context_ = nullptr;
  bool functions_ = false;
  void Space(){while(pos_<text_.size()&&std::isspace((unsigned char)text_[pos_]))++pos_;}
  Node Fail(){error_="Invalid expression at column "+std::to_string(pos_+1);return nullptr;}
  bool Reduce(){
    auto op=operators_.back();operators_.pop_back();if(values_.size()<(op.unary?1u:2u))return false;
    if(op.unary&&op.text[0]=='+')return true;
    auto node=EiemExpression::Make();node->op=op.op;
    if(!op.unary){node->right=values_.back();values_.pop_back();}
    node->left=values_.back();values_.back()=node;return true;
  }
  Node Operand(){
    auto node=EiemExpression::Make();char c=text_[pos_];
    if(c=='$'||c=='_'||std::isalpha((unsigned char)c)){
      auto start=pos_++;while(pos_<text_.size()&&(std::isalnum((unsigned char)text_[pos_])||
        text_[pos_]=='_'||(c!='$'&&text_[pos_]=='.')))++pos_;
      auto token=text_.substr(start,pos_-start);
      Space();
      if(functions_&&pos_<text_.size()&&text_[pos_]=='(') {
        using E=EiemExpression;
        static constexpr Operator functions[]={
          {"abs",0,E::Abs,false,0,0,1},{"sqrt",0,E::Sqrt,false,0,0,1},
          {"min",0,E::Min,false,0,0,2},{"max",0,E::Max,false,0,0,2},
          {"clamp",0,E::Clamp,false,0,0,3},{"lerp",0,E::Lerp,false,0,0,3},
          {"smoothstep",0,E::Smoothstep,false,0,0,3}};
        for(const auto& function:functions)if(token==function.text) {
          auto call=function;
          call.text="(";call.base=values_.size();
          operators_.push_back(call);
          ++pos_;
          return {};
        }
        return Fail();
      }
      if(token=="true"||token=="false")node->number=token=="true";
      else if(EiemVariableName(token)||(context_&&context_->count(token))){
        node->op=EiemExpression::Variable;node->variable=token;
      }else return Fail();
    }else{
      char* end=nullptr;errno=0;node->number=std::strtod(text_.c_str()+pos_,&end);
      if(errno||end==text_.c_str()+pos_||!std::isfinite(node->number))return Fail();pos_=size_t(end-text_.c_str());
    }return node;
  }
 public:
  EiemExpressionParser(const std::string& text,std::string& error,const EiemVariables* context=nullptr,bool functions=false)
    :text_(text),error_(error),context_(context),functions_(functions){}
  Node Parse(){
    static const Operator binary[]={{"||",1,EiemExpression::Or},{"&&",2,EiemExpression::And},
      {"==",3,EiemExpression::Equal},{"!=",3,EiemExpression::NotEqual},{"<=",4,EiemExpression::LessEqual},
      {">=",4,EiemExpression::GreaterEqual},{"<",4,EiemExpression::Less},{">",4,EiemExpression::Greater},
      {"+",5,EiemExpression::Add},{"-",5,EiemExpression::Subtract},{"*",6,EiemExpression::Multiply},
      {"/",6,EiemExpression::Divide},{"%",6,EiemExpression::Modulo}};
    error_.clear();
    bool primary=true;
    for(;;){Space();if(pos_==text_.size())break;char c=text_[pos_];
      if(primary){
        if(c=='('){operators_.push_back({"(",0,EiemExpression::Number});++pos_;continue;}
        if(c=='!'||c=='-'||c=='+'){operators_.push_back({c=='!'?"!":c=='-'?"-":"+",7,c=='!'?EiemExpression::Not:EiemExpression::Negative,true});++pos_;continue;}
        auto value=Operand();
        if(!value){if(!error_.empty())return {};continue;}
        values_.push_back(value);primary=false;continue;
      }
      if(c==')'||c==','){
        while(!operators_.empty()&&operators_.back().text[0]!='(')if(!Reduce())return Fail();
        if(operators_.empty())return Fail();
        auto& group=operators_.back();
        if(c==',') {
          if(!group.arity||++group.commas>=group.arity||values_.size()!=group.base+group.commas)return Fail();
          primary=true;
        } else {
          if(group.arity) {
            if(group.commas+1!=group.arity||values_.size()!=group.base+group.arity)return Fail();
            auto call=EiemExpression::Make();
            call->op=group.op;
            call->left=values_[group.base];
            if(group.arity>=2)call->right=values_[group.base+1];
            if(group.arity==3)call->third=values_.back();
            values_.resize(group.base);
            values_.push_back(std::move(call));
          }
          operators_.pop_back();
        }
        ++pos_;continue;
      }
      const Operator* selected=nullptr;
      for(const auto& op:binary)if(text_.compare(pos_,std::char_traits<char>::length(op.text),op.text)==0){selected=&op;break;}
      if(!selected)return Fail();
      while(!operators_.empty()&&operators_.back().precedence>=selected->precedence)if(!Reduce())return Fail();
      operators_.push_back(*selected);pos_+=std::char_traits<char>::length(selected->text);primary=true;
    }
    if(primary)return Fail();
    while(!operators_.empty()){if(operators_.back().text[0]=='('||!Reduce())return Fail();}
    return values_.size()==1?values_.front():Fail();
  }
};
