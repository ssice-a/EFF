#pragma once
#include "eiem_control_panel.h"
#include "eiem_gui_images.h"
#include "../deps/imgui/imgui.h"
#include "../deps/imgui/imgui_impl_win32.h"
#include "../deps/imgui/imgui_impl_dx11.h"
#include <d3d11.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <limits>
#include <set>
#include <sstream>
#include <fstream>
#if defined(EIEM_STATIC_RUNTIME)
#pragma comment(lib,"bin/imgui-static/eiem_imgui.lib")
#pragma comment(lib,"bin/imgui-static/eiem_lua.lib")
#else
#pragma comment(lib,"bin/imgui/eiem_imgui.lib")
#pragma comment(lib,"bin/imgui/eiem_lua.lib")
#endif
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"gdi32.lib")
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

// Only the UI thread owns ImGui and its offscreen D3D device. GDI paints the
// window without advertising a second game swap chain to process-wide hooks.
namespace EiemControlPanel {
class Window {
  template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
  Store& store;HWND hwnd=nullptr;bool shown=false,win32Ready=false,rendererReady=false;
  ImGuiContext* gui=nullptr;
  D3D_DRIVER_TYPE graphicsDriver=D3D_DRIVER_TYPE_WARP;
  Ptr<ID3D11Device> device;
  Ptr<ID3D11DeviceContext> context;
  Ptr<ID3D11Texture2D> surface,readback;
  Ptr<ID3D11RenderTargetView> target;
  UINT surfaceWidth=0,surfaceHeight=0;
  std::vector<uint32_t> pixels;
  BITMAPINFO bitmap{};
  bool paintFailed=false;
  bool drewIns=false,authorOnly=false;
  std::shared_ptr<const Snapshot> view;
  std::weak_ptr<const std::vector<EiemDirectory::Package>> shapeVisibilityGraph;
  std::map<std::string,std::set<std::string>> shapeVisibility;
  const std::set<std::string>* hiddenShapes=nullptr;
  EiemGuiImages customImages;
  EiemGuiState customState;
  struct CustomPanel {
    EiemLuaUi script;
    uint64_t session;
    ULONGLONG queueNoticeUntil=0;
    CustomPanel(const std::string& id,EiemGuiState& state,uint64_t serial):script(id,&state,serial),session(serial){}
  };
  std::map<std::string,CustomPanel> custom;
  // An empty error denotes the panel limit, whose message follows the UI language.
  std::map<std::string,std::string> customErrors;
  ULONGLONG insQueueNoticeUntil=0;
  UINT width=604,height=640;
  std::exception_ptr pendingError;
  bool layoutsDrawn=false,regionApplied=false;
  bool english=false,showSettings=false;
  std::string savedCharacter,selectedTab="appearance";
  std::string parameterPackage;
  bool restoreCharacter=false,restoreTab=false;
  ULONGLONG nextCharacterRestoreAt=0;
  UINT insWidth=604,insHeight=640;
  ULONGLONG saveLayoutAt=0;
  std::vector<RECT> appliedRegion;
  const char* Localized(const char* chinese,const char* translated) const {
    return english?translated:chinese;
  }
  void UpdateWindowTitle(){
    SetWindowTextW(hwnd,english?L"EFF Mod Controls":L"EFF Mod 控制");
  }
  const char* QueueFullMessage() const {
    return Localized(u8"操作队列已满，本次操作未提交。请稍后重试。","The command queue is full. Please try again.");
  }
  void RegisterInsSettings(){
    ImGuiSettingsHandler handler;
    handler.TypeName="EFF";
    handler.TypeHash=ImHashStr(handler.TypeName);
    handler.UserData=this;
    handler.ReadOpenFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,const char* name)->void*{
      return strcmp(name,"Ins")==0?settings->UserData:nullptr;
    };
    handler.ReadLineFn=[](ImGuiContext*,ImGuiSettingsHandler*,void* entry,const char* line){
      auto& panel=*static_cast<Window*>(entry);
      unsigned w=0,h=0;
      if(sscanf(line,"Size=%u,%u",&w,&h)==2&&w>=420&&h>=320&&w<=32767&&h<=32767){
        panel.insWidth=std::min(w,UINT(std::max(420,GetSystemMetrics(SM_CXMAXTRACK))));
        panel.insHeight=std::min(h,UINT(std::max(320,GetSystemMetrics(SM_CYMAXTRACK))));
      }
      if(strcmp(line,"Language=en")==0)panel.english=true;
      if(strcmp(line,"Language=zh-CN")==0)panel.english=false;
      if(strncmp(line,"CharacterHex=",13)==0){
        std::string hex=line+13,decoded;
        if(hex.size()<=8192&&hex.size()%2==0){
          auto digit=[](char c)->int {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;};
          bool valid=true;
          for(size_t i=0;i<hex.size();i+=2){int high=digit(hex[i]),low=digit(hex[i+1]);if(high<0||low<0){valid=false;break;}decoded.push_back(char(high*16+low));}
          if(valid){panel.savedCharacter=std::move(decoded);panel.restoreCharacter=true;}
        }
      }
      if(strncmp(line,"Tab=",4)==0){
        const std::string tab=line+4;
        if(tab=="appearance"||tab=="animation"||tab=="keys"||tab=="parameters"||tab=="author"){
          panel.selectedTab=tab=="author"?"parameters":tab;panel.restoreTab=true;
        }
      }
      if(strcmp(line,"Settings=1")==0)panel.showSettings=true;
      if(strcmp(line,"Settings=0")==0)panel.showSettings=false;
    };
    handler.WriteAllFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,ImGuiTextBuffer* output){
      const auto& panel=*static_cast<Window*>(settings->UserData);
      std::string hex;
      constexpr char digits[]="0123456789abcdef";
      for(unsigned char c:panel.savedCharacter){hex.push_back(digits[c>>4]);hex.push_back(digits[c&15]);}
      output->appendf("[EFF][Ins]\nSize=%u,%u\nLanguage=%s\nCharacterHex=%s\nTab=%s\nSettings=%d\n\n",
                      panel.insWidth,panel.insHeight,panel.english?"en":"zh-CN",hex.c_str(),
                      panel.selectedTab.c_str(),int(panel.showSettings));
    };
    ImGui::AddSettingsHandler(&handler);
  }
  void LoadGuiSettings(){
    if(store.guiSettingsPath.empty())return;
    std::ifstream input(store.guiSettingsPath,std::ios::binary|std::ios::ate);
    if(!input)return;
    const auto size=input.tellg();
    if(size<0||size>std::streamoff(1024*1024)){
      store.Report("stage=gui-settings-load reason=invalid-file");return;
    }
    std::string data(static_cast<size_t>(size),'\0');input.seekg(0);
    if(!data.empty()&&!input.read(data.data(),static_cast<std::streamsize>(size))){
      store.Report("stage=gui-settings-load reason=read-failed");return;
    }
    ImGui::LoadIniSettingsFromMemory(data.data(),data.size());
    customState.RememberLoadedWindowSettings();
    store.Report("stage=gui-settings-loaded bytes="+std::to_string(data.size()));
  }
  void SaveGuiSettings(){
    if(!gui||store.guiSettingsPath.empty())return;
    ImGui::GetIO().WantSaveIniSettings=false;
    saveLayoutAt=0;
    std::filesystem::path temporary;
    try{
      temporary=store.guiSettingsPath;
      temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
      size_t size=0;const char* data=ImGui::SaveIniSettingsToMemory(&size);
      {
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        output.write(data,static_cast<std::streamsize>(size));output.flush();
        if(!output)throw std::runtime_error("temporary settings write failed");
      }
      if(!MoveFileExW(temporary.c_str(),store.guiSettingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("settings replace failed win32="+std::to_string(GetLastError()));
    }catch(const std::exception& error){
      std::error_code ignored;
      if(!temporary.empty())std::filesystem::remove(temporary,ignored);
      store.Report(std::string("stage=gui-settings-save reason=")+error.what());
    }
  }
  void SetAuthorOnly(bool value){
    if(authorOnly==value)return;
    if(IsZoomed(hwnd))ShowWindow(hwnd,SW_RESTORE);
    authorOnly=value;
    const auto exStyle=DWORD(GetWindowLongPtrW(hwnd,GWL_EXSTYLE));
    const DWORD visible=DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE))&WS_VISIBLE;
    const DWORD style=visible|(authorOnly?WS_POPUP:insStyle);
    SetWindowLongPtrW(hwnd,GWL_STYLE,style);
    RECT outer{0,0,LONG(insWidth),LONG(insHeight)};
    AdjustWindowRectExForDpi(&outer,style,FALSE,exStyle,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,HWND_TOPMOST,0,0,outer.right-outer.left,outer.bottom-outer.top,
      SWP_NOMOVE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    if(!authorOnly)SetWindowRgn(hwnd,nullptr,TRUE);
    regionApplied=false;
  }
  void ApplyAuthorRegion(){
    if(!authorOnly||!gui)return;
    auto rects=customState.ActiveCustomRects();
    auto* notice=ImGui::FindWindowByName("##EFF command queue");
    if(notice&&notice->Active&&!notice->Hidden)rects.push_back(EiemGuiState::ClippedRect(*notice));
    if(regionApplied&&rects.size()==appliedRegion.size()&&std::equal(rects.begin(),rects.end(),appliedRegion.begin(),
       [](const RECT& a,const RECT& b){return EqualRect(&a,&b)!=FALSE;}))return;
    HRGN combined=CreateRectRgn(0,0,0,0);
    if(!combined)return;
    for(const auto& rect:rects){
      HRGN part=CreateRectRgn(rect.left,rect.top,rect.right,rect.bottom);
      if(!part)continue;
      CombineRgn(combined,combined,part,RGN_OR);DeleteObject(part);
    }
    if(SetWindowRgn(hwnd,combined,TRUE)){appliedRegion=std::move(rects);regionApplied=true;}
    else DeleteObject(combined);
  }
  void Check(HRESULT result,const char* stage) {
#ifdef EIEM_PANEL_TEST
    if(store.graphicsFailure){auto injected=store.graphicsFailure(stage);if(FAILED(injected))result=injected;}
#endif
    if(SUCCEEDED(result))return;
    std::ostringstream message;message<<"stage="<<stage<<" hr=0x"<<std::hex<<uint32_t(result);
    if(device)message<<" removed=0x"<<uint32_t(device->GetDeviceRemovedReason());
    throw std::runtime_error(message.str());
  }
  static constexpr UINT_PTR resizeTimer=1;
  static constexpr DWORD insStyle=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX;
  std::string holdPackage,holdName;
#ifdef EIEM_PANEL_TEST
  std::map<std::tuple<Action,std::string,std::string>,RECT> testItems;
  std::vector<std::tuple<int,int,bool>> testMouse;
  float testScrollMax=0;
  bool testCaptureBackground=false;
  UINT testBackgroundX=0,testBackgroundY=0,testBackgroundAlpha=0;
#endif
  void Item(Action action,const std::string& package,const std::string& name={}) {
#ifdef EIEM_PANEL_TEST
    auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
    testItems[{action,package,name}]={LONG(a.x),LONG(a.y),LONG(b.x),LONG(b.y)};
#else
    (void)action;(void)package;(void)name;
#endif
  }
  void StopHold() {
    if(!holdName.empty())Send(Action::Hold,holdPackage,holdName,0);
    holdPackage.clear();holdName.clear();
  }
  bool Send(Action action,const std::string& package,const std::string& name={},double value=0) {
    if(!view)return false;
    if(store.Submit({view->revision,view->scope,action,package,name,value}))return true;
    QueueFull(insQueueNoticeUntil,"insMod=",package);
    return false;
  }
  void QueueFull(ULONGLONG& noticeUntil,const char* source,const std::string& package) {
    const auto now=GetTickCount64();
    if(now>=noticeUntil)store.Report(std::string(source)+package+" reason=command-queue-full");
    noticeUntil=now+4000;
  }
  void DrawQueueNotice(bool ins) {
    const auto now=GetTickCount64();
    if(!(ins&&now<insQueueNoticeUntil)&&std::none_of(custom.begin(),custom.end(),[&](const auto& row){
      return now<row.second.queueNoticeUntil;
    }))return;
    ImGui::SetNextWindowPos({float(width)/2,12},ImGuiCond_Always,{.5f,0});
    if(ImGui::Begin("##EFF command queue",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_AlwaysAutoResize)){
      ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
      ImGui::TextUnformatted(QueueFullMessage());
    }
    ImGui::End();
  }
  int GripSize() const {return MulDiv(20,int(GetDpiForWindow(hwnd)),96);}
  static LRESULT CALLBACK Procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* self=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){self=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);self->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
    if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
    if(msg==WM_GETMINMAXINFO){
      RECT minimum{0,0,420,320};
      AdjustWindowRectExForDpi(&minimum,DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE)),FALSE,DWORD(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)),GetDpiForWindow(hwnd));
      auto info=reinterpret_cast<MINMAXINFO*>(lp);info->ptMinTrackSize={minimum.right-minimum.left,minimum.bottom-minimum.top};return 0;
    }
    if(msg==WM_NCHITTEST&&!self->authorOnly){
      auto hit=DefWindowProcW(hwnd,msg,wp,lp);if(hit!=HTCLIENT||IsZoomed(hwnd))return hit;
      POINT p{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};ScreenToClient(hwnd,&p);RECT client{};GetClientRect(hwnd,&client);
      if(p.x>=client.right-self->GripSize()&&p.y>=client.bottom-self->GripSize())return HTBOTTOMRIGHT;
      return hit;
    }
    // The native move/resize loop owns message dispatch until the drag ends.
    // Keep rendering here on the UI thread, including swap-chain resizing.
    if(msg==WM_ENTERSIZEMOVE){self->StopHold();SetTimer(hwnd,resizeTimer,16,nullptr);return 0;}
    if(msg==WM_EXITSIZEMOVE){KillTimer(hwnd,resizeTimer);return 0;}
    if(msg==WM_TIMER&&wp==resizeTimer){
      try{if(self->rendererReady)self->Tick();}catch(...){self->pendingError=std::current_exception();KillTimer(hwnd,resizeTimer);}
      return 0;
    }
    if(msg==WM_DESTROY)KillTimer(hwnd,resizeTimer);
    if(self->gui){ImGui::SetCurrentContext(self->gui);if(ImGui_ImplWin32_WndProcHandler(hwnd,msg,wp,lp))return 1;}
    if(msg==WM_CLOSE){self->store.Close();self->StopHold();self->Visible(false);return 0;}
    if(msg==WM_SIZE&&wp!=SIZE_MINIMIZED){
      self->width=LOWORD(lp);self->height=HIWORD(lp);
      if(!self->authorOnly&&wp==SIZE_RESTORED&&self->width>=420&&self->height>=320&&
         (self->insWidth!=self->width||self->insHeight!=self->height)){
        self->insWidth=self->width;self->insHeight=self->height;
        self->saveLayoutAt=GetTickCount64()+500;
      }
      return 0;
    }
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){self->Paint();return 0;}
    return DefWindowProcW(hwnd,msg,wp,lp);
  }
  static const char* DriverName(D3D_DRIVER_TYPE driver){return driver==D3D_DRIVER_TYPE_WARP?"warp":"hardware";}
  static D3D_DRIVER_TYPE OtherDriver(D3D_DRIVER_TYPE driver){
    return driver==D3D_DRIVER_TYPE_WARP?D3D_DRIVER_TYPE_HARDWARE:D3D_DRIVER_TYPE_WARP;
  }
  void Graphics(D3D_DRIVER_TYPE driver) {
    store.Report(std::string("stage=device-create backend=gdi driver=")+DriverName(driver));
    Check(D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context),"device-create");
  }
  void ReleaseGraphics() {
    custom.clear();
    customImages.Clear();
    if(gui)ImGui::SetCurrentContext(gui);
    if(rendererReady){ImGui_ImplDX11_Shutdown();rendererReady=false;}
    if(context){context->ClearState();}
    target.Reset();readback.Reset();surface.Reset();context.Reset();device.Reset();
  }
  void RenderTarget() {
    if(target&&surfaceWidth==width&&surfaceHeight==height)return;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=width;desc.Height=height;desc.MipLevels=1;desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    Ptr<ID3D11Texture2D> nextSurface,nextReadback;
    Ptr<ID3D11RenderTargetView> nextTarget;
    Check(device->CreateTexture2D(&desc,nullptr,&nextSurface),"offscreen-texture");
    Check(device->CreateRenderTargetView(nextSurface.Get(),nullptr,&nextTarget),"render-target");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    Check(device->CreateTexture2D(&desc,nullptr,&nextReadback),"readback-texture");
    pixels.resize(size_t(width)*height);
    bitmap={};bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth=LONG(width);bitmap.bmiHeader.biHeight=-LONG(height);
    bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;
    target=std::move(nextTarget);surface=std::move(nextSurface);readback=std::move(nextReadback);
    surfaceWidth=width;surfaceHeight=height;
  }
  void ReadFrame(){
    context->OMSetRenderTargets(0,nullptr,nullptr);
    context->CopyResource(readback.Get(),surface.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const auto result=context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped);
    struct Unmap {
      ID3D11DeviceContext* context;
      ID3D11Texture2D* texture;
      ~Unmap(){if(texture)context->Unmap(texture,0);}
    } unmap{context.Get(),SUCCEEDED(result)?readback.Get():nullptr};
    Check(result,"frame-readback");
    const auto stride=size_t(surfaceWidth)*sizeof(uint32_t);
    if(!mapped.pData||mapped.RowPitch<stride)throw std::runtime_error("stage=frame-readback reason=invalid-row-pitch");
    const auto* source=static_cast<const unsigned char*>(mapped.pData);
    for(UINT y=0;y<surfaceHeight;++y)
      std::memcpy(pixels.data()+size_t(y)*surfaceWidth,source+size_t(y)*mapped.RowPitch,stride);
  }
  void Paint(){
    PAINTSTRUCT paint{};
    const auto dc=BeginPaint(hwnd,&paint);
    if(dc&&!pixels.empty()){
      const auto rows=StretchDIBits(dc,0,0,int(surfaceWidth),int(surfaceHeight),0,0,int(surfaceWidth),int(surfaceHeight),
        pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
      paintFailed=rows==int(GDI_ERROR);
    }
    EndPaint(hwnd,&paint);
  }
  static std::string Label(const EiemDirectory::Package& p){return ModLabel(p);}
  static bool EffectToggle(const EiemDirectory::Package& p,const std::string& variable){
    return std::any_of(p.effects.begin(),p.effects.end(),[&](const auto& row){return row.second.variable==variable;});
  }
  bool SliderWithNumber(const char* label,double& value,double low,double high,
                        const char* format,Action action,const std::string& package,const std::string& name){
    ImGui::TextWrapped("%s",label);
    // ImGui asserts outside this range. The numeric input still supports the
    // author's full domain and uses the usual runtime validation.
    constexpr double sliderLimit=std::numeric_limits<double>::max()/2.0;
    const bool canSlide=low>=-sliderLimit&&high<=sliderLimit;
    float inputWidth=-1.f;
    bool changed=false;
    if(canSlide){
      const float width=ImGui::GetContentRegionAvail().x;
      const float numberWidth=ImGui::CalcTextSize("-0.000000").x+2*ImGui::GetStyle().FramePadding.x;
      const float spacing=ImGui::GetStyle().ItemSpacing.x;
      const bool inlineNumber=width>=2*numberWidth+spacing;
      ImGui::SetNextItemWidth(inlineNumber?width-numberWidth-spacing:-1.f);
      changed=ImGui::SliderScalar("##slider",ImGuiDataType_Double,&value,&low,&high,format,ImGuiSliderFlags_NoInput);
      Item(action,package,name);
      if(inlineNumber){ImGui::SameLine();inputWidth=numberWidth;}
    }
    ImGui::SetNextItemWidth(inputWidth);
    const bool typed=ImGui::InputDouble("##number",&value,0,0,"%.9g");
    Item(action,package,name+"##number");
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",Localized(u8"直接输入数值","Enter a value"));
    return typed||changed;
  }
  void Parameter(const EiemDirectory::Package& p,const EiemControlProgram::Parameter& d,const std::string& type,const std::string& label){
    double actual=view->effective.at(p.id).at(d.variable);
    double value=d.computed?actual:view->values.at(p.id).at(d.variable);
    ImGui::BeginDisabled(bool(d.computed));bool changed=false;
    if(type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean)){bool b=value!=0;changed=ImGui::Checkbox(label.c_str(),&b);value=b?1:0;}
    else if(type=="number"){ImGui::TextUnformatted(label.c_str());ImGui::SetNextItemWidth(-1);changed=ImGui::InputDouble("##value",&value,0,0,"%.6g");}
    else changed=SliderWithNumber(label.c_str(),value,d.softMin,d.softMax,"%.4g",Action::Value,p.id,d.variable);
    if(d.type==EiemControlProgram::Type::Integer)value=std::round(value);
    if(changed)Send(Action::Value,p.id,d.variable,value);
    if(type=="number"||type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean))Item(Action::Value,p.id,d.variable);
    ImGui::EndDisabled();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
      ImGui::BeginTooltip();
      ImGui::TextUnformatted(d.variable.c_str());
      ImGui::Text(Localized(u8"设定值: %.6g","Set value: %.6g"),view->values.at(p.id).at(d.variable));
      ImGui::Text(Localized(u8"生效值: %.6g","Effective value: %.6g"),actual);
      if(d.computed)ImGui::TextUnformatted(Localized(u8"由表达式计算（只读）","Computed from an expression (read-only)"));
      else {
        auto animation=view->animations.find(p.id);
        if(animation!=view->animations.end())for(const auto& clip:p.shapeAnimations)
          if(clip.second.tracks.count(d.variable)&&animation->second.at(clip.first).playing)
            ImGui::Text(Localized(u8"动画驱动: %s","Animated by: %s"),clip.first.c_str());
      }
      if(!d.description.empty())ImGui::TextWrapped("%s",d.description.c_str());
      ImGui::EndTooltip();
    }
    if(d.computed||actual!=view->values.at(p.id).at(d.variable))
      ImGui::TextDisabled(Localized(u8"生效值: %.6g%s","Effective value: %.6g%s"),actual,
        d.computed?Localized(u8"（表达式）"," (expression)"):Localized(u8"（动画）"," (animation)"));
  }
  bool ProgramNode(const EiemDirectory::Package& p,const std::string& id){
    const auto& program=*p.program;const auto& u=program.ui.at(id);const auto& values=view->effective.at(p.id);
    if(hiddenShapes->count(u.variable))return false;
    bool disabled=false;try{if(u.visible&&!u.visible->Evaluate(values))return false;disabled=u.enabled&&!u.enabled->Evaluate(values);}catch(const std::exception& e){ImGui::TextWrapped("%s: %s",id.c_str(),e.what());return false;}
    ImGui::PushID(id.c_str());ImGui::BeginDisabled(disabled);
    auto children=[&](){auto f=program.children.find(id);if(f==program.children.end()||f->second.empty())return;
      if(u.type=="row"){if(ImGui::BeginTable("##row",int(f->second.size()),ImGuiTableFlags_SizingStretchSame)){for(const auto& child:f->second){ImGui::TableNextColumn();ProgramNode(p,child);}ImGui::EndTable();}}
      else for(const auto& child:f->second)ProgramNode(p,child);};
    if(u.type=="group"){if(ImGui::CollapsingHeader(u.label.c_str(),u.expanded?ImGuiTreeNodeFlags_DefaultOpen:0))children();}
    else if(u.type=="row")children();
    else if(u.type=="tabs"){if(ImGui::BeginTabBar("##tabs")){children();ImGui::EndTabBar();}}
    else if(u.type=="tab"){if(ImGui::BeginTabItem(u.label.c_str())){children();ImGui::EndTabItem();}}
    else if(u.type=="button"){if(ImGui::Button(u.label.c_str()))Send(Action::InvokeAction,p.id,u.action);Item(Action::InvokeAction,p.id,u.action);}
    else if(u.type=="text"){if(u.variable.empty())ImGui::TextWrapped("%s",u.label.c_str());else ImGui::Text("%s: %.6g",u.label.c_str(),values.at(u.variable));}
    else Parameter(p,program.parameters.at(u.variable),u.type,u.label);
    ImGui::EndDisabled();ImGui::PopID();return true;
  }
  void ProgramParameters(const EiemDirectory::Package& p){
    auto error=view->errors.find(p.id);if(error!=view->errors.end())ImGui::TextWrapped("%s",error->second.c_str());
    try{const auto& program=*p.program;
      auto root=program.children.find("");
      if(root!=program.children.end())for(const auto& id:root->second)ProgramNode(p,id);
      for(const auto& row:program.parameters){const auto& parameter=row.second;
        if(hiddenShapes->count(row.first)||!parameter.exposed||program.placedParameters.count(row.first))continue;
        ImGui::PushID(row.first.c_str());Parameter(p,parameter,parameter.uiType,parameter.label);ImGui::PopID();}
    }catch(const std::exception& e){ImGui::TextWrapped(Localized(u8"UI 表达式错误: %s","UI expression error: %s"),e.what());}
  }
  void CustomSettings(const EiemDirectory::Package& p) {
    const bool expanded=ImGui::CollapsingHeader(Localized(u8"作者窗口###author-window","Author window###author-window"));
    Item(Action::BrowseCharacter,p.id,"author-window");
    if(!expanded)return;
    bool enabled=view->customGuiEnabled.at(p.id);
    if(ImGui::Checkbox(Localized(u8"允许作者窗口","Allow author window"),&enabled))Send(Action::GuiEnabled,p.id,{},enabled?1:0);
    Item(Action::GuiEnabled,p.id);
    ImGui::SameLine();
    bool opened=store.GuiSession(p.id)!=0;
    ImGui::BeginDisabled(!enabled||!p.customGui.error.empty()||!p.loadError.empty());
    if(ImGui::Button(opened?Localized(u8"关闭作者窗口","Close author window"):Localized(u8"打开作者窗口","Open author window"))&&
       !store.ToggleGui(*view,p.id))customErrors[p.id].clear();
    Item(Action::BrowseCharacter,p.id,"toggle-author-window");
    ImGui::EndDisabled();
    if(p.customGui.key.vk)ImGui::TextDisabled("%s",EiemFormatKeyChord(p.customGui.key).c_str());
    if(!p.customGui.error.empty())ImGui::TextWrapped("%s",p.customGui.error.c_str());
    if(auto failure=customErrors.find(p.id);failure!=customErrors.end())
      ImGui::TextWrapped("%s",failure->second.empty()?Localized(u8"作者面板打开数量已达上限","Too many author panels are open."):failure->second.c_str());
    if(auto editor=custom.find(p.id);editor!=custom.end()&&GetTickCount64()<editor->second.queueNoticeUntil)
      ImGui::TextWrapped("%s",QueueFullMessage());
    if(!p.program)if(auto failure=view->errors.find(p.id);failure!=view->errors.end())
      ImGui::TextWrapped("%s",failure->second.c_str());
  }
  void DrawCustom(const std::map<std::string,uint64_t>& open) {
    if(!view||!view->graph||open.empty())return;
    for(const auto& p:*view->graph)if(open.count(p.id)) {
      if(!view->customGuiEnabled.count(p.id)||!view->customGuiEnabled.at(p.id)||
         !p.customGui.error.empty()||!p.loadError.empty()){store.CloseGui(p.id);continue;}
      auto [item,created]=custom.try_emplace(p.id,p.id,customState,open.at(p.id));
      auto& editor=item->second;
      if(created)editor.script.LoadFile((p.root/"mod.ini").u8string(),p.customGui.script);
      EiemLuaUi::ImageLoader images=[&](const char* path,ImVec2 sampleSize){
        return customImages.Load(device.Get(),editor.session,p.root,path,sampleSize);
      };
      EiemVariables writes;
      if(editor.script.Draw(view->effective.at(p.id),writes,p.defaults,&images,view->animations.at(p.id),p.program.get())) {
        customErrors.erase(p.id);
        auto requests=editor.script.TakeRequests();
        if(!requests.empty()&&!store.Submit({view->revision,editor.session,Action::GuiRequests,p.id,{},0,std::move(requests)}))
          QueueFull(editor.queueNoticeUntil,"customGui=",p.id);
      } else {
        customErrors[p.id]=editor.script.error;
        store.Report("customGui="+p.id+" reason="+editor.script.error);
        store.CloseGui(p.id);
      }
      if(editor.script.closeRequested)store.CloseGui(p.id);
    }
  }
  void Keys(const EiemDirectory::Package& p,std::pair<std::string,std::string>& nextHold) {
    if(HasKeys(p)){
      bool active=view->keySwitchEnabled.at(p.id);
      if(ImGui::Checkbox(Localized(u8"响应此 Mod 的快捷键","Enable shortcuts for this Mod"),&active))Send(Action::Keyboard,p.id,{},active?1:0);
      Item(Action::Keyboard,p.id);
    }
    if(p.program){
      if(auto error=view->errors.find(p.id);error!=view->errors.end())ImGui::TextWrapped("%s",error->second.c_str());
      auto button=[&](const std::string& id,const std::string& label){
        ImGui::PushID(id.c_str());
        if(ImGui::Button(label.c_str()))Send(Action::InvokeAction,p.id,id);
        Item(Action::InvokeAction,p.id,id);
        ImGui::PopID();
      };
      std::set<std::string> offered;
      for(const auto& event:p.program->events){
        const auto& action=p.program->actions.at(event.action);
        const auto label="["+EiemFormatKeyChord(event.key)+"] "+action.label;
        if(action.exposed&&event.trigger!="hold"&&offered.insert(event.action).second)button(event.action,label);
        else ImGui::TextWrapped("%s",label.c_str());
      }
      if(p.program->ui.empty())for(const auto& [id,action]:p.program->actions)
        if(action.exposed&&!offered.count(id))button(id,action.label);
    }
    for(const auto& [id,clip]:p.shapeAnimations)
      if(clip.key.vk)ImGui::TextWrapped("[%s] %s",EiemFormatKeyChord(clip.key).c_str(),clip.label.c_str());
      for(const auto& b:p.bindings){
        ImGui::PushID(b.id.c_str());auto control=p.controls.find(b.variable);
        const auto& name=!b.label.empty()?b.label:(control==p.controls.end()?b.id:control->second.label);
        std::ostringstream label;label<<'['<<EiemFormatKeyChord(b.key)<<"]  "<<name;
        if(b.type=="hold")label<<Localized(u8"  按住 -> ","  Hold -> ")<<b.values.front();label<<"    "<<view->values.at(p.id).at(b.variable);
        bool clicked=ImGui::Button(label.str().c_str(),{-1,32});
        Item(b.type=="hold"?Action::Hold:Action::Invoke,p.id,name);
        if(b.type=="hold"){if(ImGui::IsItemActive()&&ImGui::IsMouseDown(ImGuiMouseButton_Left))nextHold={p.id,b.id};}
        else if(clicked)Send(Action::Invoke,p.id,b.id);
        ImGui::PopID();
      }
  }
  void Parameters(const EiemDirectory::Package& p) {
    if(!p.customGui.script.empty())CustomSettings(p);
    if(p.program)ProgramParameters(p);
      for(const auto& row:p.controls){
        if(p.program&&p.program->parameters.count(row.first))continue;
        if(p.materialTracks.count(row.first)||hiddenShapes->count(row.first)||EffectToggle(p,row.first))continue;
        ImGui::PushID(row.first.c_str());double value=view->values.at(p.id).at(row.first);const auto& c=row.second;
        if(c.minimum==c.maximum)ImGui::Text("%s = %.3f",c.label.c_str(),value);
        else if(SliderWithNumber(c.label.c_str(),value,c.minimum,c.maximum,"%.3f",Action::Value,p.id,row.first))
          Send(Action::Value,p.id,row.first,value);
        ImGui::PopID();
      }
  }
  void Animations(const EiemDirectory::Package& p) {
    auto current=p.shapeAnimations.find(view->animationSelection.at(p.id));
    if(current==p.shapeAnimations.end()&&p.shapeAnimations.size()==1)current=p.shapeAnimations.begin();
    const auto preview=current==p.shapeAnimations.end()?Localized(u8"选择动画组","Select an animation group"):current->second.label.c_str();
    ImGui::SetNextItemWidth(-1);
    const bool pickGroup=ImGui::BeginCombo("##AnimationGroup",preview);
    Item(Action::AnimationSelect,p.id);
    if(pickGroup){
      if(p.program)for(const auto& [id,group]:p.program->timelines){
        ImGui::PushID(id.c_str());
        const auto active=view->activeTimelines.find(p.id);
        auto label=id.substr(8)+Localized(u8"（共享时间轴）"," (shared timeline)");
        if(active!=view->activeTimelines.end()&&active->second.count(id))
          label+=Localized(u8"（已启用）"," (active)");
        if(ImGui::Selectable(label.c_str()))Send(Action::AnimationSelect,p.id,id);
        Item(Action::AnimationSelect,p.id,id);
        ImGui::PopID();
      }
      for(auto option=p.shapeAnimations.begin();option!=p.shapeAnimations.end();++option){
        const auto& clip=option->second;
        ImGui::PushID(clip.id.c_str());
        auto label=clip.key.vk?clip.label+"  ["+EiemFormatKeyChord(clip.key)+"]":clip.label;
        if(view->boundAnimations.count({p.id,clip.id}))label+=Localized(u8"（已接管）"," (active)");
        else if(!clip.DrivesGameRig()&&clip.faceTracks.empty()){
          const auto& state=view->animations.at(p.id).at(clip.id);
          if(state.playing)label+=state.paused?Localized(u8"（已暂停）"," (paused)"):
                                                   Localized(u8"（播放中）"," (playing)");
        }
        if(ImGui::Selectable(label.c_str(),option==current))Send(Action::AnimationSelect,p.id,clip.id);
        Item(Action::AnimationSelect,p.id,clip.id);
        if(option==current)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }
    if(current!=p.shapeAnimations.end()){
      const auto& clip=current->second;
      const auto& playback=view->animations.at(p.id).at(clip.id);
      ImGui::PushID(clip.id.c_str());
      if(clip.DrivesGameRig()||!clip.faceTracks.empty()){
        if(view->boundAnimations.count({p.id,clip.id}))ImGui::TextUnformatted(Localized(u8"已接管游戏动作","Driving the game animation"));
        else if(playback.playing)ImGui::TextDisabled("%s",Localized(u8"已启用，等待目标或由另一动作接管","Enabled. Waiting for a target or another animation is active."));
      }
      if(clip.gameClock){
        const auto action=playback.playing?Action::AnimationStop:Action::AnimationPlay;
        if(ImGui::Button(playback.playing?Localized(u8"停用","Disable"):Localized(u8"启用","Enable")))Send(action,p.id,clip.id);
        Item(action,p.id,clip.id);
      }else{
        const auto action=!playback.playing||playback.paused?Action::AnimationPlay:Action::AnimationPause;
        const auto label=playback.paused?Localized(u8"继续","Resume"):playback.playing?Localized(u8"暂停","Pause"):Localized(u8"播放","Play");
        if(ImGui::Button(label))Send(action,p.id,clip.id);
        Item(action,p.id,clip.id);
        ImGui::SameLine();
        if(ImGui::Button(Localized(u8"停止","Stop")))Send(Action::AnimationStop,p.id,clip.id);
        Item(Action::AnimationStop,p.id,clip.id);
        const auto timeline=view->animationTimelines.find(p.id);
        const bool shared=timeline!=view->animationTimelines.end();
        if(shared){
          ImGui::SameLine();
          if(ImGui::Button(Localized(u8"停止整组","Stop timeline")))
            Send(Action::AnimationStop,p.id,timeline->second.id);
          Item(Action::AnimationStop,p.id,timeline->second.id);
        }
        const double duration=shared?timeline->second.duration:clip.duration;
        double time=shared?timeline->second.seconds:playback.time;
        char timelineLabel[96];
        const auto format=shared?Localized(u8"共享时间轴（总长 %.6g 秒）","Shared timeline (%.6g s total)"):
                                 Localized(u8"时间轴（总长 %.6g 秒）","Timeline (%.6g s total)");
        std::snprintf(timelineLabel,sizeof(timelineLabel),format,duration);
        ImGui::PushID("timeline");
        if(SliderWithNumber(timelineLabel,time,0,duration,"%.2f s",Action::AnimationSeek,p.id,clip.id))
          Send(Action::AnimationSeek,p.id,clip.id,time);
        ImGui::PopID();
        const auto& leader=shared?p.shapeAnimations.at(p.program->timelines.at(timeline->second.id).clips.front()):clip;
        double speed=view->values.at(p.id).at(leader.speedVariable),low=.1,high=4;
        if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,low,high,"%.2fx",Action::AnimationSpeed,p.id,clip.id)&&std::isfinite(speed)&&speed>0)
          Send(Action::AnimationSpeed,p.id,clip.id,speed);
        if(ImGui::Button(Localized(u8"恢复作者默认","Restore author defaults")))Send(Action::AnimationReset,p.id,clip.id);
        Item(Action::AnimationReset,p.id,clip.id);
      }
      ImGui::PopID();
    }
  }
  void Appearance(const EiemCharacterMods::Group& group) {
    const auto choices=store.Appearance();
    const auto status=store.appearanceStatus.load();
    const std::string* active=nullptr;
    if(choices){auto entry=choices->find(group.id);if(entry!=choices->end())active=&entry->second;}
    const bool hasBase=std::any_of(group.members.begin(),group.members.end(),[](const auto& member){return member.appearance;});
    if(!group.id.empty()&&hasBase){
      ImGui::BeginDisabled(status==AppearanceStatus::Pending||!store.requestAppearance);
      auto option=[&](const char* label,const std::string& mod,bool selected,bool automatic){
        ImGui::PushID(automatic?"automatic":mod.c_str());
        if(ImGui::RadioButton(label,selected))Send(Action::Appearance,mod,group.id,automatic?1:0);
        Item(Action::Appearance,mod,automatic?"automatic":group.id);
        ImGui::PopID();
      };
      option(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"),{},!active,true);
      option(Localized(u8"原版外观","Original appearance"),{},active&&active->empty(),false);
      for(const auto& member:group.members)if(member.appearance){
        const auto& p=view->graph->at(member.package);
        option(Label(p).c_str(),p.id,active&&p.id==*active,false);
      }
      ImGui::EndDisabled();
      if(status==AppearanceStatus::Pending)ImGui::TextDisabled("%s",Localized(u8"正在刷新模型…","Refreshing the model..."));
      if(status==AppearanceStatus::Failed)ImGui::TextWrapped("%s",Localized(
        u8"外观选择、模型刷新或设置保存遇到错误。可重试或查看 EFF 日志。",
        "Could not apply or save the appearance. Try again or check the EFF log."));
    }
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      ImGui::PushID(p.id.c_str());
      if(group.id.empty()||member.additive)ImGui::TextWrapped("%s",Label(p).c_str());
      std::set<std::string> effectVariables;
      if(member.additive)for(const auto& [id,effect]:p.effects){
        if(!effectVariables.insert(effect.variable).second)continue;
        auto control=p.controls.find(effect.variable);
        auto values=view->values.find(p.id);
        if(control==p.controls.end()||values==view->values.end()||!values->second.count(effect.variable))continue;
        if(p.program){
          auto param=p.program->parameters.find(effect.variable);
          if(param!=p.program->parameters.end()&&(!param->second.exposed||param->second.computed))continue;
        }
        bool enabled=values->second.at(effect.variable)>=.5;
        ImGui::PushID(effect.variable.c_str());
        if(ImGui::Checkbox(control->second.label.c_str(),&enabled))Send(Action::Value,p.id,effect.variable,enabled?1:0);
        Item(Action::Value,p.id,effect.variable);
        ImGui::PopID();
      }
      if(!p.loadError.empty())ImGui::TextWrapped(Localized(u8"保留上次有效配置: %s","Keeping the last valid configuration: %s"),p.loadError.c_str());
      ImGui::PopID();
    }
  }
  void Settings(){
    ImGui::TextUnformatted(Localized(u8"界面语言","Interface language"));
    bool nextEnglish=english;
    if(ImGui::RadioButton(u8"中文 (Chinese)",!english))nextEnglish=false;
    Item(Action::BrowseCharacter,"settings","zh-CN");
    ImGui::SameLine();
    if(ImGui::RadioButton("English",english))nextEnglish=true;
    Item(Action::BrowseCharacter,"settings","en");
    if(english!=nextEnglish){
      english=nextEnglish;
      UpdateWindowTitle();
      saveLayoutAt=GetTickCount64();
    }
    ImGui::Spacing();
    if(!store.logDirectory.empty())
      ImGui::TextLinkOpenURL(Localized(u8"打开日志目录","Open log folder"),store.logDirectory.c_str());
    ImGui::TextLinkOpenURL(Localized(u8"报告问题","Report an issue"),
      "https://github.com/ssice-a/EFF/issues/new?template=runtime-bug.yml");
  }
  void Draw() {
#ifdef EIEM_PANEL_TEST
    testItems.clear();
#endif
    ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize({float(width),float(height)});
    ImGui::SetNextWindowBgAlpha(1.f);
    ImGui::Begin("EFF controls",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    const auto settingsButton=showSettings?Localized(u8"返回 / Back###settings","Back###settings"):
      Localized(u8"设置 / Settings###settings","Settings###settings");
    const float buttonWidth=ImGui::CalcTextSize(settingsButton,nullptr,true).x+2*ImGui::GetStyle().FramePadding.x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,ImGui::GetContentRegionAvail().x-buttonWidth));
    if(ImGui::Button(settingsButton)){showSettings=!showSettings;saveLayoutAt=GetTickCount64()+500;}
    Item(Action::BrowseCharacter,"settings");
    if(store.modsHidden.load())ImGui::TextUnformatted(Localized(u8"所有 Mod 已临时隐藏","All Mods are temporarily hidden"));
    std::pair<std::string,std::string> nextHold;
    if(showSettings)Settings();
    else if(view&&view->characters&&!view->characters->empty()){
      const auto& groups=*view->characters;
      const auto& character=view->character;
      if(restoreCharacter){
        if(!groups.count(savedCharacter)||character==savedCharacter)restoreCharacter=false;
        else if(GetTickCount64()>=nextCharacterRestoreAt){
          Send(Action::BrowseCharacter,{},savedCharacter);
          nextCharacterRestoreAt=GetTickCount64()+500;
        }
      }
      if(!restoreCharacter&&savedCharacter!=character){savedCharacter=character;saveLayoutAt=GetTickCount64()+500;}
      const auto groupLabel=[&](const std::string& id){
        if(id==EiemCharacterMods::GlobalRules)return std::string(Localized(u8"全局规则","Global Rules"));
        return id.empty()?std::string(Localized(u8"武器与其它 Mod","Weapons and other Mods")):id;
      };
      ImGui::TextUnformatted(Localized(u8"适用范围","Scope"));ImGui::SetNextItemWidth(-1);
      const bool opened=ImGui::BeginCombo("##character",groupLabel(character).c_str());
      Item(Action::BrowseCharacter,"");
      if(opened){
        for(const auto& [id,group]:groups){
          ImGui::PushID(id.c_str());
          if(ImGui::Selectable(groupLabel(id).c_str(),id==character)&&id!=character){
            StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},id);
          }
          Item(Action::BrowseCharacter,id);
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
      const auto& group=groups.at(character);
      if(shapeVisibilityGraph.lock()!=view->graph){
        shapeVisibility.clear();
        shapeVisibilityGraph=view->graph;
      }
      auto drawMembers=[&](auto include,auto draw){
        bool any=false;
        for(const auto& member:group.members){
          const auto& p=view->graph->at(member.package);
          if(!include(p))continue;
          any=true;ImGui::PushID(p.id.c_str());
          ImGui::SeparatorText(Label(p).c_str());
          auto shapes=shapeVisibility.find(p.id);
          if(shapes==shapeVisibility.end())shapes=shapeVisibility.emplace(p.id,ShapesWithoutKeys(p)).first;
          hiddenShapes=&shapes->second;
          draw(p);hiddenShapes=nullptr;ImGui::PopID();
        }
        if(!any)ImGui::TextDisabled("%s",Localized(u8"这个角色没有此类控件","No controls in this category for this character"));
      };
      const auto hasParameters=[](const auto& p){
        return !p.customGui.script.empty()||!p.controls.empty()||(p.program&&
          (!p.program->ui.empty()||std::any_of(p.program->parameters.begin(),p.program->parameters.end(),
             [](const auto& row){return row.second.exposed;})));
      };
      const bool applyRestoredTab=restoreTab&&!restoreCharacter;
      if(ImGui::BeginTabBar("##character-tabs")){
        auto tab=[&](const char* label,const char* id,auto draw){
          const auto title=std::string(label)+"###"+id;
          const auto flags=applyRestoredTab&&selectedTab==id?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None;
          const auto show=ImGui::BeginTabItem(title.c_str(),nullptr,flags);
          Item(Action::BrowseCharacter,"tab",id);
          if(show){
            if(!restoreTab&&selectedTab!=id){selectedTab=id;saveLayoutAt=GetTickCount64()+500;}
            draw();ImGui::EndTabItem();
          }
        };
        tab(Localized(u8"外观","Appearance"),"appearance",[&]{Appearance(group);});
        tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty();},[&](const auto& p){Animations(p);});});
        tab(Localized(u8"按键切换","Shortcuts"),"keys",[&]{
          ImGui::TextDisabled("%s",Localized(u8"Ins 打开时暂停 Mod 切换键。","Mod shortcuts are paused while the Ins panel is open."));
          drawMembers([](const auto& p){return HasKeys(p)||(p.program&&p.program->ui.empty()&&std::any_of(p.program->actions.begin(),
            p.program->actions.end(),[](const auto& action){return action.second.exposed;}));},[&](const auto& p){Keys(p,nextHold);});
        });
        tab(Localized(u8"参数","Parameters"),"parameters",[&]{
          std::vector<const EiemDirectory::Package*> available;
          for(const auto& member:group.members)if(const auto& p=view->graph->at(member.package);hasParameters(p))
            available.push_back(&p);
          if(available.empty()){
            ImGui::TextDisabled("%s",Localized(u8"没有可调参数","No adjustable parameters"));
            return;
          }
          auto chosen=std::find_if(available.begin(),available.end(),[&](const auto* p){return p->id==parameterPackage;});
          auto current=chosen==available.end()?available.front():*chosen;
          if(available.size()>1){
            ImGui::SetNextItemWidth(-1);
            const bool choosing=ImGui::BeginCombo("##parameter-mod",Label(*current).c_str());
            Item(Action::BrowseCharacter,"parameter-mod");
            if(choosing){
              ImGuiListClipper clipper;clipper.Begin(int(available.size()));
              while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){
                const auto* p=available[i];ImGui::PushID(p->id.c_str());
                if(ImGui::Selectable(Label(*p).c_str(),p==current)){parameterPackage=p->id;current=p;}
                Item(Action::BrowseCharacter,"parameter-mod",p->id);
                ImGui::PopID();
              }
              ImGui::EndCombo();
            }
          }
          drawMembers([&](const auto& p){return &p==current;},[&](const auto& p){Parameters(p);});
        });
        ImGui::EndTabBar();
        if(applyRestoredTab)restoreTab=false;
      }
    }else if(!store.modsHidden.load())ImGui::TextUnformatted(Localized(u8"没有已启用的 Mod","No enabled Mods"));
    if(nextHold!=std::make_pair(holdPackage,holdName)){
      StopHold();
      if(!nextHold.second.empty()&&Send(Action::Hold,nextHold.first,nextHold.second,1)){
        holdPackage=std::move(nextHold.first);holdName=std::move(nextHold.second);
      }
    }
