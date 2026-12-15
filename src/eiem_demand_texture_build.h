#pragma once
#include <deque>
#include "eiem_demand_author_resources.h"
#include "eiem_demand_generation_diff.h"
#include "eiem_native_standalone_input.h"

// DDS owns the pixels. INI owns the resource identity and sampler. The current
// game's Texture2D supplies the native serialization and streaming policy.
namespace EiemDemandTextureBuild {
using namespace EiemNativeInput;
namespace A=EiemDemandAuthorResources;namespace R=EiemNativeRandomAccess;
namespace P=EiemNativeSerializedSplice;
namespace S=EiemNativeStandaloneInput;
inline std::shared_ptr<const A::Texture> Build(const A::Texture& author,R::Reader& reader,
    size_t memberIndex,const SerializedLayout& layout,int64_t sourceId,R::ReadRange lease){
  Require(author.dds&&!author.input,"DDS Texture builder requires an unopened native input");
  const auto& member=reader.directory.members.at(memberIndex);const auto& type=layout.types.at(layout.objects.at(sourceId).type);
  Require(type.classId==28,"logical Texture template is not Texture2D");
  std::set<std::string> selected;
  for(auto node:type.nodes[0].children){const auto& name=type.nodes[node].name;if(name!="image data")selected.insert(name);}
  auto fields=reader.Fields(member,layout,sourceId,selected);
  Require(ArrayValue(type,fields.at("m_PlatformBlob")).count==0&&Integer(fields.at("m_ImageCount"))==1&&Integer(fields.at("m_TextureDimension"))==2,
    "logical Texture template must be an ordinary 2D texture");
  const auto& d=author.replacement;Require(d.bytes<=INT_MAX,"DDS pixels exceed native Texture2D size");
  auto& stream=fields.at("m_StreamData");
  auto& streamPath=Child(type,stream,"path");
  auto& streamSize=Child(type,stream,"size");
  auto& streamingFlag=fields.at("m_StreamingMipmaps");
  const auto readable=fields.find("m_IsReadable");
  const bool fullChain=(std::max(d.width,d.height)>>(d.mips-1))==1;
  const bool blockAligned=d.format==4||((d.width&3)==0&&(d.height&3)==0);
  // External pixel storage and residency policy are independent in Texture2D.
  // Unity's async .resS texture loader rejects block-compressed textures whose
  // base dimensions are not multiples of 4 (falling back to solid white), so
  // keep non-4x4-aligned BC textures inline in image data.
  const bool externalPixels=blockAligned&&Integer(streamSize)&&!streamPath.raw.empty();
  const bool streamed=externalPixels&&d.mips>1&&fullChain&&Integer(streamingFlag)&&
    readable!=fields.end()&&!Integer(readable->second);
  auto dds=author.dds;
  // Content-addressed CAB/PathID deduplicates identical textures across outfits and across Mods in VRAM.
  // Cache exact 32-byte SHA-256 digests keyed by NTFS SnapshotKey (vol, fileId, size, timestamps, range, USN)
  // + pixel slice offset/length in memory AND `.eff-cache/snapshots/dds_digest_v1.cache` so repeated spawns,
  // F10 reloads, and subsequent game launches skip synchronous 200-350 MB main-thread disk hashing!
  std::array<unsigned char,32> pixelDigest{};
  bool digestHit=false;
  R::File::SnapshotKey snapKey{};
  const bool hasSnapKey=dds->GetSnapshotKey(snapKey);
  struct DigestKey {
    R::File::SnapshotKey snap{};
    uint64_t off=0,len=0;
    bool operator<(const DigestKey& o)const noexcept {
      if(snap!=o.snap)return snap<o.snap;
      if(off!=o.off)return off<o.off;
      return len<o.len;
    }
  };
  struct DigestDiskRecord {
    uint64_t snap[9]{};
    uint64_t off=0,len=0;
    unsigned char digest[32]{};
  };
  constexpr size_t kMaxDigestEntries=16384;
  static std::mutex digestCacheMutex;
  static std::map<DigestKey,std::array<unsigned char,32>> digestCache;
  static std::deque<DigestKey> digestOrder;
  static size_t diskRecordCount=0;
  static bool digestCacheLoaded=false;
  auto insertBounded=[&](const DigestKey& k,const std::array<unsigned char,32>& dg){
    auto [it,inserted]=digestCache.emplace(k,dg);
    if(!inserted){it->second=dg;return;}
    digestOrder.push_back(k);
    while(digestCache.size()>kMaxDigestEntries&&!digestOrder.empty()){
      digestCache.erase(digestOrder.front());
      digestOrder.pop_front();
    }
  };
  const DigestKey dKey{snapKey,uint64_t(author.ddsReadOffset),uint64_t(d.bytes)};
  if(hasSnapKey){
    std::lock_guard<std::mutex> lock(digestCacheMutex);
    if(!digestCacheLoaded&&!R::snapshotDirectory.empty()){
      digestCacheLoaded=true;
      std::error_code ec;
      const auto cachePath=R::snapshotDirectory/L"dds_digest_v1.cache";
      if(std::filesystem::is_regular_file(cachePath,ec)){
        const auto fileBytes=std::filesystem::file_size(cachePath,ec);
        const size_t totalRecs=(!ec&&fileBytes>=sizeof(DigestDiskRecord))?size_t(fileBytes/sizeof(DigestDiskRecord)):0;
        diskRecordCount=totalRecs;
        std::ifstream in(cachePath,std::ios::binary);
        // If disk cache grew beyond kMaxDigestEntries, read the MOST RECENT kMaxDigestEntries records!
        if(totalRecs>kMaxDigestEntries){
          in.seekg(std::streamoff((totalRecs-kMaxDigestEntries)*sizeof(DigestDiskRecord)),std::ios::beg);
        }
        DigestDiskRecord rec{};
        while(in.read(reinterpret_cast<char*>(&rec),sizeof(rec))){
          DigestKey k{};
          for(size_t i=0;i<9;++i)k.snap[i]=rec.snap[i];
          k.off=rec.off;k.len=rec.len;
          std::array<unsigned char,32> dg{};
          std::memcpy(dg.data(),rec.digest,32);
          insertBounded(k,dg);
        }
      }
    }
    if(auto it=digestCache.find(dKey);it!=digestCache.end()){
      pixelDigest=it->second;
      digestHit=true;
    }
  }
  if(!digestHit){
    // Stream-hash the active DDS pixel payload in 64 KiB chunks (zero full-file RAM copy).
    pixelDigest=ShaStream(d.bytes,[&](size_t at,unsigned char* out,size_t n){
      dds->ReadAt(author.ddsReadOffset+at,out,n);
    });
    if(hasSnapKey){
      std::lock_guard<std::mutex> lock(digestCacheMutex);
      insertBounded(dKey,pixelDigest);
      // Persist only when NTFS USN (snapKey[8]) is non-zero so file edits invalidate deterministically.
      if(snapKey[8]!=0&&!R::snapshotDirectory.empty()){
        std::error_code ec;
        std::filesystem::create_directories(R::snapshotDirectory,ec);
        const auto cachePath=R::snapshotDirectory/L"dds_digest_v1.cache";
        if(diskRecordCount>=kMaxDigestEntries*2){
          // Compact on-disk cache back down to deduplicated live entries (bounded size forever).
          std::ofstream out(cachePath,std::ios::binary|std::ios::trunc);
          if(out){
            size_t written=0;
            for(const auto& k:digestOrder){
              auto it=digestCache.find(k);
              if(it==digestCache.end())continue;
              DigestDiskRecord rec{};
              for(size_t i=0;i<9;++i)rec.snap[i]=k.snap[i];
              rec.off=k.off;rec.len=k.len;
              std::memcpy(rec.digest,it->second.data(),32);
              out.write(reinterpret_cast<const char*>(&rec),sizeof(rec));
              ++written;
            }
            diskRecordCount=written;
          }
        }else{
          std::ofstream out(cachePath,std::ios::binary|std::ios::app);
          if(out){
            DigestDiskRecord rec{};
            for(size_t i=0;i<9;++i)rec.snap[i]=snapKey[i];
            rec.off=dKey.off;rec.len=dKey.len;
            std::memcpy(rec.digest,pixelDigest.data(),32);
            out.write(reinterpret_cast<const char*>(&rec),sizeof(rec));
            ++diskRecordCount;
          }
        }
      }
    }
  }
  auto contentHex=Hex(pixelDigest.data(),pixelDigest.size());
  std::transform(contentHex.begin(),contentHex.end(),contentHex.begin(),[](unsigned char c){return char(std::tolower(c));});
  const std::string canonicalName="eff_tex_"+contentHex.substr(0,16);

  for(const auto& edit:std::vector<std::pair<const char*,uint64_t>>{{"m_Width",d.width},{"m_Height",d.height},
      {"m_MipCount",d.mips},{"m_TextureFormat",d.format},{"m_CompleteImageSize",d.bytes},
      {"m_MipsStripped",0},{"m_IsPreProcessed",0}})
    SetInteger(type,fields.at(edit.first),edit.second);
  SetInteger(type,streamingFlag,streamed);
  SetString(type,fields.at("m_Name"),canonicalName);
  if(author.settings.hasLinear)SetInteger(type,fields.at("m_ColorSpace"),author.settings.linear?0:1);
  auto& sampling=fields.at("m_TextureSettings");SetInteger(type,Child(type,sampling,"m_FilterMode"),author.settings.filter);
  SetInteger(type,Child(type,sampling,"m_Aniso"),author.settings.aniso);SetFloat(type,Child(type,sampling,"m_MipBias"),author.settings.mipBias);
  for(const auto* name:{"m_WrapU","m_WrapV","m_WrapW"})SetInteger(type,Child(type,sampling,name),author.settings.wrap);
  SetString(type,streamPath,"");
  SetInteger(type,Child(type,stream,"offset"),0);SetInteger(type,streamSize,externalPixels?d.bytes:0);

  // Global cross-character / cross-slot / cross-Mod content-addressed identity:
  // Exclude donor bundle path, asset name, member CAB, and donor PathID so
  // identical DDS pixels with identical effective Texture2D fields + Unity schema
  // share ONE canonical CAB/PathID and ONE VRAM Texture2D across all characters.
  (void)lease;
  const auto canonicalParts=S::InspectCanonicalSingleAsset(reader,memberIndex,layout,sourceId);
  EiemRuntimeAuthorDirectory::Writer identity;identity.S("eff-dds-texture/4");
  identity.S(contentHex);
  identity.N(canonicalParts.headerHead.size());identity.b.insert(identity.b.end(),canonicalParts.headerHead.begin(),canonicalParts.headerHead.end());
  identity.N(canonicalParts.metaHead.size());identity.b.insert(identity.b.end(),canonicalParts.metaHead.begin(),canonicalParts.metaHead.end());
  identity.N(canonicalParts.metaTail.size());identity.b.insert(identity.b.end(),canonicalParts.metaTail.begin(),canonicalParts.metaTail.end());
  identity.N(canonicalParts.bundleType.nativeRecord.size());identity.b.insert(identity.b.end(),canonicalParts.bundleType.nativeRecord.begin(),canonicalParts.bundleType.nativeRecord.end());
  identity.N(canonicalParts.bundleTemplateBytes.size());identity.b.insert(identity.b.end(),canonicalParts.bundleTemplateBytes.begin(),canonicalParts.bundleTemplateBytes.end());
  identity.N(canonicalParts.assetType.nativeRecord.size());identity.b.insert(identity.b.end(),canonicalParts.assetType.nativeRecord.begin(),canonicalParts.assetType.nativeRecord.end());
  for(const auto& field:fields){
    auto bytes=EncodeValue(type,field.second);
    identity.N(bytes.size());identity.b.insert(identity.b.end(),bytes.begin(),bytes.end());
  }
  auto digest=Sha(identity.b.data(),identity.b.size());
  auto token=Hex(digest.data(),digest.size());
  std::transform(token.begin(),token.end(),token.begin(),[](unsigned char c){return char(std::tolower(c));});
  if(externalPixels){
    const auto cab="CAB-"+token.substr(0,32);
    SetString(type,streamPath,"archive:/"+cab+"/"+cab+".resS");
  }
  auto pixels=std::make_shared<const EiemInputSpanView::View>(
    std::vector<EiemInputSpanView::Span>{{0,author.ddsReadOffset,d.bytes,{}}},std::vector<size_t>{dds->Size()},
    [dds](size_t source,size_t at,unsigned char* out,size_t n){Require(!source,"DDS source index differs");dds->ReadAt(at,out,n);});
  P::RangePayload payload;size_t output=0;
  for(auto node:type.nodes[0].children){const auto& name=type.nodes[node].name;
    if(name=="image data"){
      Require(type.nodes[node].type=="TypelessData","Texture2D image schema differs");
      Bytes count;AppendInteger(count,externalPixels?0:d.bytes,4);auto literal=std::make_shared<const Bytes>(std::move(count));
      payload.pieces.push_back({0,4,literal,{}});output+=4;
      if(!externalPixels){payload.pieces.push_back({0,d.bytes,{},pixels});output+=d.bytes;}
      if(type.nodes[node].align&&(output&3)){auto pad=std::make_shared<const Bytes>(4-(output&3),0);payload.pieces.push_back({0,pad->size(),pad,{}});output+=pad->size();}
    }else{Bytes encoded(output&3);WriteValue(type,fields.at(name),encoded);encoded.erase(encoded.begin(),encoded.begin()+(output&3));
      auto literal=std::make_shared<const Bytes>(std::move(encoded));payload.pieces.push_back({0,literal->size(),literal,{}});output+=literal->size();}
  }
  if(type.nodes[0].align&&(output&3)){auto pad=std::make_shared<const Bytes>(4-(output&3),0);payload.pieces.push_back({0,pad->size(),pad,{}});}
  std::vector<S::StreamRange> streams;
  if(externalPixels)streams.push_back({0,d.bytes,pixels});
  auto native=S::BuildCanonicalSingleAsset(canonicalParts,std::move(payload),token,streams);
  auto result=std::make_shared<A::Texture>(author);result->input=native.view;result->cab=native.cab;result->id=native.asset.second;result->name=author.declaration.id;
  result->contentHash=std::move(contentHex);
  result->nativeMipStreaming=streamed;
  result->metadataReadBytes+=reader.stats.encodedBytes;dds->VerifyStable();return result;
}
}
