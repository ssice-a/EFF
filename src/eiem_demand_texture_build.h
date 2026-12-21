#pragma once
#include <atomic>
#include <deque>
#include <thread>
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

namespace detail {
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
  static constexpr uint64_t kMagic = 0x3244534444464645ULL; // "EFFDDSD2"
  uint64_t magic = kMagic;
  uint64_t snap[9]{};
  uint64_t off=0,len=0;
  unsigned char digest[32]{};
};
static_assert(sizeof(DigestDiskRecord)==128,"DigestDiskRecord must stay 128 bytes");
struct DigestStore {
  static constexpr size_t kMaxDigestEntries=16384;
  std::mutex mutex;
  std::map<DigestKey,std::array<unsigned char,32>> cache;
  std::deque<DigestKey> order;
  size_t diskRecordCount=0;
  bool loaded=false;
  bool writeDisabled=false;
  std::filesystem::path loadedDir;

  void InsertBoundedLocked(const DigestKey& k,const std::array<unsigned char,32>& dg){
    auto [it,inserted]=cache.emplace(k,dg);
    if(!inserted){it->second=dg;return;}
    order.push_back(k);
    while(cache.size()>kMaxDigestEntries&&!order.empty()){
      cache.erase(order.front());
      order.pop_front();
    }
  }
  void EnsureLoadedLocked(){
    if(R::snapshotDirectory.empty())return;
    if(loaded&&loadedDir==R::snapshotDirectory)return;
    loaded=true;
    writeDisabled=false;
    loadedDir=R::snapshotDirectory;
    cache.clear();
    order.clear();
    diskRecordCount=0;
    std::error_code ec;
    const auto cachePath=R::snapshotDirectory/L"dds_digest_v2.cache";
    if(!std::filesystem::is_regular_file(cachePath,ec))return;
    const auto fileBytes=std::filesystem::file_size(cachePath,ec);
    const size_t totalRecs=(!ec&&fileBytes>=sizeof(DigestDiskRecord))?size_t(fileBytes/sizeof(DigestDiskRecord)):0;
    if(!ec&&(fileBytes%sizeof(DigestDiskRecord))!=0){
      // Truncate any torn trailing record from a prior crash so future appends stay aligned.
      std::filesystem::resize_file(cachePath,totalRecs*sizeof(DigestDiskRecord),ec);
    }
    diskRecordCount=totalRecs;
    std::ifstream in(cachePath,std::ios::binary);
    if(totalRecs>kMaxDigestEntries){
      in.seekg(std::streamoff((totalRecs-kMaxDigestEntries)*sizeof(DigestDiskRecord)),std::ios::beg);
    }
    DigestDiskRecord rec{};
    while(in.read(reinterpret_cast<char*>(&rec),sizeof(rec))){
      if(rec.magic!=DigestDiskRecord::kMagic||rec.snap[8]==0||rec.len==0||rec.off>rec.snap[7]||rec.len>rec.snap[7]-rec.off)continue;
      DigestKey k{};
      for(size_t i=0;i<9;++i)k.snap[i]=rec.snap[i];
      k.off=rec.off;k.len=rec.len;
      std::array<unsigned char,32> dg{};
      std::memcpy(dg.data(),rec.digest,32);
      InsertBoundedLocked(k,dg);
    }
  }
  void PersistBatchLocked(const std::vector<std::pair<DigestKey,std::array<unsigned char,32>>>& batch){
    if(batch.empty()||writeDisabled||R::snapshotDirectory.empty())return;
    std::vector<DigestDiskRecord> recs;
    recs.reserve(batch.size());
    for(const auto& [dKey,pixelDigest]:batch){
      if(dKey.snap[8]==0)continue;
      DigestDiskRecord rec{};
      for(size_t i=0;i<9;++i)rec.snap[i]=dKey.snap[i];
      rec.off=dKey.off;rec.len=dKey.len;
      std::memcpy(rec.digest,pixelDigest.data(),32);
      recs.push_back(rec);
    }
    if(recs.empty())return;
    std::error_code ec;
    std::filesystem::create_directories(R::snapshotDirectory,ec);
    if(ec){writeDisabled=true;return;}
    const auto cachePath=R::snapshotDirectory/L"dds_digest_v2.cache";
    if(diskRecordCount+recs.size()>=kMaxDigestEntries*2){
      const auto tmpPath=R::snapshotDirectory/(L"dds_digest_v2."+std::to_wstring(GetCurrentProcessId())+L".tmp");
      std::ofstream out(tmpPath,std::ios::binary|std::ios::trunc);
      if(!out){writeDisabled=true;return;}
      size_t written=0;
      for(const auto& k:order){
        auto it=cache.find(k);
        if(it==cache.end()||k.snap[8]==0)continue;
        DigestDiskRecord rec{};
        for(size_t i=0;i<9;++i)rec.snap[i]=k.snap[i];
        rec.off=k.off;rec.len=k.len;
        std::memcpy(rec.digest,it->second.data(),32);
        out.write(reinterpret_cast<const char*>(&rec),sizeof(rec));
        ++written;
      }
      out.flush();
      const bool ok=out.good();
      out.close();
      if(ok&&MoveFileExW(tmpPath.c_str(),cachePath.c_str(),MOVEFILE_REPLACE_EXISTING)){
        diskRecordCount=written;
      }else{
        std::filesystem::remove(tmpPath,ec);
        writeDisabled=true;
      }
    }else{
      std::ofstream out(cachePath,std::ios::binary|std::ios::app);
      if(!out){writeDisabled=true;return;}
      out.write(reinterpret_cast<const char*>(recs.data()),std::streamsize(recs.size()*sizeof(DigestDiskRecord)));
      out.flush();
      if(out.good())diskRecordCount+=recs.size();
      else writeDisabled=true;
    }
  }
  void ClearVolatileLocked(){
    for(auto it=cache.begin();it!=cache.end();){
      if(it->first.snap[8]==0)it=cache.erase(it);
      else ++it;
    }
    order.erase(std::remove_if(order.begin(),order.end(),[](const DigestKey& k){return k.snap[8]==0;}),order.end());
  }
  void PersistLocked(const DigestKey& dKey,const std::array<unsigned char,32>& pixelDigest){
    if(dKey.snap[8]==0||writeDisabled||R::snapshotDirectory.empty())return;
    PersistBatchLocked({{dKey,pixelDigest}});
  }
};
inline DigestStore& GlobalDigestStore(){
  static DigestStore store;
  return store;
}
} // namespace detail