#ifdef EIEM_PANEL_TEST
    testScrollMax=ImGui::GetScrollMaxY();
#endif
    ImGui::End();
    if(!IsZoomed(hwnd)){
      auto draw=ImGui::GetForegroundDrawList();float size=float(GripSize());auto color=ImGui::GetColorU32(ImGuiCol_TextDisabled);
      for(float inset:{4.f,9.f,14.f})draw->AddLine({float(width)-size+inset,float(height)-3},{float(width)-3,float(height)-size+inset},color);
    }
  }
  void Visible(bool visible) {
    if(shown==visible)return;shown=visible;
    if(visible){ClipCursor(nullptr);ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);}
    else{StopHold();ShowWindow(hwnd,SW_HIDE);}
  }
public:
  explicit Window(Store& store):store(store){}
  ~Window(){
    if(gui){
      ImGui::SetCurrentContext(gui);
      if(saveLayoutAt||(shown&&layoutsDrawn))SaveGuiSettings();
    }
    Visible(false);store.window=nullptr;store.editingText=false;ReleaseGraphics();
    if(gui){if(win32Ready)ImGui_ImplWin32_Shutdown();ImGui::DestroyContext(gui);gui=nullptr;}
    if(hwnd)DestroyWindow(hwnd);
  }
  HWND Handle()const{return hwnd;}
