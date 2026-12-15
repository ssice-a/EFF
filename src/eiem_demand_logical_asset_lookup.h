#pragma once
#include <cctype>
#include <string>

namespace EiemLogicalAssetLookup {
inline bool EndsWithIgnoreCase(const std::string& value,const char* suffix,size_t suffixLen) noexcept {
 if(value.size()<suffixLen)return false;
 const size_t start=value.size()-suffixLen;
 for(size_t i=0;i<suffixLen;++i){
  const auto a=static_cast<unsigned char>(value[start+i]);
  const auto b=static_cast<unsigned char>(suffix[i]);
  if(std::tolower(a)!=std::tolower(b))return false;
 }
 return true;
}
inline bool EqualsIgnoreCase(const char* a,size_t aLen,const std::string& b) noexcept {
 if(aLen!=b.size())return false;
 for(size_t i=0;i<aLen;++i){
  if(std::tolower(static_cast<unsigned char>(a[i]))!=std::tolower(static_cast<unsigned char>(b[i])))return false;
 }
 return true;
}
// Standalone .mesh files and single-asset .asset files whose filename stem
// matches the declared asset name (e.g. s_actor_*_lod0.asset#S_actor_*_lod0)
// are indexed directly by path in Endfield's RuntimeManifestBinary, not as
// path##asset subassets. Checking path first avoids hundreds of synchronous
// TryGetAssetInfoFromPath DLogger.LogError stack traces and keeps them out of
// unresolved target discovery.
inline bool IsSingleNamedAsset(const std::string& path,const std::string& asset) noexcept {
 if(EndsWithIgnoreCase(path,".mesh",5))return true;
 if(!EndsWithIgnoreCase(path,".asset",6))return false;
 if(asset.empty())return true;
 const size_t slash=path.find_last_of("/\\");
 const size_t stemBegin=slash==std::string::npos?0:slash+1;
 const size_t stemEnd=path.size()-6;
 if(stemEnd<stemBegin)return false;
 return EqualsIgnoreCase(path.data()+stemBegin,stemEnd-stemBegin,asset);
}
template<class LookupByPath,class LookupByPathAndAsset>
bool Find(const std::string& path,LookupByPath&& byPath,LookupByPathAndAsset&& byPathAndAsset){
 const bool subasset=EndsWithIgnoreCase(path,".fbx",4)||EndsWithIgnoreCase(path,".asset",6);
 if(subasset)return byPathAndAsset()||byPath();
 return byPath()||byPathAndAsset();
}
template<class LookupByPath,class LookupByPathAndAsset>
bool Find(const std::string& path,const std::string& asset,LookupByPath&& byPath,LookupByPathAndAsset&& byPathAndAsset){
 if(IsSingleNamedAsset(path,asset))return byPath()||byPathAndAsset();
 return Find(path,std::forward<LookupByPath>(byPath),std::forward<LookupByPathAndAsset>(byPathAndAsset));
}
} // namespace EiemLogicalAssetLookup