// Evict non-USN (snap[8] == 0) RAM-only digest entries on F10 hot-reload so edited
// DDS files on USN-disabled drives never serve a stale digest across generations.
inline void ClearVolatileDigests() noexcept {
  try {
    auto& store=detail::GlobalDigestStore();
    std::lock_guard<std::mutex> lock(store.mutex);
    store.ClearVolatileLocked();
  } catch (...) {}
}

// Thread-safe content-addressed DDS pixel digest lookup & computation.
// Cache hit takes microseconds with zero disk I/O; cache miss hashes in 256 KiB
// chunks outside any lock, verifies file stability (size + LastWrite + NTFS USN)
// before caching, and persists NTFS USN-keyed records to dds_digest_v1.cache.
inline std::array<unsigned char,32> ComputeOrLoadDigest(const A::Texture& author,bool persistNow=true){
  const auto& d=author.replacement;
  auto dds=author.dds;
  R::File::SnapshotKey snapKey{};
  const bool hasSnapKey=dds&&dds->GetSnapshotKey(snapKey);
  const bool canPersist=hasSnapKey&&snapKey[8]!=0;
  const detail::DigestKey dKey{snapKey,uint64_t(author.ddsReadOffset),uint64_t(d.bytes)};
  auto& store=detail::GlobalDigestStore();
  if(hasSnapKey){
    std::array<unsigned char,32> cached{};
    bool hit=false;
    {
      std::lock_guard<std::mutex> lock(store.mutex);
      store.EnsureLoadedLocked();
      if(auto it=store.cache.find(dKey);it!=store.cache.end()){cached=it->second;hit=true;}
    }
    if(hit){
      dds->VerifyStable();
      return cached;
    }
  }
  auto pixelDigest=ShaStream(d.bytes,[&](size_t at,unsigned char* out,size_t n){
    dds->ReadAt(author.ddsReadOffset+at,out,n);
  });
  // Verify the source DDS was not modified in-place mid-hash before trusting or persisting the digest.
  dds->VerifyStable();
  if(hasSnapKey){
    std::lock_guard<std::mutex> lock(store.mutex);
    store.EnsureLoadedLocked();
    store.InsertBoundedLocked(dKey,pixelDigest);
    if(canPersist&&persistNow)store.PersistLocked(dKey,pixelDigest);
  }
  return pixelDigest;
}

