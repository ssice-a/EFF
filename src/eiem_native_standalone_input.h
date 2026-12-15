#pragma once
#include "eiem_native_edit_transaction.h"
#include "eiem_author_mesh_bundle.h"

// An independent native carrier, assembled from the CURRENT game's schema.
// Only the asset, its selected local resource closure and native directory
// survive. External dependencies are scheduled before deserialization.
namespace EiemNativeStandaloneInput {
using namespace EiemNativeInput;
namespace R=EiemNativeRandomAccess;namespace S=EiemNativeSpliceView;namespace P=EiemNativeSerializedSplice;
struct Input {
  std::string cab,bundle,path;NativeReference asset;
  // Logical game object used as the current-schema template. Prefab assembly
  // can preserve its native references while placing the authored object in
  // the matched Prefab's own SerializedFile.
  NativeReference origin;
  std::set<NativeReference> dependencies;
  std::shared_ptr<const EiemInputSpanView::View> view;
  size_t literalBytes=0,streamedBytes=0;
};
struct StreamRange {
  size_t offset=0,size=0;
  std::shared_ptr<const EiemInputSpanView::View> view;
};
inline void RebaseReferences(const Type& type,Value& value,const SerializedLayout& source,const std::string& sourceCab,
    SerializedLayout& destination,const std::string& destinationCab,std::set<NativeReference>& references,size_t depth=0) {
  Require(depth<type.nodes.size(),"standalone native reference schema cycle");const auto& node=type.nodes.at(value.node);
  if(node.type.rfind("PPtr<",0)==0){
    auto file=Integer(Child(type,value,"m_FileID"));auto id=int64_t(Integer(Child(type,value,"m_PathID")));
    Require(file<=source.externals.size(),"standalone native reference external index differs");
    if(!id){SetReference(type,value,{destinationCab,0},destination,destinationCab);return;}
    NativeReference reference{file?source.externals[size_t(file)-1]:sourceCab,id};
    Require(!reference.first.empty(),"standalone native reference CAB absent");
    SetReference(type,value,reference,destination,destinationCab);references.insert(std::move(reference));return;
  }
  for(auto& child:value.children)RebaseReferences(type,child,source,sourceCab,destination,destinationCab,references,depth+1);
}
inline Input Build(R::Reader& reader,size_t memberIndex,const SerializedLayout& source,int64_t assetId,
    const SerializedLayout& references,P::RangePayload payload,const std::string& token,
    const std::set<NativeReference>& dependencies,R::ReadRange lease,
    const std::map<int64_t,P::RangePayload>& localObjects={},const std::vector<StreamRange>& streams={}) {
  Require(bool(lease)&&token.size()==64&&token.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos,
    "standalone native source lease/token absent");
  const auto& member=reader.directory.members.at(memberIndex);auto asset=source.objects.find(assetId);
  Require(asset!=source.objects.end(),"standalone native asset absent");
  auto canonical=token;std::transform(canonical.begin(),canonical.end(),canonical.begin(),[](unsigned char c){return char(std::tolower(c));});
  Input result;result.cab="CAB-"+canonical.substr(0,32);result.bundle="eff/"+canonical+".ab";
  result.path="assets/eff/"+canonical;result.asset={result.cab,assetId};result.dependencies=dependencies;
  Require(result.cab!=member.name,"standalone native carrier aliases its donor");
  int64_t bundleId=0;for(auto id:source.order)if(source.types.at(source.objects.at(id).type).classId==142){
    Require(!bundleId,"standalone native source has multiple AssetBundle directories");bundleId=id;}
  Require(bundleId&&bundleId!=assetId,"standalone native AssetBundle directory absent");
  auto output=source;output.externals=references.externals;Require(ExternalPrefix(source.externals,output.externals),"standalone native source external prefix differs");
  const auto& type=source.types.at(source.objects.at(bundleId).type);auto bundle=reader.Object(member,source,bundleId);
  SetString(type,Child(type,bundle,"m_Name"),result.bundle);SetString(type,Child(type,bundle,"m_AssetBundleName"),result.bundle);
  auto reset=[](Value& list){list.children.clear();list.raw.clear();list.rawOrigins.clear();list.count=0;};
  reset(ArrayValue(type,Child(type,bundle,"m_Dependencies")));
  auto& preloads=ArrayValue(type,Child(type,bundle,"m_PreloadTable"));reset(preloads);
  auto append=[&](const NativeReference& reference){auto value=ArrayElement(type,preloads);SetReference(type,value,reference,output,result.cab);preloads.children.push_back(std::move(value));};
  for(const auto& dependency:dependencies){Require(dependency.second&&!dependency.first.empty()&&dependency.first!=result.cab,"standalone native dependency invalid");append(dependency);}
  for(const auto& local:localObjects){Require(local.first!=assetId&&local.first!=bundleId&&source.objects.count(local.first),"standalone native local object differs");append({result.cab,local.first});}
  append(result.asset);preloads.count=preloads.children.size();
  auto info=[&](Value& value){SetInteger(type,Child(type,value,"preloadIndex"),0);SetInteger(type,Child(type,value,"preloadSize"),preloads.count);
    SetReference(type,Child(type,value,"asset"),result.asset,output,result.cab);};
  for(const char* name:{"m_Container","m_HashContainer"}){auto& list=ArrayValue(type,Child(type,bundle,name));reset(list);
    // String lookup is sufficient for the carrier. The game's private path
    // hash is never fabricated; consumers use CAB/PathID native references.
    if(!strcmp(name,"m_Container")){auto entry=ArrayElement(type,list);SetString(type,Child(type,entry,"first"),result.path);info(Child(type,entry,"second"));list.children.push_back(std::move(entry));list.count=1;}
  }
  auto& main=Child(type,bundle,"m_MainAsset");SetInteger(type,Child(type,main,"preloadIndex"),0);SetInteger(type,Child(type,main,"preloadSize"),0);SetReference(type,Child(type,main,"asset"),{result.cab,0},output,result.cab);
  auto bytes=std::make_shared<const Bytes>(EncodeValue(type,bundle));
  std::map<int64_t,P::RangePayload> edits;edits.emplace(assetId,std::move(payload));edits[bundleId].pieces.push_back({0,bytes->size(),bytes,{}});
  edits.insert(localObjects.begin(),localObjects.end());
  std::set<int64_t> removed;for(auto id:source.order)if(id!=assetId&&id!=bundleId&&!localObjects.count(id))removed.insert(id);
  auto plan=P::BuildRanges(reader,memberIndex,output,edits,{},removed);
  size_t streamBytes=0;
  for(const auto& stream:streams){
    const auto extent=stream.view?stream.view->Size():reader.directory.decoded;
    Require(stream.offset<=extent&&stream.size<=extent-stream.offset,"standalone native resource stream range differs");
    streamBytes=AddSize(streamBytes,stream.size);
  }
  std::vector<EiemNativeViewWriter::Block> blocks;for(size_t left=AddSize(plan.size,streamBytes);left;){auto n=std::min(left,size_t(UINT32_MAX));blocks.push_back({n,n,0});left-=n;}
  std::vector<EiemNativeViewWriter::Member> members{{result.cab,4,0,plan.size}};
  if(streamBytes)members.push_back({result.cab+".resS",0,plan.size,streamBytes});
  auto prefix=std::make_shared<const Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),blocks,members));
  auto backing=reader.UncompressedView(std::move(lease));std::vector<std::shared_ptr<const EiemInputSpanView::View>> inputs{backing};
  std::vector<EiemInputSpanView::Span> spans{{EiemInputSpanView::literalSource,0,prefix->size(),prefix}};result.literalBytes=prefix->size();
  for(const auto& piece:plan.rewrite.pieces){if(piece.bytes){spans.push_back({EiemInputSpanView::literalSource,0,piece.size,piece.bytes});result.literalBytes=AddSize(result.literalBytes,piece.size);}
    else{size_t sourceId=0;auto offset=AddSize(member.offset,piece.offset);
      if(piece.view){sourceId=inputs.size();inputs.push_back(piece.view);offset=piece.offset;}
      spans.push_back({sourceId,offset,piece.size,{}});result.streamedBytes=AddSize(result.streamedBytes,piece.size);}}
  for(const auto& stream:streams)if(stream.size){
    size_t sourceId=0;
    if(stream.view){sourceId=inputs.size();inputs.push_back(stream.view);}
    spans.push_back({sourceId,stream.offset,stream.size,{}});
    result.streamedBytes=AddSize(result.streamedBytes,stream.size);
  }
  std::vector<size_t> sizes;for(const auto& input:inputs)sizes.push_back(input->Size());
  result.view=std::make_shared<const EiemInputSpanView::View>(std::move(spans),sizes,
    [inputs=std::move(inputs)](size_t id,size_t at,unsigned char* out,size_t n){Require(inputs.at(id)->ReadAt(at,out,n)==n,"standalone native source read truncated");});
  return result;
}
struct CanonicalSingleAssetParts {
  Bytes headerHead,metaHead,metaTail;
  Type bundleType,assetType;
  Value bundleTemplate;
  Bytes bundleTemplateBytes;
};
// Extract donor-independent SerializedFile schema and AssetBundle skeleton so
// identical standalone assets (e.g. content-addressed DDS Texture2Ds) emit
// bit-identical CAB/PathID bytes regardless of which character or donor Bundle
// supplied the schema template.
inline CanonicalSingleAssetParts InspectCanonicalSingleAsset(R::Reader& reader,size_t memberIndex,
    const SerializedLayout& source,int64_t assetId) {
  const auto& member=reader.directory.members.at(memberIndex);
  auto asset=source.objects.find(assetId);
  Require(asset!=source.objects.end(),"canonical standalone native asset absent");
  int64_t bundleId=0;
  for(auto id:source.order)if(source.types.at(source.objects.at(id).type).classId==142){
    Require(!bundleId,"canonical standalone native source has multiple AssetBundle directories");
    bundleId=id;
  }
  Require(bundleId&&bundleId!=assetId,"canonical standalone native AssetBundle directory absent");
  Require(source.dataOffset<=member.size,"canonical standalone metadata exceeds member");
  auto prefix=reader.ReadAt(member.offset,source.dataOffset,reader.limits.metadataBytes);
  auto native=ParseSerialized(prefix,member.size);
  Require(native.dataOffset==source.dataOffset&&native.metadataSize==source.metadataSize&&
      native.typeCountOffset==source.typeCountOffset&&native.countOffset==source.countOffset&&
      native.tableEnd==source.tableEnd,"canonical standalone source metadata differs");
  Require(source.typeCountOffset>=48&&source.tableEnd<=AddSize(48,source.metadataSize)&&
      AddSize(48,source.metadataSize)<=prefix.size(),"canonical standalone metadata bounds differ");
  CanonicalSingleAssetParts parts;
  parts.headerHead.reserve(28);
  parts.headerHead.insert(parts.headerHead.end(),prefix.begin(),prefix.begin()+20);
  parts.headerHead.insert(parts.headerHead.end(),prefix.begin()+40,prefix.begin()+48);
  parts.metaHead.assign(prefix.begin()+48,prefix.begin()+source.typeCountOffset);
  Reader ext(prefix,source.tableEnd,false,AddSize(48,source.metadataSize));
  const auto scripts=ext.Count();ext.Skip(MultiplySize(scripts,12));
  const auto externalCount=ext.Count();
  for(size_t i=0;i<externalCount;++i){ext.Z();ext.Skip(20);ext.Z();}
  const size_t rawTailSize=AddSize(48,source.metadataSize)-ext.p;
  Reader hdrFmt(prefix,8,true,12);
  const uint64_t formatVersion=hdrFmt.Get(4);
  if(formatVersion>=20&&rawTailSize>5)parts.metaTail.assign(5,0);
  else parts.metaTail.assign(prefix.begin()+ext.p,prefix.begin()+AddSize(48,source.metadataSize));
  parts.bundleType=source.types.at(source.objects.at(bundleId).type);
  parts.assetType=source.types.at(asset->second.type);
  parts.bundleTemplate=reader.Object(member,source,bundleId);
  const auto& bt=parts.bundleType;
  auto& b=parts.bundleTemplate;
  SetString(bt,Child(bt,b,"m_Name"),"");
  SetString(bt,Child(bt,b,"m_AssetBundleName"),"");
  auto reset=[](Value& list){list.children.clear();list.raw.clear();list.rawOrigins.clear();list.count=0;};
  reset(ArrayValue(bt,Child(bt,b,"m_Dependencies")));
  reset(ArrayValue(bt,Child(bt,b,"m_PreloadTable")));
  for(const char* name:{"m_Container","m_HashContainer"})reset(ArrayValue(bt,Child(bt,b,name)));
  for(auto& child:b.children)if(bt.nodes.at(child.node).name=="m_SceneHashes")reset(ArrayValue(bt,child));
  SerializedLayout emptyLayout;
  auto& main=Child(bt,b,"m_MainAsset");
  SetInteger(bt,Child(bt,main,"preloadIndex"),0);
  SetInteger(bt,Child(bt,main,"preloadSize"),0);
  SetReference(bt,Child(bt,main,"asset"),{"",0},emptyLayout,"");
  parts.bundleTemplateBytes=EncodeValue(bt,b);
  return parts;
}
inline int64_t CanonicalAssetPathId(const std::string& canonicalHex) {
  Require(canonicalHex.size()>=16,"canonical standalone token too short for PathID");
  uint64_t raw=0;
  for(size_t i=0;i<16;++i){
    const char c=canonicalHex[i];
    uint64_t nibble=0;
    if(c>='0'&&c<='9')nibble=uint64_t(c-'0');
    else if(c>='a'&&c<='f')nibble=uint64_t(10+(c-'a'));
    else if(c>='A'&&c<='F')nibble=uint64_t(10+(c-'A'));
    else Require(false,"canonical standalone token has non-hex digit");
    raw=(raw<<4)|nibble;
  }
  int64_t id=int64_t(raw&0x7FFFFFFFFFFFFFFFULL);
  if(id<2)id+=2;
  return id;
}
inline Input BuildCanonicalSingleAsset(const CanonicalSingleAssetParts& parts,P::RangePayload payload,
    const std::string& token,const std::vector<StreamRange>& streams={}) {
  Require(token.size()==64&&token.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos,
    "canonical standalone token invalid");
  auto canonical=token;
  std::transform(canonical.begin(),canonical.end(),canonical.begin(),[](unsigned char c){return char(std::tolower(c));});
  constexpr int64_t bundleId=1;
  const int64_t assetId=CanonicalAssetPathId(canonical);
  Input result;
  result.cab="CAB-"+canonical.substr(0,32);
  result.bundle="eff/"+canonical+".ab";
  result.path="assets/eff/"+canonical;
  result.asset={result.cab,assetId};
  const auto& bt=parts.bundleType;
  Value bundle=parts.bundleTemplate;
  SerializedLayout emptyLayout;
  SetString(bt,Child(bt,bundle,"m_Name"),result.bundle);
  SetString(bt,Child(bt,bundle,"m_AssetBundleName"),result.bundle);
  auto& preloads=ArrayValue(bt,Child(bt,bundle,"m_PreloadTable"));
  {
    auto entry=ArrayElement(bt,preloads);
    SetReference(bt,entry,result.asset,emptyLayout,result.cab);
    preloads.children.push_back(std::move(entry));
    preloads.count=1;
  }
  auto& container=ArrayValue(bt,Child(bt,bundle,"m_Container"));
  {
    auto entry=ArrayElement(bt,container);
    SetString(bt,Child(bt,entry,"first"),result.path);
    auto& info=Child(bt,entry,"second");
    SetInteger(bt,Child(bt,info,"preloadIndex"),0);
    SetInteger(bt,Child(bt,info,"preloadSize"),1);
    SetReference(bt,Child(bt,info,"asset"),result.asset,emptyLayout,result.cab);
    container.children.push_back(std::move(entry));
    container.count=1;
  }
  auto bundleBytes=std::make_shared<const Bytes>(EncodeValue(bt,bundle));
  const size_t assetSize=payload.Size();
  Require(bundleBytes->size()<=UINT32_MAX&&assetSize<=UINT32_MAX,"canonical standalone object size overflow");
  Bytes metadata=parts.metaHead;
  AppendInteger(metadata,2,4);
  metadata.insert(metadata.end(),bt.nativeRecord.begin(),bt.nativeRecord.end());
  metadata.insert(metadata.end(),parts.assetType.nativeRecord.begin(),parts.assetType.nativeRecord.end());
  AppendInteger(metadata,2,4);
  metadata.resize(AlignSize(metadata.size(),4));
  const size_t tableOff=metadata.size();
  metadata.resize(AddSize(tableOff,48));
  AppendInteger(metadata,0,4); // 0 scripts
  AppendInteger(metadata,0,4); // 0 externals
  metadata.insert(metadata.end(),parts.metaTail.begin(),parts.metaTail.end());
  const size_t metaSize=metadata.size();
  const size_t dataOffset=AlignSize(AddSize(48,metaSize),16);
  const size_t assetRelOffset=AlignSize(bundleBytes->size(),8);
  const size_t padBetween=assetRelOffset-bundleBytes->size();
  const size_t totalFileSize=AddSize(AddSize(dataOffset,assetRelOffset),assetSize);
  // Write sorted object table (bundleId=1 < assetId>=2).
  WriteInteger(metadata,tableOff+0,uint64_t(bundleId),8);
  WriteInteger(metadata,tableOff+8,0,8);
  WriteInteger(metadata,tableOff+16,bundleBytes->size(),4);
  WriteInteger(metadata,tableOff+20,0,4);
  WriteInteger(metadata,tableOff+24,uint64_t(assetId),8);
  WriteInteger(metadata,tableOff+32,assetRelOffset,8);
  WriteInteger(metadata,tableOff+40,assetSize,4);
  WriteInteger(metadata,tableOff+44,1,4);
  Bytes prefix(dataOffset,0);
  std::copy_n(parts.headerHead.begin(),20,prefix.begin());
  std::copy_n(parts.headerHead.begin()+20,8,prefix.begin()+40);
  std::copy(metadata.begin(),metadata.end(),prefix.begin()+48);
  WriteInteger(prefix,20,metaSize,4,true);
  WriteInteger(prefix,24,totalFileSize,8,true);
  WriteInteger(prefix,32,dataOffset,8,true);
  auto checked=ParseSerialized(prefix,totalFileSize);
  Require(checked.order.size()==2&&checked.types.size()==2&&checked.externals.empty()&&checked.scriptCount==0&&
      checked.objects.at(bundleId).type==0&&checked.objects.at(assetId).type==1,
      "canonical standalone SerializedFile metadata validation failed");
  size_t streamBytes=0;
  for(const auto& stream:streams){
    Require(bool(stream.view)&&stream.offset<=stream.view->Size()&&stream.size<=stream.view->Size()-stream.offset,
      "canonical standalone resource stream range differs");
    streamBytes=AddSize(streamBytes,stream.size);
  }
  std::vector<EiemNativeViewWriter::Block> blocks;
  for(size_t left=AddSize(totalFileSize,streamBytes);left;){
    auto n=std::min(left,size_t(UINT32_MAX));
    blocks.push_back({n,n,0});
    left-=n;
  }
  std::vector<EiemNativeViewWriter::Member> members{{result.cab,4,0,totalFileSize}};
  if(streamBytes)members.push_back({result.cab+".resS",0,totalFileSize,streamBytes});
  auto envelope=std::make_shared<const Bytes>(EiemNativeViewWriter::Prefix(EiemAuthorMeshBundle::EnvelopeHeader(),blocks,members));
  auto metaLiteral=std::make_shared<const Bytes>(std::move(prefix));
  std::vector<std::shared_ptr<const EiemInputSpanView::View>> inputs;
  std::vector<EiemInputSpanView::Span> spans{
    {EiemInputSpanView::literalSource,0,envelope->size(),envelope},
    {EiemInputSpanView::literalSource,0,metaLiteral->size(),metaLiteral},
    {EiemInputSpanView::literalSource,0,bundleBytes->size(),bundleBytes}
  };
  result.literalBytes=AddSize(AddSize(envelope->size(),metaLiteral->size()),bundleBytes->size());
  if(padBetween){
    auto pad=std::make_shared<const Bytes>(padBetween,static_cast<unsigned char>(0));
    spans.push_back({EiemInputSpanView::literalSource,0,pad->size(),pad});
    result.literalBytes=AddSize(result.literalBytes,pad->size());
  }
  for(const auto& piece:payload.pieces){
    if(piece.bytes){
      spans.push_back({EiemInputSpanView::literalSource,0,piece.size,piece.bytes});
      result.literalBytes=AddSize(result.literalBytes,piece.size);
    }else{
      Require(bool(piece.view),"canonical standalone payload piece missing source view");
      const size_t idx=inputs.size();
      inputs.push_back(piece.view);
      spans.push_back({idx,piece.offset,piece.size,{}});
      result.streamedBytes=AddSize(result.streamedBytes,piece.size);
    }
  }
  for(const auto& stream:streams)if(stream.size){
    const size_t idx=inputs.size();
    inputs.push_back(stream.view);
    spans.push_back({idx,stream.offset,stream.size,{}});
    result.streamedBytes=AddSize(result.streamedBytes,stream.size);
  }
  std::vector<size_t> sizes;for(const auto& input:inputs)sizes.push_back(input->Size());
  result.view=std::make_shared<const EiemInputSpanView::View>(std::move(spans),sizes,
    [inputs=std::move(inputs)](size_t id,size_t at,unsigned char* out,size_t n){
      Require(inputs.at(id)->ReadAt(at,out,n)==n,"canonical standalone source read truncated");
    });
  return result;
}
} // namespace EiemNativeStandaloneInput