#ifdef EIEM_PANEL_TEST
  ID3D11Device* TestDevice()const{return device.Get();}
  bool TestHasItem(Action action,const std::string& package,const std::string& name={})const{
    return testItems.count({action,package,name})!=0;
  }
  RECT TestRect(Action action,const std::string& package,const std::string& name={})const{
    auto item=testItems.find({action,package,name});
    if(item==testItems.end())throw std::runtime_error("panel fixture widget missing action="+std::to_string(int(action))+" package="+package+" name="+name);
    return item->second;
  }
  std::pair<UINT,UINT> TestBufferSize()const{return {surfaceWidth,surfaceHeight};}
  void TestCaptureBackgroundAlpha(UINT x,UINT y){testBackgroundX=x;testBackgroundY=y;testCaptureBackground=true;}
  UINT TestBackgroundAlpha()const{return testBackgroundAlpha;}
  float TestScrollMax()const{return testScrollMax;}
  void TestMouse(int x,int y,bool down){testMouse.emplace_back(x,y,down);}
#endif
  bool Create(D3D_DRIVER_TYPE preferred=D3D_DRIVER_TYPE_WARP) {
    store.Report("stage=window-create");
    WNDCLASSW wc{};wc.lpfnWndProc=Procedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EFF_ResourceControls";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    const DWORD style=insStyle;
    RECT r{0,0,LONG(width),LONG(height)};
    AdjustWindowRectEx(&r,style,FALSE,WS_EX_TOOLWINDOW|WS_EX_TOPMOST);
    // Cross-thread owned windows share activation/hide work with their owner.
    // Keep the panel independent so closing it never waits for Unity's HWND.
    hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"EFF",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,this);
    if(!hwnd){store.Report("stage=window-create win32="+std::to_string(GetLastError()));return false;}
    BOOL dark=TRUE;
    DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    store.Report("stage=imgui-context-create");
    IMGUI_CHECKVERSION();gui=ImGui::CreateContext();ImGui::SetCurrentContext(gui);
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.IniSavingRate=.5f;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    RegisterInsSettings();
    LoadGuiSettings();
    UpdateWindowTitle();
    RECT restored{0,0,LONG(insWidth),LONG(insHeight)};
    AdjustWindowRectExForDpi(&restored,style,FALSE,WS_EX_TOOLWINDOW|WS_EX_TOPMOST,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,nullptr,0,0,restored.right-restored.left,restored.bottom-restored.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    store.Report("stage=font-load");
    char windows[MAX_PATH]{};GetWindowsDirectoryA(windows,MAX_PATH);auto font=std::string(windows)+"/Fonts/msyh.ttc";
    if(std::filesystem::is_regular_file(std::filesystem::u8path(font)))io.Fonts->AddFontFromFileTTF(font.c_str(),17.f,nullptr,io.Fonts->GetGlyphRangesChineseFull());
    ImGui::StyleColorsDark();auto& styleSettings=ImGui::GetStyle();styleSettings.WindowPadding={18,18};styleSettings.ItemSpacing={10,10};styleSettings.FramePadding={9,6};styleSettings.FrameRounding=5;styleSettings.PopupRounding=8;styleSettings.GrabRounding=4;styleSettings.WindowBorderSize=0;
    styleSettings.Colors[ImGuiCol_WindowBg]={.045f,.055f,.075f,1.f};styleSettings.Colors[ImGuiCol_CheckMark]={.40f,.72f,1.f,1.f};
    styleSettings.Colors[ImGuiCol_Button]={.16f,.26f,.38f,.9f};styleSettings.Colors[ImGuiCol_ButtonHovered]={.22f,.37f,.54f,1.f};styleSettings.Colors[ImGuiCol_FrameBg]={.12f,.16f,.23f,.85f};
    store.Report("stage=imgui-win32-init");
    win32Ready=ImGui_ImplWin32_Init(hwnd);if(!win32Ready)throw std::runtime_error("stage=imgui-win32");
    for(auto driver:{preferred,OtherDriver(preferred)}){
      try{
        Graphics(driver);store.Report("stage=imgui-dx11-init");rendererReady=ImGui_ImplDX11_Init(device.Get(),context.Get());
        if(!rendererReady)throw std::runtime_error("stage=imgui-dx11");
        if(!ImGui_ImplDX11_CreateDeviceObjects())throw std::runtime_error("stage=imgui-device-objects");
        graphicsDriver=driver;store.failed=false;store.window=hwnd;
        store.Report(std::string("stage=ready backend=gdi driver=")+DriverName(driver));
        return true;
      }catch(const std::exception& error){store.Report(std::string("fallback=1 ")+error.what());ReleaseGraphics();}
    }return false;
  }
  void Tick(HWND foreground=GetForegroundWindow()) {
    if(pendingError){auto error=pendingError;pendingError=nullptr;std::rethrow_exception(error);}
    HWND game=store.gameWindow.load();
    (void)foreground;
    ImGui::SetCurrentContext(gui);
    auto next=store.Read();
    const bool reload=view&&next&&view->revision!=next->revision;
    if(view&&next&&(view->scope!=next->scope||view->revision!=next->revision))StopHold();
    if(reload&&!custom.empty())SaveGuiSettings();
    if(reload){custom.clear();customImages.Clear();customErrors.clear();insQueueNoticeUntil=0;}
    view=std::move(next);
    auto open=store.OpenGuis();
    for(auto it=open.begin();it!=open.end();){
      if(!view||!view->customGuiEnabled.count(it->first)||!view->customGuiEnabled.at(it->first)){
        store.CloseGui(it->first);it=open.erase(it);
      }else ++it;
    }
    std::vector<uint64_t> retained;
    const auto previousCustomCount=custom.size();
    for(auto it=custom.begin();it!=custom.end();) {
      auto session=open.find(it->first);
      if(session==open.end()||session->second!=it->second.session){
        customImages.Release(it->second.session);
        it=custom.erase(it);
      }else {retained.push_back(it->second.session);++it;}
    }
    if(retained.size()!=previousCustomCount&&!reload)SaveGuiSettings();
    customState.Collect(retained);
    SetAuthorOnly(!store.open&&!open.empty());
    bool wanted=(store.open||!open.empty())&&IsWindow(game)&&!IsIconic(game);
    const bool visible=wanted&&bool(view);
    const bool firstFrame=visible&&!shown;
    if(firstFrame)store.Report("stage=window-show");
    if(!visible){
      store.editingText=false;
      if((shown&&layoutsDrawn)||saveLayoutAt)SaveGuiSettings();
      Visible(false);return;
    }
    if(firstFrame)store.Report("stage=first-frame-begin");
    if(!width||!height)return;
    RenderTarget();
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
#ifdef EIEM_PANEL_TEST
    if(!testMouse.empty()){auto& io=ImGui::GetIO();io.ConfigInputTrickleEventQueue=false;io.AddFocusEvent(true);for(const auto& event:testMouse){io.AddMousePosEvent(float(std::get<0>(event)),float(std::get<1>(event)));io.AddMouseButtonEvent(0,std::get<2>(event));}testMouse.clear();}
#endif
    ImGui::NewFrame();
    if(firstFrame)store.Report("stage=first-frame-draw");
    const bool ins=store.open;
    if(ins)Draw();
    customImages.BeginFrame(open.size());
    DrawCustom(open);
    customImages.EndFrame();
    if(ins&&!drewIns&&!open.empty())ImGui::SetWindowFocus("EFF controls");
    drewIns=ins;
    DrawQueueNotice(ins);
    if(ImGui::IsKeyPressed(ImGuiKey_Escape)){store.Close();StopHold();}
    if(firstFrame)store.Report("stage=first-frame-render");
    ImGui::Render();
    layoutsDrawn=true;
    store.editingText=ImGui::GetIO().WantTextInput;
    if(ImGui::GetIO().WantSaveIniSettings||(saveLayoutAt&&GetTickCount64()>=saveLayoutAt))SaveGuiSettings();
    ApplyAuthorRegion();
    const float clear[4]={0,0,0,0};auto rt=target.Get();context->OMSetRenderTargets(1,&rt,nullptr);context->ClearRenderTargetView(rt,clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if(firstFrame)store.Report("stage=first-frame-readback");
    ReadFrame();
#ifdef EIEM_PANEL_TEST
    if(testCaptureBackground){
      if(testBackgroundX>=surfaceWidth||testBackgroundY>=surfaceHeight)throw std::runtime_error("test pixel outside panel frame");
      testBackgroundAlpha=pixels[size_t(testBackgroundY)*surfaceWidth+testBackgroundX]>>24;
      testCaptureBackground=false;
    }
#endif
    Visible(!authorOnly||!appliedRegion.empty());
    if(shown){
      if(firstFrame)store.Report("stage=first-paint");
      if(!RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE)||paintFailed)
        throw std::runtime_error("stage=gdi-paint");
      if(firstFrame)store.Report("stage=first-paint-returned");
    }
  }
  static DWORD WINAPI Run(void* arg) {
    auto& store=*static_cast<Store*>(arg);
    std::unique_ptr<Window> panel;MSG message{};ULONGLONG retryAt=0;auto preferred=D3D_DRIVER_TYPE_WARP;
    while(!store.stopping){
      while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
      try{
        if(!panel){if(!store.Visible()||GetTickCount64()<retryAt){Sleep(60);continue;}panel=std::make_unique<Window>(store);if(!panel->Create(preferred))throw std::runtime_error("stage=graphics-unavailable");}
        panel->Tick();Sleep(store.Visible()?16:60);
      }catch(const std::exception& error){
        store.Report(std::string("retryMs=3000 ")+error.what());store.failed=true;
        if(panel&&panel->rendererReady)preferred=OtherDriver(panel->graphicsDriver);
        panel.reset();retryAt=GetTickCount64()+3000;
      }
    }
    store.Close();return 0;
  }
};
} // namespace EiemControlPanel