// Pre-warm cold 4K DDS digests in parallel across worker threads (pure C++ File::ReadAt
// + BCrypt SHA-256, zero IL2CPP calls). Spawns zero threads when all digests are warm,
// runs work on the calling thread as well (spawning workers-1 helpers), safely joins on
// any thread-creation error, and flushes all newly computed digests in one batched write.
inline void PrewarmDigestsParallel(const std::vector<std::shared_ptr<const A::Texture>>& textures){
  if(textures.size()<2)return;
  auto& store=detail::GlobalDigestStore();
  struct ColdJob {
    std::shared_ptr<const A::Texture> tex;
    detail::DigestKey key{};
    std::array<unsigned char,32> digest{};
    bool ok=false;
  };
  std::vector<ColdJob> cold;
  std::set<detail::DigestKey> seen;
  {
    std::lock_guard<std::mutex> lock(store.mutex);
    store.EnsureLoadedLocked();
    for(const auto& tex:textures){
      if(!tex||!tex->dds||tex->input||tex->replacement.bytes<256*1024)continue;
      R::File::SnapshotKey snapKey{};
      if(!tex->dds->GetSnapshotKey(snapKey))continue;
      const detail::DigestKey dKey{snapKey,uint64_t(tex->ddsReadOffset),uint64_t(tex->replacement.bytes)};
      if(store.cache.count(dKey)||!seen.insert(dKey).second)continue;
      ColdJob job{};job.tex=tex;job.key=dKey;
      cold.push_back(std::move(job));
    }
  }
  if(cold.size()<2)return;
  const unsigned hw=std::thread::hardware_concurrency();
  const size_t workers=std::min<size_t>(cold.size(),std::max<size_t>(2,std::min<size_t>(6,hw?hw:4)));
  std::atomic<size_t> next{0};
  auto runWorker=[&]{
    for(;;){
      const size_t idx=next.fetch_add(1,std::memory_order_relaxed);
      if(idx>=cold.size())break;
      try{
        const auto& tex=*cold[idx].tex;
        auto dg=ShaStream(tex.replacement.bytes,[&](size_t at,unsigned char* out,size_t n){
          tex.dds->ReadAt(tex.ddsReadOffset+at,out,n);
        });
        tex.dds->VerifyStable();
        cold[idx].digest=dg;
        cold[idx].ok=true;
      }catch(...){}
    }
  };
  struct ThreadJoinGuard {
    std::vector<std::thread> pool;
    ~ThreadJoinGuard(){for(auto& t:pool)if(t.joinable())t.join();}
  } guard;
  guard.pool.reserve(workers-1);
  for(size_t w=1;w<workers;++w){
    try{ guard.pool.emplace_back(runWorker); }
    catch(...){ break; }
  }
  runWorker();
  for(auto& t:guard.pool)if(t.joinable())t.join();
  std::vector<std::pair<detail::DigestKey,std::array<unsigned char,32>>> batch;
  batch.reserve(cold.size());
  {
    std::lock_guard<std::mutex> lock(store.mutex);
    store.EnsureLoadedLocked();
    for(const auto& job:cold){
      if(!job.ok)continue;
      if(!store.cache.count(job.key))batch.emplace_back(job.key,job.digest);
      store.InsertBoundedLocked(job.key,job.digest);
    }
    if(!batch.empty())store.PersistBatchLocked(batch);
  }
}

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
  const auto pixelDigest=ComputeOrLoadDigest(author);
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
