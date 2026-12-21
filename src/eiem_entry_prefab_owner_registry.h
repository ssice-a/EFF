#pragma once
namespace Entry {
// Included inside namespace Entry right before eiem_entry_full_resource_reload.h.
//
// Canonical live prefab/owner lifecycle registry decoupled from native reload
// mechanics: tracks live world parts, helper NPC models, UI models, controlled
// clones, material-rule clones, raw prefab proxies, and prefab instantiate
// proxy caches in one single home with centralized pruning.
namespace PrefabOwnerRegistry {
using UnityApi::Ref;

struct RawPrefab { Ref proxy, source; };
struct ControlledCloneOwner { Ref root; std::string path; };
struct LivePart {
  Ref part, root;
  std::string path;
  bool persistent = false;
  Ref model;
  std::string ownershipError;
  bool ownerRecorded = false;
};
struct LiveHelperModel {
  Ref helper, root;
  bool hasModRenderers = false;
  mutable bool classified = false;
  mutable std::string cachedRenderType;
  mutable std::string cachedEntityType;
  bool IsSurfaceCandidate() const noexcept {
    if (cachedRenderType != "Character" && cachedRenderType != "Mix") return false;
    return cachedEntityType != "AbilityEntity" && cachedEntityType != "Projectile" &&
           cachedEntityType != "Interactive" && cachedEntityType != "FactoryRegion" &&
           cachedEntityType != "SocialBuilding";
  }
  bool IsClothOrPoseCandidate() const noexcept {
    if (cachedRenderType != "Character" && cachedRenderType != "Mix") return false;
    return cachedEntityType.empty() || cachedEntityType == "Character" || cachedEntityType == "Npc";
  }
  bool IsOwnerRelevant() const noexcept {
    return !classified || hasModRenderers || IsSurfaceCandidate();
  }
};
inline bool (*classifyHelperFn)(void* helper, std::string& outRenderType, std::string& outEntityType) noexcept = nullptr;
using UIRequestKey = std::pair<void*, int>;
struct LiveUIModel {
  Ref loader, root, parent, callback;
  std::string path;
  std::optional<int> request;
};

// Proxy observation caches (weak managed Refs — never retain native handles)
inline std::map<uint64_t, std::vector<Ref>> prefabProxiesByPath;
inline std::map<uint64_t, std::vector<Ref>> prefabProxySourcesByPath;
inline std::map<std::string, std::vector<RawPrefab>> rawPrefabsByPath;

// Controlled & global-rule clone observations
inline std::map<void*, Ref> controlledPrefabSources, pendingControlledClones;
inline std::map<void*, std::string> controlledPrefabPaths, pendingControlledClonePaths;
inline std::map<void*, ControlledCloneOwner> liveControlledClones;
inline std::map<void*, ControlledCloneOwner> liveMaterialClones;
inline std::set<void*> pendingMaterialClones;

// Authoritative game model/part/UI/helper owner tables
inline std::map<void*, LivePart> liveParts;
inline std::map<void*, LiveHelperModel> liveHelperModels;
inline std::map<void*, LiveUIModel> liveUIModels;
inline std::map<UIRequestKey, std::string> pendingUIModels;

inline uint64_t ownerRevision = 0;
inline uint64_t materialCloneRevision = 0;

inline void ForgetControlledClone(void* root) {
  if (liveControlledClones.erase(root)) ++ownerRevision;
  if (liveMaterialClones.erase(root)) ++materialCloneRevision;
  controlledPrefabSources.erase(root);
  controlledPrefabPaths.erase(root);
}

inline void PruneExpiredCaches(void (*onDeadRoot)(void*, bool) noexcept = nullptr) noexcept {
  if (!UnityApi::OnMainThreadFast()) return;
  try {
    // Pair of (rootKey, rootStillAlive). When rootStillAlive == false, the Unity
    // object was destroyed or GC-collected (raw key may even have been reused by
    // Boehm GC for an unrelated C# object!) so teardown MUST use DeadKeyPrune and
    // never dereference the key as a UnityEngine.Object.
    std::vector<std::pair<void*, bool>> deadRoots;
    // Plain C# proxy objects (PrefabInstantiateProxy / AssetProxy) are NOT UnityEngine.Object:
    // test weak GC handle target != nullptr instead of UnityApi::Alive() (m_CachedPtr read).
    auto pruneManagedRefMap = [](auto& m) {
      for (auto it = m.begin(); it != m.end();) {
        auto& vec = it->second;
        vec.erase(std::remove_if(vec.begin(), vec.end(),
                                 [](const Ref& r) { return r.Get() == nullptr; }),
                  vec.end());
        if (vec.empty()) it = m.erase(it);
        else ++it;
      }
    };
    pruneManagedRefMap(prefabProxiesByPath);
    pruneManagedRefMap(prefabProxySourcesByPath);
    for (auto it = rawPrefabsByPath.begin(); it != rawPrefabsByPath.end();) {
      auto& vec = it->second;
      vec.erase(std::remove_if(vec.begin(), vec.end(),
                               [](const RawPrefab& rp) {
                                 return rp.proxy.Get() == nullptr ||
                                        (rp.source.handle != 0 && !UnityApi::Alive(rp.source.Get()));
                               }),
                vec.end());
      if (vec.empty()) it = rawPrefabsByPath.erase(it);
      else ++it;
    }
    bool ownersChanged = false;
    for (auto it = liveControlledClones.begin(); it != liveControlledClones.end();) {
      if (!UnityApi::Alive(it->second.root.Get())) {
        deadRoots.emplace_back(it->first, false);
        it = liveControlledClones.erase(it);
        ownersChanged = true;
      } else {
        ++it;
      }
    }
    bool matClonesChanged = false;
    for (auto it = liveMaterialClones.begin(); it != liveMaterialClones.end();) {
      if (!UnityApi::Alive(it->second.root.Get())) {
        deadRoots.emplace_back(it->first, false);
        it = liveMaterialClones.erase(it);
        matClonesChanged = true;
      } else {
        ++it;
      }
    }
    for (auto it = liveParts.begin(); it != liveParts.end();) {
      if (it->second.part.Get() == nullptr) {
        if (void* r = it->second.root.Get()) deadRoots.emplace_back(r, UnityApi::Alive(r));
        it = liveParts.erase(it);
        ownersChanged = true;
      } else if (it->second.root.handle != 0 && !UnityApi::Alive(it->second.root.Get())) {
        if (void* r = it->second.root.Get()) deadRoots.emplace_back(r, false);
        it->second.root = {};
        it->second.path.clear();
        it->second.persistent = false;
        ownersChanged = true;
        ++it;
      } else {
        ++it;
      }
    }
    for (auto it = liveHelperModels.begin(); it != liveHelperModels.end();) {
      if (!UnityApi::Alive(it->second.root.Get())) {
        if (void* r = it->second.root.Get()) deadRoots.emplace_back(r, false);
        if (it->second.IsOwnerRelevant()) ownersChanged = true;
        it = liveHelperModels.erase(it);
      } else {
        ++it;
      }
    }
    for (auto it = liveUIModels.begin(); it != liveUIModels.end();) {
      if (!UnityApi::Alive(it->second.root.Get())) {
        deadRoots.emplace_back(it->first, false);
        it = liveUIModels.erase(it);
        ownersChanged = true;
      } else {
        ++it;
      }
    }
    if (pendingUIModels.size() > 256) {
      while (pendingUIModels.size() > 128) pendingUIModels.erase(pendingUIModels.begin());
    }
    if (ownersChanged) ++ownerRevision;
    if (matClonesChanged) ++materialCloneRevision;
    for (auto it = controlledPrefabSources.begin(); it != controlledPrefabSources.end();) {
      if (!UnityApi::Alive(it->second.Get())) {
        controlledPrefabPaths.erase(it->first);
        it = controlledPrefabSources.erase(it);
      } else {
        ++it;
      }
    }
    if (onDeadRoot) {
      for (const auto& [r, stillAlive] : deadRoots) {
        if (r) onDeadRoot(r, stillAlive);
      }
    }
  } catch (...) {}
}

}  // namespace PrefabOwnerRegistry
} // namespace Entry
