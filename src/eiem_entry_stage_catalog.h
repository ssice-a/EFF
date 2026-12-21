#pragma once
namespace Entry { namespace RuntimeStage {
// Sub-header of eiem_entry_stage.h (included inside namespace RuntimeStage): game operator/weapon catalog.
bool IsPreferredPostModelPath(const std::string& path) noexcept {
  return path.find("/actors/postmodels/characters/") != std::string::npos;
}

void RecordDiscoveredGamePrefab(const std::string& rawStem, const std::string& rawPath) {
  if (rawPath.size() <= 7) return;
  auto path = FullResourceReload::NormalizeAssetPath(rawPath);
  if (path.compare(path.size() - 7, 7, ".prefab") != 0) return;
  auto stem = EiemRigProfile::NormalizeKey(rawStem);
  if (stem.empty()) {
    const auto slash = path.find_last_of('/');
    std::string base = slash == std::string::npos ? path : path.substr(slash + 1);
    if (base.size() > 7) base.resize(base.size() - 7);
    for (const char* suffix : {"_postmodel", "_uimodel", "_model"}) {
      const size_t slen = std::strlen(suffix);
      if (base.size() > slen && base.compare(base.size() - slen, slen, suffix) == 0) {
        base.resize(base.size() - slen);
        break;
      }
    }
    stem = base;
  }
  if (stem.empty()) return;
  auto it = discoveredGamePrefabs.find(stem);
  if (it == discoveredGamePrefabs.end() ||
      (!IsPreferredPostModelPath(it->second) && IsPreferredPostModelPath(path))) {
    discoveredGamePrefabs[stem] = path;
  }
  const auto shortCode = EiemRigProfile::ShortCharacter(stem);
  if (!shortCode.empty() && shortCode != stem) {
    auto sIt = discoveredShortToStem.find(shortCode);
    if (sIt == discoveredShortToStem.end() ||
        (!IsPreferredPostModelPath(discoveredGamePrefabs[sIt->second]) && IsPreferredPostModelPath(path))) {
      discoveredShortToStem[shortCode] = stem;
    }
  }
}

void ProbeAndRegisterCharacterStem(const std::string& rawStem) noexcept {
  auto stem = EiemRigProfile::NormalizeKey(rawStem);
  if (stem.size() < 7 || stem.compare(0, 4, "chr_") != 0) return;
  for (const char* suffix : {"_postmodel", "_uimodel", "_model"}) {
    const size_t slen = std::strlen(suffix);
    if (stem.size() > slen && stem.compare(stem.size() - slen, slen, suffix) == 0) {
      stem.resize(stem.size() - slen);
      break;
    }
  }
  if (discoveredGamePrefabs.count(stem) && IsPreferredPostModelPath(discoveredGamePrefabs[stem])) return;
  const std::string candidates[] = {
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + "_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + ".prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + "01_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + "02_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + stem + "03_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/" + stem + "_uimodel.prefab",
      "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/" + stem + ".prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/npc/" + stem + "_postmodel.prefab",
      "assets/beyond/dynamicassets/gameplay/actors/postmodels/npc/" + stem + ".prefab",
  };
  for (const auto& candidate : candidates) {
    if (CheckGameResourceExists(candidate)) {
      RecordDiscoveredGamePrefab(stem, candidate);
      return;
    }
  }
}

void ProbeShortCodeToStem(const std::string& rawShort) noexcept {
  if (!api.checkExists) return;
  // Wait until the game world/VFS is initialized so we never permanently poison probedShortCodes at startup.
  if (discoveredGamePrefabs.empty() && FullResourceReload::liveParts.empty() && FullResourceReload::liveUIModels.empty())
    return;
  const auto shortCode = EiemRigProfile::ShortCharacter(EiemRigProfile::NormalizeKey(rawShort));
  if (shortCode.size() < 2 || shortCode.size() > 32) return;
  if (EiemCharacterMods::IsNpcId(shortCode) || EiemCharacterMods::IsWeaponId(shortCode)) return;
  if (discoveredShortToStem.count(shortCode) || probedShortCodes.count(shortCode)) return;
  // Cap to at most 1 short-code VFS probe per frame so startup/panel opening never hitches.
  static int lastProbeFrame = -2;
  if (RuntimeShapes::lastFrame >= 0 && RuntimeShapes::lastFrame == lastProbeFrame) return;
  lastProbeFrame = RuntimeShapes::lastFrame;
  probedShortCodes.insert(shortCode);
  auto probeRange = [&](int lo, int hi, const char* prefix, const char* suffix) -> bool {
    for (int id = lo; id <= hi; ++id) {
      char stemBuf[64];
      std::snprintf(stemBuf, sizeof(stemBuf), "chr_%04d_%s", id, shortCode.c_str());
      const std::string p = std::string(prefix) + stemBuf + suffix;
      if (CheckGameResourceExists(p)) {
        RecordDiscoveredGamePrefab(stemBuf, p);
        return true;
      }
    }
    return false;
  };
  if (probeRange(1, 60, "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/", "_postmodel.prefab")) return;
  if (probeRange(61, 120, "assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/", "_postmodel.prefab")) return;
  if (probeRange(1, 60, "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/", "_uimodel.prefab")) return;
  probeRange(61, 120, "assets/beyond/dynamicassets/gameplay/prefabs/uimodels/", "_uimodel.prefab");
}

void* FindZeroInstanceMethod(void* klass, const char* name, bool stopAtValueType = false) noexcept {
  for (; klass; klass = il2cpp_class_get_parent(klass)) {
    if (stopAtValueType) {
      const char* kn = il2cpp_class_get_name(klass);
      const char* kns = il2cpp_class_get_namespace(klass);
      if (kns && std::strcmp(kns, "System") == 0 && kn &&
          (std::strcmp(kn, "ValueType") == 0 || std::strcmp(kn, "Object") == 0))
        break;
    }
    void* it = nullptr;
    void* found = nullptr;
    while (auto m = il2cpp_class_get_methods(klass, &it)) {
      const char* mname = il2cpp_method_get_name(m);
      uint32_t impl = 0;
      if (mname && std::strcmp(mname, name) == 0 &&
          il2cpp_method_get_param_count(m) == 0 &&
          !(il2cpp_method_get_flags(m, &impl) & 0x10) &&
          ((MInfo*)m)->mp) {
        if (found) return nullptr;
        found = m;
      }
    }
    if (found) return found;
  }
  return nullptr;
}

bool IsSystemStringObject(void* obj) noexcept {
  if (!obj) return false;
  auto k = il2cpp_object_get_class(obj);
  if (!k) return false;
  const char* n = il2cpp_class_get_name(k);
  const char* ns = il2cpp_class_get_namespace(k);
  return n && std::strcmp(n, "String") == 0 && ns && std::strcmp(ns, "System") == 0;
}

struct CachedI18nStructAccessor {
  void* method = nullptr;
  bool methodIsToString = false;
  void* field = nullptr;
  int fieldType = 0;
  size_t fieldRel = 0;
  bool resolved = false;
};
struct CachedNameAccessor {
  enum class Kind : uint8_t { Unresolved, None, Getter, StringField, StructField, ObjField };
  Kind kind = Kind::Unresolved;
  void* member = nullptr;
  size_t fieldRel = 0;
  void* structClass = nullptr;
  size_t structSize = 0;
  uint8_t missCount = 0;
};
std::unordered_map<void*, CachedI18nStructAccessor> cachedI18nStructAccessors;
std::unordered_map<void*, CachedNameAccessor> cachedNameAccessors;

std::string ExtractTableLocalizedNameFromRaw(void* selfPtr, size_t rawSize, void* dk,
                                             bool isUnboxedValueType, std::string* diag = nullptr) noexcept {
  if (!selfPtr || !dk) return {};
  try {
    auto fieldRelOffset = [](void* f) noexcept -> size_t {
      const size_t off = il2cpp_field_get_offset(f);
      constexpr size_t kBoxHeader = sizeof(void*) * 2;
      return off >= kBoxHeader ? (off - kBoxHeader) : off;
    };
    auto readFieldPtrSafe = [&](void* f, size_t rel) noexcept -> void* {
      if (!isUnboxedValueType) return ReadFieldPtr(selfPtr, f);
      if (rel + sizeof(void*) > rawSize) return nullptr;
      void* p = nullptr;
      std::memcpy(&p, reinterpret_cast<const uint8_t*>(selfPtr) + rel, sizeof(p));
      return p;
    };
    auto readFieldStructSafe = [&](void* f, size_t rel, void* dst, size_t sz) noexcept -> bool {
      if (!isUnboxedValueType) {
        il2cpp_field_get_value(selfPtr, f, dst);
        return true;
      }
      if (rel + sz > rawSize) return false;
      std::memcpy(dst, reinterpret_cast<const uint8_t*>(selfPtr) + rel, sz);
      return true;
    };
    auto invokeI18nStruct = [](void* rawStruct, size_t structBytes, void* structClass) -> std::string {
      if (!rawStruct || !structClass) return {};
      auto& acc = cachedI18nStructAccessors[structClass];
      if (!acc.resolved) {
        acc.resolved = true;
        for (const char* mname : {"get_text", "GetText", "get_Text", "ToString"}) {
          if (auto m = FindZeroInstanceMethod(structClass, mname, true)) {
            acc.method = m;
            acc.methodIsToString = (std::strcmp(mname, "ToString") == 0);
            break;
          }
        }
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(structClass, &fit)) {
          if (il2cpp_field_get_flags(f) & 0x10) continue;
          auto ft = il2cpp_field_get_type(f);
          if (!ft) continue;
          const int fc = il2cpp_type_get_type(ft);
          const size_t off = il2cpp_field_get_offset(f);
          constexpr size_t kBoxHeader = sizeof(void*) * 2;
          const size_t rel = off >= kBoxHeader ? (off - kBoxHeader) : off;
          if ((fc == 0x0a || fc == 0x0b) && api.i18nGetTextId) {
            acc.field = f; acc.fieldType = fc; acc.fieldRel = rel; break;
          }
          if (fc == 0x0e && api.i18nGetTextStr) {
            acc.field = f; acc.fieldType = fc; acc.fieldRel = rel; break;
          }
        }
      }
      // 1. Cached instance get_text() / GetText() / overridden ToString() directly on this struct
      if (acc.method) {
        try {
          auto res = Ref::Make(Call(acc.method, rawStruct), false);
          if (IsSystemStringObject(res.Get())) {
            auto s = String(res.Get());
            if (!s.empty() &&
                (!acc.methodIsToString ||
                 (s.find("I18nText") == std::string::npos && s.find("Beyond.") == std::string::npos))) {
              return s;
            }
          }
        } catch (...) {}
      }
      // 2. Static I18nUtils.GetText(I18nText) — ONLY when parameter struct class matches structClass!
      if (api.i18nGetTextStruct) {
        static void* s_cachedParamMethod = nullptr;
        static void* s_cachedParamClass = nullptr;
        if (s_cachedParamMethod != api.i18nGetTextStruct) {
          s_cachedParamMethod = api.i18nGetTextStruct;
          auto pt = il2cpp_method_get_param(api.i18nGetTextStruct, 0);
          s_cachedParamClass = pt ? il2cpp_class_from_type(pt) : nullptr;
        }
        if (s_cachedParamClass == structClass) {
          try {
            void* args[] = {rawStruct};
            auto res = Ref::Make(Call(api.i18nGetTextStruct, nullptr, args), false);
            if (IsSystemStringObject(res.Get())) {
              auto s = String(res.Get());
              if (!s.empty()) return s;
            }
          } catch (...) {}
        }
      }
      // 3. Cached inner id/key field -> static I18nUtils.GetText(long/string)
      if (acc.field) {
        if ((acc.fieldType == 0x0a || acc.fieldType == 0x0b) && api.i18nGetTextId &&
            acc.fieldRel + sizeof(int64_t) <= structBytes) {
          int64_t idVal = 0;
          std::memcpy(&idVal, reinterpret_cast<const uint8_t*>(rawStruct) + acc.fieldRel, sizeof(idVal));
          if (idVal != 0) {
            try {
              void* args[] = {&idVal};
              auto res = Ref::Make(Call(api.i18nGetTextId, nullptr, args), false);
              if (IsSystemStringObject(res.Get())) {
                auto s = String(res.Get());
                if (!s.empty()) return s;
              }
            } catch (...) {}
          }
        } else if (acc.fieldType == 0x0e && api.i18nGetTextStr &&
                   acc.fieldRel + sizeof(void*) <= structBytes) {
          void* strPtr = nullptr;
          std::memcpy(&strPtr, reinterpret_cast<const uint8_t*>(rawStruct) + acc.fieldRel, sizeof(strPtr));
          if (IsSystemStringObject(strPtr)) {
            try {
              void* args[] = {strPtr};
              auto res = Ref::Make(Call(api.i18nGetTextStr, nullptr, args), false);
              if (IsSystemStringObject(res.Get())) {
                auto s = String(res.Get());
                if (!s.empty()) return s;
              }
            } catch (...) {}
          }
        }
      }
      return {};
    };
    auto readFromObject = [&](void* obj) -> std::string {
      if (!obj) return {};
      if (IsSystemStringObject(obj)) return String(obj);
      auto k = il2cpp_object_get_class(obj);
      if (!k) return {};
      const bool isVal = FullResourceReload::InheritsClass(k, "System", "ValueType");
      if (isVal) {
        uint32_t align = 0;
        const int32_t sz = il2cpp_class_value_size(k, &align);
        return invokeI18nStruct(il2cpp_object_unbox(obj), sz > 0 ? size_t(sz) : 0, k);
      }
      auto& acc = cachedI18nStructAccessors[k];
      if (!acc.resolved) {
        acc.resolved = true;
        for (const char* mname : {"get_text", "GetText", "get_Text", "ToString"}) {
          if (auto m = FindZeroInstanceMethod(k, mname)) {
            acc.method = m;
            acc.methodIsToString = (std::strcmp(mname, "ToString") == 0);
            break;
          }
        }
      }
      if (acc.method) {
        try {
          auto res = Ref::Make(Call(acc.method, obj), false);
          if (IsSystemStringObject(res.Get())) {
            auto s = String(res.Get());
            if (!s.empty() &&
                (!acc.methodIsToString ||
                 (s.find("I18nText") == std::string::npos && s.find("Beyond.") == std::string::npos))) {
              return s;
            }
          }
        } catch (...) {}
      }
      return {};
    };
    // Fast path: use cached per-class accessor so 200+ characters & 3000+ weapons resolve in O(1).
    auto& acc = cachedNameAccessors[dk];
    if (acc.kind != CachedNameAccessor::Kind::Unresolved) {
      if (acc.kind == CachedNameAccessor::Kind::None) return {};
      if (acc.kind == CachedNameAccessor::Kind::Getter && acc.member) {
        auto res = Ref::Make(Call(acc.member, selfPtr), false);
        return readFromObject(res.Get());
      }
      if (acc.kind == CachedNameAccessor::Kind::StringField && acc.member) {
        void* ptr = readFieldPtrSafe(acc.member, acc.fieldRel);
        return IsSystemStringObject(ptr) ? String(ptr) : std::string{};
      }
      if (acc.kind == CachedNameAccessor::Kind::StructField && acc.member && acc.structClass && acc.structSize > 0 && acc.structSize <= 256) {
        alignas(16) uint8_t buf[256]{};
        if (readFieldStructSafe(acc.member, acc.fieldRel, buf, acc.structSize))
          return invokeI18nStruct(buf, acc.structSize, acc.structClass);
        return {};
      }
      if (acc.kind == CachedNameAccessor::Kind::ObjField && acc.member) {
        return readFromObject(readFieldPtrSafe(acc.member, acc.fieldRel));
      }
      return {};
    }
    for (const char* gn : {"get_name", "get_Name", "get_showName", "get_ShowName", "get__name"}) {
      if (auto gm = FindZeroInstanceMethod(dk, gn, isUnboxedValueType)) {
        try {
          auto res = Ref::Make(Call(gm, selfPtr), false);
          auto txt = readFromObject(res.Get());
          if (!txt.empty()) {
            acc.kind = CachedNameAccessor::Kind::Getter;
            acc.member = gm;
            return txt;
          }
        } catch (...) {}
      }
    }
    std::string fieldList;
    for (void* k = dk; k; k = il2cpp_class_get_parent(k)) {
      const char* kn = il2cpp_class_get_name(k);
      if (kn && (std::strcmp(kn, "Object") == 0 || std::strcmp(kn, "ValueType") == 0)) break;
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(k, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;
        const char* fn = il2cpp_field_get_name(f);
        if (!fn) continue;
        auto ft = il2cpp_field_get_type(f);
        const int fc = ft ? il2cpp_type_get_type(ft) : 0;
        if (diag && diag->empty() && fieldList.size() < 180) {
          if (!fieldList.empty()) fieldList += ",";
          fieldList += fn;
          fieldList += ":";
          fieldList += std::to_string(fc);
        }
        if (std::strcmp(fn, "name") != 0 && std::strcmp(fn, "Name") != 0 &&
            std::strcmp(fn, "_name") != 0 && std::strcmp(fn, "m_name") != 0 &&
            std::strcmp(fn, "showName") != 0 && std::strcmp(fn, "i18nName") != 0 &&
            std::strcmp(fn, "<name>k__BackingField") != 0)
          continue;
        if (!ft) continue;
        const size_t rel = fieldRelOffset(f);
        if (fc == 0x0e) {
          void* ptr = readFieldPtrSafe(f, rel);
          if (IsSystemStringObject(ptr)) {
            auto s = String(ptr);
            if (!s.empty()) {
              acc.kind = CachedNameAccessor::Kind::StringField;
              acc.member = f;
              acc.fieldRel = rel;
              return s;
            }
          }
        } else if (fc == 0x11) {
          auto fk = il2cpp_class_from_type(ft);
          if (!fk) continue;
          uint32_t align = 0;
          const int32_t sz = il2cpp_class_value_size(fk, &align);
          if (sz > 0 && sz <= 256) {
            alignas(16) uint8_t buf[256]{};
            if (readFieldStructSafe(f, rel, buf, size_t(sz))) {
              auto txt = invokeI18nStruct(buf, size_t(sz), fk);
              if (!txt.empty()) {
                acc.kind = CachedNameAccessor::Kind::StructField;
                acc.member = f;
                acc.fieldRel = rel;
                acc.structClass = fk;
                acc.structSize = size_t(sz);
                return txt;
              }
            }
          }
        } else if (fc == 0x12 || fc == 0x15 || fc == 0x1c) {
          void* ptr = readFieldPtrSafe(f, rel);
          auto txt = readFromObject(ptr);
          if (!txt.empty()) {
            acc.kind = CachedNameAccessor::Kind::ObjField;
            acc.member = f;
            acc.fieldRel = rel;
            return txt;
          }
        }
      }
    }
    // Do not permanently poison the cache on a single entry with an empty name (e.g., dummy test item #1);
    // wait until 16 consecutive misses before locking Kind::None.
    if (++acc.missCount >= 16) acc.kind = CachedNameAccessor::Kind::None;
    if (diag && diag->empty()) {
      const char* dkn = il2cpp_class_get_name(dk);
      *diag = std::string(dkn ? dkn : "?") + (isUnboxedValueType ? "[val]" : "") + "{" + fieldList + "}";
    }
  } catch (...) {}
  return {};
}

std::string ExtractTableLocalizedName(void* dataObj, std::string* diag = nullptr) noexcept {
  if (!dataObj) return {};
  try {
    auto dk = il2cpp_object_get_class(dataObj);
    if (!dk) return {};
    if (FullResourceReload::InheritsClass(dk, "System", "ValueType")) {
      uint32_t align = 0;
      const int32_t sz = il2cpp_class_value_size(dk, &align);
      return ExtractTableLocalizedNameFromRaw(il2cpp_object_unbox(dataObj),
                                              sz > 0 ? size_t(sz) : 0, dk, true, diag);
    }
    return ExtractTableLocalizedNameFromRaw(dataObj, 0, dk, false, diag);
  } catch (...) {}
  return {};
}

void CollectTableStringKeys(void* obj, std::set<std::string>& out,
                            std::set<void*>& visited, int depth = 0,
                            std::map<std::string, std::string>* outNames = nullptr,
                            const char* nameKeyPrefix = nullptr,
                            std::string* diagOut = nullptr) noexcept {
  if (!obj || depth > 3 || !visited.insert(obj).second) return;
  try {
    auto klass = il2cpp_object_get_class(obj);
    if (!klass) return;
    const int typeCode = il2cpp_type_get_type(il2cpp_class_get_type(klass));
    if (typeCode == 0x14 || typeCode == 0x1d) {
      auto elem = il2cpp_class_get_element_class(klass);
      const char* en = elem ? il2cpp_class_get_name(elem) : nullptr;
      if (en && std::strcmp(en, "String") == 0) {
        for (auto item : FullResourceReload::ReferenceArray(obj)) {
          if (IsSystemStringObject(item)) {
            auto s = String(item);
            if (!s.empty()) out.insert(std::move(s));
          }
        }
      }
      return;
    }

    auto tryEnumerate = [&](void* collection) -> bool {
      if (!collection) return false;
      auto ck = il2cpp_object_get_class(collection);
      if (!ck) return false;
      auto getEnum = FindZeroInstanceMethod(ck, "GetEnumerator");
      if (!getEnum) return false;
      auto enumerator = Ref::Make(Call(getEnum, collection), false);
      if (!enumerator.Get()) return false;
      auto ek = il2cpp_object_get_class(enumerator.Get());
      if (!ek) return false;
      const bool isVal = FullResourceReload::InheritsClass(ek, "System", "ValueType");
      void* self = isVal ? il2cpp_object_unbox(enumerator.Get()) : enumerator.Get();
      auto moveNext = Exact(ek, "MoveNext", {}, "System.Boolean", false);
      auto getCur = FindZeroInstanceMethod(ek, "get_Current");
      auto dispose = FindZeroInstanceMethod(ek, "Dispose");
      if (!moveNext || !getCur) return false;
      size_t added = 0;
      size_t guard = 0;
      const size_t prefixLen = nameKeyPrefix ? std::strlen(nameKeyPrefix) : 0;
      void* lastCurClass = nullptr;
      void* cachedKeyField = nullptr;
      void* cachedValField = nullptr;
      bool cachedKeyIsRef = false;
      bool cachedValIsRef = false;
      bool cachedValIsVal = false;
      void* cachedValClass = nullptr;
      size_t cachedValSize = 0;
      std::vector<uint8_t> valScratch;
      try {
        while (guard++ < 32768 && Scalar<unsigned char>(moveNext, self)) {
          auto cur = Ref::Make(Call(getCur, self), false);
          if (!cur.Get()) continue;
          if (IsSystemStringObject(cur.Get())) {
            auto s = String(cur.Get());
            if (!s.empty()) {
              out.insert(std::move(s));
              ++added;
            }
          } else {
            // Handle KeyValuePair<string, T> boxed struct enumerators (hoist field lookup out of loop!).
            auto curK = il2cpp_object_get_class(cur.Get());
            if (curK != lastCurClass) {
              lastCurClass = curK;
              cachedKeyField = nullptr;
              cachedValField = nullptr;
              cachedKeyIsRef = false;
              cachedValIsRef = false;
              cachedValIsVal = false;
              cachedValClass = nullptr;
              cachedValSize = 0;
              for (void* k = curK; k && (!cachedKeyField || (outNames && !cachedValField)); k = il2cpp_class_get_parent(k)) {
                void* fit = nullptr;
                while (auto f = il2cpp_class_get_fields(k, &fit)) {
                  const char* fn = il2cpp_field_get_name(f);
                  if (!fn || (il2cpp_field_get_flags(f) & 0x10)) continue;
                  if (!cachedKeyField && (std::strcmp(fn, "key") == 0 || std::strcmp(fn, "Key") == 0))
                    cachedKeyField = f;
                  else if (outNames && !cachedValField && (std::strcmp(fn, "value") == 0 || std::strcmp(fn, "Value") == 0))
                    cachedValField = f;
                }
              }
              if (cachedKeyField) {
                auto kt = il2cpp_field_get_type(cachedKeyField);
                const int kc = kt ? il2cpp_type_get_type(kt) : 0;
                auto kk = kt ? il2cpp_class_from_type(kt) : nullptr;
                const bool kkIsVal = kk && FullResourceReload::InheritsClass(kk, "System", "ValueType");
                cachedKeyIsRef = (kc == 0x0e) || (!kkIsVal && (kc == 0x12 || kc == 0x15 || kc == 0x1c || kc == 0x1e || kc == 0x1f));
              }
              if (cachedValField) {
                auto vt = il2cpp_field_get_type(cachedValField);
                const int vc = vt ? il2cpp_type_get_type(vt) : 0;
                auto vk = vt ? il2cpp_class_from_type(vt) : nullptr;
                const bool vkIsVal = vk && FullResourceReload::InheritsClass(vk, "System", "ValueType");
                if (vc == 0x11 || vkIsVal) {
                  uint32_t align = 0;
                  const int32_t sz = vk ? il2cpp_class_value_size(vk, &align) : 0;
                  if (vk && sz > 0 && sz <= 65536) {
                    cachedValIsVal = true;
                    cachedValClass = vk;
                    cachedValSize = size_t(sz);
                    if (cachedValSize > 512) valScratch.resize(cachedValSize);
                  }
                } else if (vc == 0x12 || vc == 0x15 || vc == 0x1c || vc == 0x1e || vc == 0x1f) {
                  cachedValIsRef = true;
                }
              }
            }
            if (cachedKeyField && cachedKeyIsRef) {
              void* keyObj = ReadFieldPtr(cur.Get(), cachedKeyField);
              if (IsSystemStringObject(keyObj)) {
                auto s = String(keyObj);
                if (!s.empty()) {
                  if (outNames && cachedValField && (cachedValIsRef || cachedValIsVal) &&
                      (prefixLen == 0 || (s.size() >= prefixLen && s.compare(0, prefixLen, nameKeyPrefix) == 0))) {
                    if (cachedValIsRef) {
                      if (void* valObj = ReadFieldPtr(cur.Get(), cachedValField)) {
                        auto localized = ExtractTableLocalizedName(valObj, diagOut);
                        if (!localized.empty()) (*outNames)[EiemRigProfile::NormalizeKey(s)] = std::move(localized);
                      }
                    } else if (cachedValIsVal && cachedValClass && cachedValSize > 0) {
                      alignas(16) uint8_t stackBuf[512];
                      uint8_t* dst = cachedValSize <= sizeof(stackBuf) ? stackBuf : valScratch.data();
                      std::memset(dst, 0, cachedValSize);
                      il2cpp_field_get_value(cur.Get(), cachedValField, dst);
                      auto localized = ExtractTableLocalizedNameFromRaw(dst, cachedValSize, cachedValClass, true, diagOut);
                      if (!localized.empty()) (*outNames)[EiemRigProfile::NormalizeKey(s)] = std::move(localized);
                    }
                  }
                  out.insert(std::move(s));
                  ++added;
                }
              }
            } else if (guard == 1) {
              break;
            }
          }
        }
      } catch (...) {
        if (dispose) try { Call(dispose, self); } catch (...) {}
        return added > 0;
      }
      if (dispose) try { Call(dispose, self); } catch (...) {}
      return added > 0;
    };

    if (outNames && tryEnumerate(obj)) return;
    if (!outNames) {
      for (const char* km : {"get_Keys", "GetKeys"}) {
        if (auto keysMethod = FindZeroInstanceMethod(klass, km)) {
          auto keysObj = Ref::Make(Call(keysMethod, obj), false);
          if (keysObj.Get() && tryEnumerate(keysObj.Get())) return;
        }
      }
      if (tryEnumerate(obj)) return;
    }

    // Wrapper table (e.g. TBTable / ReadOnlyDictionary): recurse into instance reference fields.
    for (void* k = klass; k; k = il2cpp_class_get_parent(k)) {
      const char* kn = il2cpp_class_get_name(k);
      if (kn && std::strcmp(kn, "Object") == 0) break;
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(k, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;  // skip static fields
        auto ft = il2cpp_field_get_type(f);
        if (!ft) continue;
        const int fc = il2cpp_type_get_type(ft);
        if (fc != 0x12 && fc != 0x14 && fc != 0x15 && fc != 0x1c && fc != 0x1d) continue;
        auto fcClass = il2cpp_class_from_type(ft);
        if (!fcClass || FullResourceReload::InheritsClass(fcClass, "System", "ValueType")) continue;
        void* child = ReadFieldPtr(obj, f);
        if (child && !IsSystemStringObject(child)) {
          CollectTableStringKeys(child, out, visited, depth + 1, outNames, nameKeyPrefix, diagOut);
          if (!out.empty()) break;
        }
      }
      if (!out.empty()) break;
    }
    if (out.empty() && outNames) {
      for (const char* km : {"get_Keys", "GetKeys"}) {
        if (auto keysMethod = FindZeroInstanceMethod(klass, km)) {
          auto keysObj = Ref::Make(Call(keysMethod, obj), false);
          if (keysObj.Get() && tryEnumerate(keysObj.Get())) break;
        }
      }
    }
    if (outNames && outNames->empty() && !out.empty()) {
      auto findStringGetter = [](void* c) -> void* {
        for (void* k = c; k; k = il2cpp_class_get_parent(k)) {
          for (const char* mn : {"get_Item", "GetValue", "Get", "GetData", "GetOrDefault"}) {
            void* mit = nullptr;
            while (auto m = il2cpp_class_get_methods(k, &mit)) {
              const char* mname = il2cpp_method_get_name(m);
              uint32_t impl = 0;
              if (!mname || std::strcmp(mname, mn) != 0 ||
                  il2cpp_method_get_param_count(m) != 1 ||
                  (il2cpp_method_get_flags(m, &impl) & 0x10) || !((MInfo*)m)->mp)
                continue;
              auto pt = il2cpp_method_get_param(m, 0);
              auto rt = il2cpp_method_get_return_type(m);
              if (!pt || !rt || il2cpp_type_get_type(pt) != 0x0e) continue;
              const int rc = il2cpp_type_get_type(rt);
              if (rc == 0x01) continue;  // skip void
              return m;
            }
          }
        }
        return nullptr;
      };
      if (auto getter = findStringGetter(klass)) {
        const size_t prefixLen = nameKeyPrefix ? std::strlen(nameKeyPrefix) : 0;
        size_t tried = 0, nullVals = 0, exceptions = 0;
        std::string firstErr;
        for (const auto& rawKey : out) {
          if (prefixLen > 0 && (rawKey.size() < prefixLen || rawKey.compare(0, prefixLen, nameKeyPrefix) != 0))
            continue;
          ++tried;
          try {
            auto ks = Ref::Make(il2cpp_string_new(rawKey.c_str()), false);
            void* args[] = {ks.Get()};
            auto valObj = Ref::Make(Call(getter, obj, args), false);
            if (valObj.Get()) {
              auto localized = ExtractTableLocalizedName(valObj.Get(), diagOut);
              if (!localized.empty()) (*outNames)[EiemRigProfile::NormalizeKey(rawKey)] = std::move(localized);
            } else {
              ++nullVals;
            }
          } catch (const std::exception& ex) {
            ++exceptions;
            if (firstErr.empty()) firstErr = ex.what();
          } catch (...) {
            ++exceptions;
          }
        }
        if (depth == 0 && outNames->empty() && diagOut && diagOut->empty()) {
          const char* kn = il2cpp_class_get_name(klass);
          const char* gm = il2cpp_method_get_name(getter);
          *diagOut = std::string(kn ? kn : "?") + "." + (gm ? gm : "?") +
                     "(tried=" + std::to_string(tried) + ",null=" + std::to_string(nullVals) +
                     ",err=" + std::to_string(exceptions) +
                     (firstErr.empty() ? "" : (":" + firstErr)) + ")";
        }
      } else if (depth == 0 && diagOut && diagOut->empty()) {
        const char* kn = il2cpp_class_get_name(klass);
        std::string mlist;
        void* mit = nullptr;
        while (auto m = il2cpp_class_get_methods(klass, &mit)) {
          const char* mname = il2cpp_method_get_name(m);
          if (!mname || mlist.size() >= 180) continue;
          if (!mlist.empty()) mlist += ",";
          mlist += mname;
          mlist += "/";
          mlist += std::to_string(il2cpp_method_get_param_count(m));
        }
        *diagOut = std::string(kn ? kn : "?") + " methods={" + mlist + "}";
      }
    }
  } catch (...) {}
}

void* ReadStaticTableObject(void* staticField, void* staticGetter) noexcept {
  void* obj = nullptr;
  try {
    if (staticField) il2cpp_field_static_get_value(staticField, &obj);
    if (!obj && staticGetter &&
        (!FullResourceReload::liveParts.empty() || !FullResourceReload::liveUIModels.empty())) {
      obj = Call(staticGetter, nullptr);
    }
  } catch (...) {}
  return obj;
}

std::string InvokeZeroStringMethod(void* selfPtr, void* method) noexcept {
  if (!selfPtr || !method) return {};
  try {
    auto res = Ref::Make(Call(method, selfPtr), false);
    return IsSystemStringObject(res.Get()) ? String(res.Get()) : std::string{};
  } catch (...) {
    return {};
  }
}

template <typename Fn>
void EnumerateTableKeyValues(void* obj, Fn&& onEntry, std::set<void*>& visited, int depth = 0) noexcept {
  if (!obj || depth > 3 || !visited.insert(obj).second) return;
  try {
    auto klass = il2cpp_object_get_class(obj);
    if (!klass) return;
    auto tryEnumerate = [&](void* collection) -> bool {
      if (!collection) return false;
      auto ck = il2cpp_object_get_class(collection);
      if (!ck) return false;
      auto getEnum = FindZeroInstanceMethod(ck, "GetEnumerator");
      if (!getEnum) return false;
      auto enumerator = Ref::Make(Call(getEnum, collection), false);
      if (!enumerator.Get()) return false;
      auto ek = il2cpp_object_get_class(enumerator.Get());
      if (!ek) return false;
      const bool isVal = FullResourceReload::InheritsClass(ek, "System", "ValueType");
      void* self = isVal ? il2cpp_object_unbox(enumerator.Get()) : enumerator.Get();
      auto moveNext = Exact(ek, "MoveNext", {}, "System.Boolean", false);
      auto getCur = FindZeroInstanceMethod(ek, "get_Current");
      auto dispose = FindZeroInstanceMethod(ek, "Dispose");
      if (!moveNext || !getCur) return false;
      size_t count = 0;
      size_t guard = 0;
      void* lastCurClass = nullptr;
      void* cachedKeyField = nullptr;
      void* cachedValField = nullptr;
      bool cachedKeyIsRef = false;
      bool cachedValIsRef = false;
      bool cachedValIsVal = false;
      void* cachedValClass = nullptr;
      size_t cachedValSize = 0;
      std::vector<uint8_t> valScratch;
      try {
        while (guard++ < 65536 && Scalar<unsigned char>(moveNext, self)) {
          auto cur = Ref::Make(Call(getCur, self), false);
          if (!cur.Get() || IsSystemStringObject(cur.Get())) continue;
          auto curK = il2cpp_object_get_class(cur.Get());
          if (curK != lastCurClass) {
            lastCurClass = curK;
            cachedKeyField = nullptr;
            cachedValField = nullptr;
            cachedKeyIsRef = false;
            cachedValIsRef = false;
            cachedValIsVal = false;
            cachedValClass = nullptr;
            cachedValSize = 0;
            for (void* k = curK; k && (!cachedKeyField || !cachedValField); k = il2cpp_class_get_parent(k)) {
              void* fit = nullptr;
              while (auto f = il2cpp_class_get_fields(k, &fit)) {
                const char* fn = il2cpp_field_get_name(f);
                if (!fn || (il2cpp_field_get_flags(f) & 0x10)) continue;
                if (!cachedKeyField && (std::strcmp(fn, "key") == 0 || std::strcmp(fn, "Key") == 0))
                  cachedKeyField = f;
                else if (!cachedValField && (std::strcmp(fn, "value") == 0 || std::strcmp(fn, "Value") == 0))
                  cachedValField = f;
              }
            }
            if (cachedKeyField) {
              auto kt = il2cpp_field_get_type(cachedKeyField);
              const int kc = kt ? il2cpp_type_get_type(kt) : 0;
              auto kk = kt ? il2cpp_class_from_type(kt) : nullptr;
              const bool kkIsVal = kk && FullResourceReload::InheritsClass(kk, "System", "ValueType");
              cachedKeyIsRef = (kc == 0x0e) || (!kkIsVal && (kc == 0x12 || kc == 0x15 || kc == 0x1c || kc == 0x1e || kc == 0x1f));
            }
            if (cachedValField) {
              auto vt = il2cpp_field_get_type(cachedValField);
              const int vc = vt ? il2cpp_type_get_type(vt) : 0;
              auto vk = vt ? il2cpp_class_from_type(vt) : nullptr;
              const bool vkIsVal = vk && FullResourceReload::InheritsClass(vk, "System", "ValueType");
              if (vc == 0x11 || vkIsVal) {
                uint32_t align = 0;
                const int32_t sz = vk ? il2cpp_class_value_size(vk, &align) : 0;
                if (vk && sz > 0 && sz <= 65536) {
                  cachedValIsVal = true;
                  cachedValClass = vk;
                  cachedValSize = size_t(sz);
                  if (cachedValSize > 512) valScratch.resize(cachedValSize);
                }
              } else if (vc == 0x12 || vc == 0x15 || vc == 0x1c || vc == 0x1e || vc == 0x1f) {
                cachedValIsRef = true;
              }
            }
          }
          if (!cachedKeyField || !cachedKeyIsRef || !cachedValField) {
            if (guard == 1) break;
            continue;
          }
          void* keyObj = ReadFieldPtr(cur.Get(), cachedKeyField);
          if (!IsSystemStringObject(keyObj)) continue;
          auto keyStr = String(keyObj);
          if (keyStr.empty()) continue;
          if (cachedValIsRef) {
            if (void* valObj = ReadFieldPtr(cur.Get(), cachedValField)) {
              auto vk = il2cpp_object_get_class(valObj);
              if (vk && FullResourceReload::InheritsClass(vk, "System", "ValueType")) {
                uint32_t align = 0;
                const int32_t sz = il2cpp_class_value_size(vk, &align);
                onEntry(keyStr, il2cpp_object_unbox(valObj), sz > 0 ? size_t(sz) : 0, vk, true);
              } else if (vk) {
                onEntry(keyStr, valObj, 0, vk, false);
              }
              ++count;
            }
          } else if (cachedValIsVal && cachedValClass && cachedValSize > 0) {
            alignas(16) uint8_t stackBuf[512];
            uint8_t* dst = cachedValSize <= sizeof(stackBuf) ? stackBuf : valScratch.data();
            std::memset(dst, 0, cachedValSize);
            il2cpp_field_get_value(cur.Get(), cachedValField, dst);
            onEntry(keyStr, dst, cachedValSize, cachedValClass, true);
            ++count;
          }
        }
      } catch (...) {
        if (dispose) try { Call(dispose, self); } catch (...) {}
        return count > 0;
      }
      if (dispose) try { Call(dispose, self); } catch (...) {}
      return count > 0;
    };

    if (tryEnumerate(obj)) return;
    for (void* k = klass; k; k = il2cpp_class_get_parent(k)) {
      const char* kn = il2cpp_class_get_name(k);
      if (kn && std::strcmp(kn, "Object") == 0) break;
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(k, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;
        auto ft = il2cpp_field_get_type(f);
        if (!ft) continue;
        const int fc = il2cpp_type_get_type(ft);
        if (fc != 0x12 && fc != 0x14 && fc != 0x15 && fc != 0x1c && fc != 0x1d) continue;
        auto fcClass = il2cpp_class_from_type(ft);
        if (!fcClass || FullResourceReload::InheritsClass(fcClass, "System", "ValueType")) continue;
        void* child = ReadFieldPtr(obj, f);
        if (child && !IsSystemStringObject(child)) {
          EnumerateTableKeyValues(child, onEntry, visited, depth + 1);
        }
      }
    }
  } catch (...) {}
}

void CollectModelTableEntries(void* obj, std::vector<std::pair<std::string, std::string>>& out,
                              std::set<void*>& visited, int depth = 0) noexcept {
  if (!obj || depth > 3 || !visited.insert(obj).second) return;
  try {
    auto klass = il2cpp_object_get_class(obj);
    if (!klass) return;
    struct ModelDataAccessor {
      void* klass = nullptr;
      void* modelIdField = nullptr;
      void* pathField = nullptr;
      void* getLoadPath = nullptr;
      bool valid = false;
    };
    ModelDataAccessor acc;
    auto bindModelData = [&](void* mk) {
      if (acc.klass == mk) return;
      acc = ModelDataAccessor{};
      acc.klass = mk;
      if (!mk) return;
      acc.getLoadPath = FindZeroInstanceMethod(mk, "get_loadPath");
      for (void* k = mk; k; k = il2cpp_class_get_parent(k)) {
        const char* kn = il2cpp_class_get_name(k);
        if (kn && std::strcmp(kn, "Object") == 0) break;
        void* fit = nullptr;
        while (auto f = il2cpp_class_get_fields(k, &fit)) {
          if (il2cpp_field_get_flags(f) & 0x10) continue;
          const char* fn = il2cpp_field_get_name(f);
          if (!fn) continue;
          if (!acc.modelIdField && (std::strcmp(fn, "modelId") == 0 || std::strcmp(fn, "id") == 0))
            acc.modelIdField = f;
          else if (!acc.pathField && (std::strcmp(fn, "path") == 0 || std::strcmp(fn, "loadPath") == 0))
            acc.pathField = f;
        }
      }
      acc.valid = (acc.pathField != nullptr || acc.getLoadPath != nullptr);
    };
    auto extractModelData = [&](void* item, const std::string& fallbackKey) -> bool {
      if (!item || IsSystemStringObject(item)) return false;
      auto mk = il2cpp_object_get_class(item);
      bindModelData(mk);
      if (!acc.valid) return false;
      std::string modelId = fallbackKey;
      if (acc.modelIdField) {
        void* idObj = ReadFieldPtr(item, acc.modelIdField);
        if (IsSystemStringObject(idObj)) {
          auto s = String(idObj);
          if (!s.empty()) modelId = std::move(s);
        }
      }
      std::string path;
      if (acc.pathField) {
        void* pObj = ReadFieldPtr(item, acc.pathField);
        if (IsSystemStringObject(pObj)) path = String(pObj);
      }
      if (path.empty() && acc.getLoadPath) path = InvokeZeroStringMethod(item, acc.getLoadPath);
      if (!path.empty()) {
        out.emplace_back(std::move(modelId), std::move(path));
        return true;
      }
      return false;
    };

    const int typeCode = il2cpp_type_get_type(il2cpp_class_get_type(klass));
    if (typeCode == 0x14 || typeCode == 0x1d) {
      for (auto item : FullResourceReload::ReferenceArray(obj)) extractModelData(item, {});
      return;
    }

    auto tryEnumerate = [&](void* collection) -> bool {
      if (!collection) return false;
      auto ck = il2cpp_object_get_class(collection);
      if (!ck) return false;
      auto getEnum = FindZeroInstanceMethod(ck, "GetEnumerator");
      if (!getEnum) return false;
      auto enumerator = Ref::Make(Call(getEnum, collection), false);
      if (!enumerator.Get()) return false;
      auto ek = il2cpp_object_get_class(enumerator.Get());
      if (!ek) return false;
      const bool isVal = FullResourceReload::InheritsClass(ek, "System", "ValueType");
      void* self = isVal ? il2cpp_object_unbox(enumerator.Get()) : enumerator.Get();
      auto moveNext = Exact(ek, "MoveNext", {}, "System.Boolean", false);
      auto getCur = FindZeroInstanceMethod(ek, "get_Current");
      auto dispose = FindZeroInstanceMethod(ek, "Dispose");
      if (!moveNext || !getCur) return false;
      size_t added = 0;
      size_t guard = 0;
      void* lastCurClass = nullptr;
      void* cachedKeyField = nullptr;
      void* cachedValField = nullptr;
      bool cachedKeyIsRef = false;
      bool cachedValIsRef = false;
      try {
        while (guard++ < 65536 && Scalar<unsigned char>(moveNext, self)) {
          auto cur = Ref::Make(Call(getCur, self), false);
          if (!cur.Get() || IsSystemStringObject(cur.Get())) continue;
          if (extractModelData(cur.Get(), {})) {
            ++added;
            continue;
          }
          auto curK = il2cpp_object_get_class(cur.Get());
          if (curK != lastCurClass) {
            lastCurClass = curK;
            cachedKeyField = nullptr;
            cachedValField = nullptr;
            cachedKeyIsRef = false;
            cachedValIsRef = false;
            for (void* k = curK; k && (!cachedKeyField || !cachedValField); k = il2cpp_class_get_parent(k)) {
              void* fit = nullptr;
              while (auto f = il2cpp_class_get_fields(k, &fit)) {
                const char* fn = il2cpp_field_get_name(f);
                if (!fn || (il2cpp_field_get_flags(f) & 0x10)) continue;
                if (!cachedKeyField && (std::strcmp(fn, "key") == 0 || std::strcmp(fn, "Key") == 0))
                  cachedKeyField = f;
                else if (!cachedValField && (std::strcmp(fn, "value") == 0 || std::strcmp(fn, "Value") == 0))
                  cachedValField = f;
              }
            }
            if (cachedKeyField) {
              auto kt = il2cpp_field_get_type(cachedKeyField);
              const int kc = kt ? il2cpp_type_get_type(kt) : 0;
              auto kk = kt ? il2cpp_class_from_type(kt) : nullptr;
              const bool kkIsVal = kk && FullResourceReload::InheritsClass(kk, "System", "ValueType");
              cachedKeyIsRef = (kc == 0x0e) || (!kkIsVal && (kc == 0x12 || kc == 0x15 || kc == 0x1c || kc == 0x1e || kc == 0x1f));
            }
            if (cachedValField) {
              auto vt = il2cpp_field_get_type(cachedValField);
              const int vc = vt ? il2cpp_type_get_type(vt) : 0;
              auto vk = vt ? il2cpp_class_from_type(vt) : nullptr;
              const bool vkIsVal = vk && FullResourceReload::InheritsClass(vk, "System", "ValueType");
              cachedValIsRef = !vkIsVal && (vc == 0x12 || vc == 0x15 || vc == 0x1c || vc == 0x1e || vc == 0x1f);
            }
          }
          if (cachedValField && cachedValIsRef) {
            std::string keyStr;
            if (cachedKeyField && cachedKeyIsRef) {
              void* ko = ReadFieldPtr(cur.Get(), cachedKeyField);
              if (IsSystemStringObject(ko)) keyStr = String(ko);
            }
            if (void* vo = ReadFieldPtr(cur.Get(), cachedValField)) {
              if (extractModelData(vo, keyStr)) ++added;
            }
          } else if (guard == 1) {
            break;
          }
        }
      } catch (...) {
        if (dispose) try { Call(dispose, self); } catch (...) {}
        return added > 0;
      }
      if (dispose) try { Call(dispose, self); } catch (...) {}
      return added > 0;
    };

    if (tryEnumerate(obj)) return;
    for (void* k = klass; k; k = il2cpp_class_get_parent(k)) {
      const char* kn = il2cpp_class_get_name(k);
      if (kn && std::strcmp(kn, "Object") == 0) break;
      void* fit = nullptr;
      while (auto f = il2cpp_class_get_fields(k, &fit)) {
        if (il2cpp_field_get_flags(f) & 0x10) continue;
        auto ft = il2cpp_field_get_type(f);
        if (!ft) continue;
        const int fc = il2cpp_type_get_type(ft);
        if (fc != 0x12 && fc != 0x14 && fc != 0x15 && fc != 0x1c && fc != 0x1d) continue;
        auto fcClass = il2cpp_class_from_type(ft);
        if (!fcClass || FullResourceReload::InheritsClass(fcClass, "System", "ValueType")) continue;
        void* child = ReadFieldPtr(obj, f);
        if (child && !IsSystemStringObject(child)) {
          CollectModelTableEntries(child, out, visited, depth + 1);
          if (!out.empty()) break;
        }
      }
      if (!out.empty()) break;
    }
  } catch (...) {}
}

std::string StripTrailingVariantDigits(const std::string& stem) {
  if (stem.size() > 3 && stem[stem.size() - 3] == '_' &&
      std::isdigit(static_cast<unsigned char>(stem[stem.size() - 2])) &&
      std::isdigit(static_cast<unsigned char>(stem[stem.size() - 1]))) {
    return stem.substr(0, stem.size() - 3);
  }
  return {};
}

bool HasExcludedVariantToken(const std::string& text) noexcept {
  for (const char* bad : {"_ult", "_skill", "_skl", "_vfx", "_fx", "_cutscene", "_story", "_cg",
                          "_dead", "_death", "_broken", "_ghost", "_hologram", "_boss", "_enemy",
                          "_shadow", "_lod", "_dummy", "_test", "_empty", "_weapon", "_prop",
                          "_memoryshell", "_shell", "pedestrain", "pedestrian", "common", "crowd",
                          "citizen", "random", "worker", "guard", "soldier", "animal", "slug",
                          "drone", "robot", "vehicle", "monster", "enemy"}) {
    if (text.find(bad) != std::string::npos) return true;
  }
  return false;
}

// Parse "chr_0037_minghe02" -> base="chr_0037_minghe", variantNum=2; rejects combat/FX sub-variants like "_ult".
bool ParseCanonicalCharacterStem(const std::string& rawStem, std::string& outBase, int& outVariant) {
  const auto stem = EiemRigProfile::NormalizeKey(rawStem);
  if (stem.size() < 7 || stem.compare(0, 4, "chr_") != 0) return false;
  if (HasExcludedVariantToken(stem)) return false;
  const auto sep = stem.find('_', 4);
  if (sep == std::string::npos || sep <= 4 || sep + 1 >= stem.size()) return false;
  for (size_t i = 4; i < sep; ++i) {
    if (!std::isdigit(static_cast<unsigned char>(stem[i]))) return false;
  }
  std::string rest = stem.substr(sep + 1);
  // Reject multi-segment suffixes (e.g. chr_0030_zhuangfy_ult, chr_0005_chen_npc) unless purely numeric (_01/_02).
  if (const auto under = rest.find('_'); under != std::string::npos) {
    const std::string tail = rest.substr(under + 1);
    if (tail.empty() || !std::all_of(tail.begin(), tail.end(), [](unsigned char c) { return std::isdigit(c); }))
      return false;
    outBase = stem.substr(0, sep + 1) + rest.substr(0, under);
    outVariant = std::atoi(tail.c_str());
    return !outBase.empty();
  }
  // Strip trailing digits directly attached to codename (e.g. minghe02 -> minghe, variant=2).
  size_t cut = rest.size();
  while (cut > 0 && std::isdigit(static_cast<unsigned char>(rest[cut - 1]))) --cut;
  if (cut == 0) return false;
  if (cut < rest.size()) {
    outBase = stem.substr(0, sep + 1) + rest.substr(0, cut);
    outVariant = std::atoi(rest.substr(cut).c_str());
  } else {
    outBase = stem;
    outVariant = 0;
  }
  return true;
}

// Parse "npc_major_nefys_02" / "npc_major_nefys01" / "npc_major_nefys_a" -> canonical base + variant order.
bool ParseCanonicalNpcStem(const std::string& rawStem, std::string& outBase, int& outVariant) {
  auto stem = EiemRigProfile::NormalizeKey(rawStem);
  if (stem.size() < 5) return false;
  for (const char* suffix : {"_postmodel", "_uimodel", "_model"}) {
    const size_t slen = std::strlen(suffix);
    if (stem.size() > slen && stem.compare(stem.size() - slen, slen, suffix) == 0) {
      stem.resize(stem.size() - slen);
      break;
    }
  }
  if (HasExcludedVariantToken(stem)) return false;
  // Strip trailing "_01" / "_02" / "_a" / "_b" or directly attached digits (e.g. nefys01 -> nefys).
  outVariant = 0;
  if (const auto under = stem.rfind('_'); under != std::string::npos && under + 1 < stem.size()) {
    const std::string tail = stem.substr(under + 1);
    if (std::all_of(tail.begin(), tail.end(), [](unsigned char c) { return std::isdigit(c); })) {
      outBase = stem.substr(0, under);
      outVariant = std::atoi(tail.c_str());
      return outBase.size() >= 4;
    }
    if (tail.size() == 1 && tail[0] >= 'a' && tail[0] <= 'z') {
      outBase = stem.substr(0, under);
      outVariant = 100 + int(tail[0] - 'a');
      return outBase.size() >= 4;
    }
  }
  size_t cut = stem.size();
  while (cut > 0 && std::isdigit(static_cast<unsigned char>(stem[cut - 1]))) --cut;
  if (cut >= 4 && cut < stem.size()) {
    outBase = stem.substr(0, cut);
    outVariant = std::atoi(stem.substr(cut).c_str());
    return true;
  }
  outBase = stem;
  return true;
}

// Register prefab under canonical base key, keeping ONLY the lowest-numbered variant (e.g. base or 01, never 02/03).
bool RegisterCanonicalPrefab(const std::string& canonicalBase, int variantNum, const std::string& prefabPath) {
  auto it = discoveredBestVariant.find(canonicalBase);
  const bool alreadyHave = discoveredGamePrefabs.count(canonicalBase) != 0;
  if (alreadyHave && it != discoveredBestVariant.end()) {
    if (variantNum > it->second) return false;
    if (variantNum == it->second && IsPreferredPostModelPath(discoveredGamePrefabs[canonicalBase])) return false;
  } else if (alreadyHave && variantNum > 0) {
    // Existing entry came from CharacterTable / Foresight (canonical variant 0); never overwrite with 02/03!
    discoveredBestVariant[canonicalBase] = 0;
    return false;
  }
  const bool wasNew = !alreadyHave;
  discoveredBestVariant[canonicalBase] = variantNum;
  discoveredGamePrefabs[canonicalBase] = FullResourceReload::NormalizeAssetPath(prefabPath);
  const auto shortCode = EiemRigProfile::ShortCharacter(canonicalBase);
  if (!shortCode.empty() && shortCode != canonicalBase) {
    discoveredShortToStem[shortCode] = canonicalBase;
  }
  return wasNew;
}

// Auto-discover ALL playable/preloaded operators, major actor NPCs, and localized names from live game tables:
//   - Beyond.Cfg.Tables: characterTable, foresightCharGrowthTable, gachaCharInfoTable,
//                        npcTable, npcInfoTable, npcPrefabCorrespondingCharTable, itemTable
//   - Beyond.Gameplay.DataManager.modelTable (Beyond.Gameplay.View.ModelTable): character model paths
//   - Beyond.NPC.NPCCrowdGlobalConfig.s_globalConfigAllAvatarParams: in-RAM major actor NPC registry (zero JSON I/O!)
// Time-sliced to execute AT MOST ONE lightweight stage per frame so first Ins panel open never hitches!
void DiscoverTableOperators() noexcept {
  if (RuntimeControls::nativeSceneLoading) return;
  bool namesAdded = false;
  bool catalogAdded = false;
  auto finishStage = [&]() {
    if (namesAdded || catalogAdded) {
      if (namesAdded) RuntimeControls::liveDisplayNamesDirty = true;
      ++choicesRevision;
      RuntimeControls::PublishPanel(false);
    }
  };

  auto recordDisplayName = [&](const std::string& rawKey, const std::string& displayName, bool overwrite) {
    if (rawKey.empty() || displayName.empty()) return;
    const auto key = EiemRigProfile::NormalizeKey(rawKey);
    if (key.empty()) return;
    auto it = RuntimeControls::liveDisplayNames.find(key);
    if (it == RuntimeControls::liveDisplayNames.end() || (overwrite && it->second != displayName)) {
      RuntimeControls::liveDisplayNames[key] = displayName;
      namesAdded = true;
    }
  };

  // 1. Beyond.Cfg.Tables.characterTable (all released operators + official localized names)
  if (!tableOperatorsDiscovered && api.checkExists && (api.characterTableField || api.getCharacterTable)) {
    static int nullTableRetryCount = 0;
    static int nextNullTableRetryFrame = -1;
    static uint64_t nullTableSceneRev = ~uint64_t(0);
    const uint64_t curSceneRev = SceneTransitionRevision();
    if (nullTableSceneRev != curSceneRev) {
      nullTableSceneRev = curSceneRev;
      nullTableRetryCount = 0;
      nextNullTableRetryFrame = -1;
    }
    const int curFrame = RuntimeShapes::lastFrame;
    if (nextNullTableRetryFrame >= 0 && curFrame < nextNullTableRetryFrame) return;
    try {
      if (void* tableObj = ReadStaticTableObject(api.characterTableField, api.getCharacterTable)) {
        std::set<std::string> keys;
        std::map<std::string, std::string> names;
        std::set<void*> visited;
        std::string valDiag;
        CollectTableStringKeys(tableObj, keys, visited, 0, &names, "chr_", &valDiag);
        if (!keys.empty()) {
          nullTableRetryCount = 0;
          nextNullTableRetryFrame = -1;
          const size_t before = discoveredGamePrefabs.size();
          std::string unverified;
          for (const auto& rawKey : keys) {
            const auto low = EiemRigProfile::NormalizeKey(rawKey);
            if (low.rfind("chr_", 0) == 0) {
              ProbeAndRegisterCharacterStem(low);
              if (discoveredGamePrefabs.count(low)) {
                discoveredBestVariant[low] = 0;
              } else if (unverified.size() < 200) {
                if (!unverified.empty()) unverified += ",";
                unverified += low;
              }
            }
          }
          if (discoveredGamePrefabs.size() > before) catalogAdded = true;
          for (const auto& [stem, displayName] : names) {
            recordDisplayName(stem, displayName, true);
            const auto shortCode = EiemRigProfile::ShortCharacter(stem);
            if (!shortCode.empty() && shortCode != stem) recordDisplayName(shortCode, displayName, false);
          }
          static int tableRetryCount = 0;
          if (!discoveredGamePrefabs.empty() || !names.empty() || ++tableRetryCount >= 8) {
            tableOperatorsDiscovered = true;
          }
          const char* tblName = il2cpp_object_get_class(tableObj) ? il2cpp_class_get_name(il2cpp_object_get_class(tableObj)) : "?";
          Log("[STAGE-TABLE-CATALOG] tableClass=%s keys=%zu localizedNames=%zu verifiedPostModels=%zu added=%zu%s%s%s%s",
              tblName ? tblName : "?", keys.size(), names.size(), discoveredGamePrefabs.size(),
              discoveredGamePrefabs.size() - before,
              !unverified.empty() ? " unverified=" : "",
              !unverified.empty() ? unverified.c_str() : "",
              (names.empty() && !valDiag.empty()) ? " valShape=" : "",
              (names.empty() && !valDiag.empty()) ? valDiag.c_str() : "");
          finishStage();
          return;
        }
      }
    } catch (const std::exception& error) {
      if (errorBudget++ < 8) Log("[STAGE-TABLE-CATALOG-GAP] reason=%s", error.what());
    }
    ++nullTableRetryCount;
    if (nullTableRetryCount >= 20) {
      nextNullTableRetryFrame = curFrame + 600;
    } else {
      nextNullTableRetryFrame = curFrame + (nullTableRetryCount < 6 ? 15 : 60);
    }
    return;
  }

  // 2. Beyond.Cfg.Tables.foresightCharGrowthTable & gachaCharInfoTable (upcoming/preview operators + localized names)
  if (tableOperatorsDiscovered && !foresightOperatorsDiscovered && api.checkExists) {
    foresightOperatorsDiscovered = true;
    const size_t beforeForesight = discoveredGamePrefabs.size();
    size_t extraNames = 0;
    auto scanExtraCharTable = [&](void* field, void* getter) {
      if (!field && !getter) return;
      try {
        void* tblObj = ReadStaticTableObject(field, getter);
        if (!tblObj) return;
        std::set<std::string> keys;
        std::map<std::string, std::string> names;
        std::set<void*> visited;
        CollectTableStringKeys(tblObj, keys, visited, 0, &names, "chr_", nullptr);
        for (const auto& rawKey : keys) {
          const auto low = EiemRigProfile::NormalizeKey(rawKey);
          if (low.rfind("chr_", 0) == 0 && !discoveredGamePrefabs.count(low)) {
            ProbeAndRegisterCharacterStem(low);
            if (discoveredGamePrefabs.count(low)) discoveredBestVariant[low] = 0;
          }
        }
        for (const auto& [stem, displayName] : names) {
          if (displayName.empty()) continue;
          ++extraNames;
          recordDisplayName(stem, displayName, false);
          const auto shortCode = EiemRigProfile::ShortCharacter(stem);
          if (!shortCode.empty() && shortCode != stem) recordDisplayName(shortCode, displayName, false);
        }
      } catch (...) {}
    };
    scanExtraCharTable(api.foresightCharTableField, api.getForesightCharTable);
    scanExtraCharTable(api.gachaCharTableField, api.getGachaCharTable);
    if (discoveredGamePrefabs.size() > beforeForesight) catalogAdded = true;
    if (discoveredGamePrefabs.size() > beforeForesight || extraNames > 0) {
      Log("[STAGE-FORESIGHT-CATALOG] added=%zu extraNames=%zu",
          discoveredGamePrefabs.size() - beforeForesight, extraNames);
    }
    finishStage();
    return;
  }

  // 3. Beyond.Cfg.Tables: npcTable + npcInfoTable + npcPrefabCorrespondingCharTable
  //    Extracts official localized names for major NPCs (excluding operator-duplicate npc_chr_*).
  if (tableOperatorsDiscovered && !npcTablesDiscovered) {
    if (!api.npcTableField && !api.getNpcTable && !api.npcInfoTableField && !api.getNpcInfoTable &&
        !api.npcCorrCharTableField && !api.getNpcCorrCharTable) {
      npcTablesDiscovered = true;
    } else {
    try {
      // First collect operator-corresponding NPC template IDs so we NEVER duplicate playable operators as NPCs!
      size_t corrChars = 0;
      if (void* corrObj = ReadStaticTableObject(api.npcCorrCharTableField, api.getNpcCorrCharTable)) {
        std::set<void*> visited;
        void* cachedClass = nullptr;
        void* getTemplateId = nullptr;
        EnumerateTableKeyValues(corrObj, [&](const std::string& key, void* valPtr, size_t /*valSize*/, void* vk, bool isVal) {
          if (vk != cachedClass) {
            cachedClass = vk;
            getTemplateId = FindZeroInstanceMethod(vk, "get_templateId", isVal);
          }
          auto tpl = getTemplateId ? EiemRigProfile::NormalizeKey(InvokeZeroStringMethod(valPtr, getTemplateId))
                                   : EiemRigProfile::NormalizeKey(key);
          if (tpl.empty()) return;
          npcCorrCharTemplates.insert(tpl);
          std::string base; int v = 0;
          if (ParseCanonicalNpcStem(tpl, base, v)) npcCorrCharTemplates.insert(base);
          ++corrChars;
        }, visited);
      }

      struct NpcRow {
        std::string name;
        bool hasHeadIcon = false;
      };
      std::map<std::string, NpcRow> npcById;
      if (void* npcObj = ReadStaticTableObject(api.npcTableField, api.getNpcTable)) {
        std::set<void*> visited;
        void* cachedClass = nullptr;
        void* getHeadIcon = nullptr;
        void* getNpcId = nullptr;
        void* getDataKey = nullptr;
        EnumerateTableKeyValues(npcObj, [&](const std::string& key, void* valPtr, size_t valSize, void* vk, bool isVal) {
          if (vk != cachedClass) {
            cachedClass = vk;
            getHeadIcon = FindZeroInstanceMethod(vk, "get_headIcon", isVal);
            getNpcId = FindZeroInstanceMethod(vk, "get_npcId", isVal);
            getDataKey = FindZeroInstanceMethod(vk, "get_dataKey", isVal);
          }
          auto nm = ExtractTableLocalizedNameFromRaw(valPtr, valSize, vk, isVal);
          auto icon = getHeadIcon ? InvokeZeroStringMethod(valPtr, getHeadIcon) : std::string{};
          if (nm.empty() && icon.empty()) return;
          const auto normKey = EiemRigProfile::NormalizeKey(key);
          auto storeId = [&](const std::string& id) {
            if (id.empty()) return;
            auto& row = npcById[id];
            if (!nm.empty()) row.name = nm;
            if (!icon.empty()) row.hasHeadIcon = true;
          };
          storeId(normKey);
          if (getNpcId) storeId(EiemRigProfile::NormalizeKey(InvokeZeroStringMethod(valPtr, getNpcId)));
          if (getDataKey) storeId(EiemRigProfile::NormalizeKey(InvokeZeroStringMethod(valPtr, getDataKey)));
          if (!nm.empty() && normKey.find("major") != std::string::npos) {
            recordDisplayName(normKey, nm, false);
            std::string base; int v = 0;
            if (ParseCanonicalNpcStem(normKey, base, v)) recordDisplayName(base, nm, false);
          }
        }, visited);
      }

      size_t linkedTemplates = 0;
      std::string sampleMajor;
      if (void* infoObj = ReadStaticTableObject(api.npcInfoTableField, api.getNpcInfoTable)) {
        std::set<void*> visited;
        void* cachedClass = nullptr;
        void* getTemplateId = nullptr;
        void* getNpcId = nullptr;
        EnumerateTableKeyValues(infoObj, [&](const std::string& key, void* valPtr, size_t /*valSize*/, void* vk, bool isVal) {
          if (vk != cachedClass) {
            cachedClass = vk;
            getTemplateId = FindZeroInstanceMethod(vk, "get_templateId", isVal);
            getNpcId = FindZeroInstanceMethod(vk, "get_npcId", isVal);
          }
          auto tpl = getTemplateId ? EiemRigProfile::NormalizeKey(InvokeZeroStringMethod(valPtr, getTemplateId)) : std::string{};
          if (tpl.empty()) return;
          if (tpl.rfind("chr_", 0) == 0 || tpl.rfind("npc_chr_", 0) == 0 || npcCorrCharTemplates.count(tpl)) return;
          auto nid = getNpcId ? EiemRigProfile::NormalizeKey(InvokeZeroStringMethod(valPtr, getNpcId)) : EiemRigProfile::NormalizeKey(key);
          auto it = npcById.find(nid);
          if (it == npcById.end()) it = npcById.find(EiemRigProfile::NormalizeKey(key));
          const bool isMajorTpl = (tpl.find("major") != std::string::npos) ||
                                  (tpl.rfind("npc_spl_", 0) == 0) ||
                                  (it != npcById.end() && it->second.hasHeadIcon && !HasExcludedVariantToken(tpl));
          if (isMajorTpl) {
            if (majorNpcTemplates.insert(tpl).second && sampleMajor.size() < 200) {
              if (!sampleMajor.empty()) sampleMajor += ",";
              sampleMajor += tpl;
            }
          }
          if (it != npcById.end() && !it->second.name.empty()) {
            recordDisplayName(tpl, it->second.name, false);
            std::string base; int v = 0;
            if (ParseCanonicalNpcStem(tpl, base, v)) {
              recordDisplayName(base, it->second.name, false);
              if (base.rfind("npc_spl_", 0) == 0 && base.size() > 8) {
                recordDisplayName("npc_major_" + base.substr(8), it->second.name, false);
              }
            }
            ++linkedTemplates;
          }
        }, visited);
      }
      // Also read Beyond.Cfg.Tables.npcTemplateGroupTable (get_templateId -> get_name) for direct template->Chinese names!
      if (void* tplGrpObj = ReadStaticTableObject(api.npcTemplateGroupTableField, api.getNpcTemplateGroupTable)) {
        std::set<void*> visited;
        void* cachedClass = nullptr;
        void* getTemplateId = nullptr;
        EnumerateTableKeyValues(tplGrpObj, [&](const std::string& key, void* valPtr, size_t valSize, void* vk, bool isVal) {
          if (vk != cachedClass) {
            cachedClass = vk;
            getTemplateId = FindZeroInstanceMethod(vk, "get_templateId", isVal);
          }
          auto tpl = getTemplateId ? EiemRigProfile::NormalizeKey(InvokeZeroStringMethod(valPtr, getTemplateId))
                                   : EiemRigProfile::NormalizeKey(key);
          if (tpl.empty() || tpl.rfind("chr_", 0) == 0 || tpl.rfind("npc_chr_", 0) == 0 || npcCorrCharTemplates.count(tpl))
            return;
          auto nm = ExtractTableLocalizedNameFromRaw(valPtr, valSize, vk, isVal);
          if (nm.empty()) return;
          recordDisplayName(tpl, nm, false);
          std::string base; int v = 0;
          if (ParseCanonicalNpcStem(tpl, base, v)) {
            recordDisplayName(base, nm, false);
            if (base.rfind("npc_spl_", 0) == 0 && base.size() > 8) {
              recordDisplayName("npc_major_" + base.substr(8), nm, false);
            }
          }
          ++linkedTemplates;
        }, visited);
      }
      static int npcRetryCount = 0;
      if (!npcById.empty() || !majorNpcTemplates.empty() || ++npcRetryCount >= 8) {
        npcTablesDiscovered = true;
        Log("[STAGE-NPC-CATALOG] npcRows=%zu linkedTemplates=%zu corrChars=%zu majorTemplates=%zu sampleMajor=(%s)",
            npcById.size(), linkedTemplates, corrChars, majorNpcTemplates.size(),
            sampleMajor.empty() ? "none" : sampleMajor.c_str());
      }
    } catch (const std::exception& error) {
      npcTablesDiscovered = true;
      if (errorBudget++ < 8) Log("[STAGE-NPC-CATALOG-GAP] reason=%s", error.what());
    }
    finishStage();
    return;
    }
  }

  // 4. GameInstance.dataManager.modelTable (Beyond.Gameplay.View.ModelTable):
  //    Master 3D character model registry — discovers any unlisted characters while deduplicating numbered
  //    variants (e.g. keeps chr_0037_minghe only, skipping minghe02/03 and combat variants like zhuangfy_ult).
  if (tableOperatorsDiscovered && !modelTableDiscovered && api.checkExists) {
    if (api.dataManager.field == nullptr || (!api.getModelTable && !api.modelTableField)) {
      modelTableDiscovered = true;
    } else {
    try {
      void* dm = FullResourceReload::ReadManager(api.dataManager);
      void* mtObj = nullptr;
      if (dm) {
        if (api.getModelTable) mtObj = Call(api.getModelTable, dm);
        if (!mtObj && api.modelTableField) mtObj = ReadFieldPtr(dm, api.modelTableField);
      }
      if (mtObj) {
        std::vector<std::pair<std::string, std::string>> entries;
        std::set<void*> visited;
        CollectModelTableEntries(mtObj, entries, visited);
        if (!entries.empty()) {
          modelTableDiscovered = true;
          const size_t beforeModel = discoveredGamePrefabs.size();
          size_t charMatches = 0;
          std::string sampleAddedChars;
          std::string sampleSkippedChars;

          auto extractStemFromPath = [](const std::string& p) -> std::string {
            const auto slash = p.find_last_of('/');
            std::string base = slash == std::string::npos ? p : p.substr(slash + 1);
            if (base.size() > 7 && base.compare(base.size() - 7, 7, ".prefab") == 0) base.resize(base.size() - 7);
            for (const char* suffix : {"_postmodel", "_uimodel", "_model"}) {
              const size_t slen = std::strlen(suffix);
              if (base.size() > slen && base.compare(base.size() - slen, slen, suffix) == 0) {
                base.resize(base.size() - slen);
                break;
              }
            }
            return base;
          };
          auto resolveCharPrefab = [&](const std::string& lowPath, const std::string& lowId) -> std::string {
            auto withPrefab = [](const std::string& s) {
              return (s.size() > 7 && s.compare(s.size() - 7, 7, ".prefab") == 0) ? s : (s + ".prefab");
            };
            std::vector<std::string> cands;
            if (lowPath.rfind("assets/", 0) == 0) {
              cands.push_back(withPrefab(lowPath));
            } else if (lowPath.find('/') != std::string::npos) {
              const auto p = withPrefab(lowPath);
              cands.push_back("assets/beyond/dynamicassets/" + p);
              cands.push_back("assets/beyond/dynamicassets/gameplay/" + p);
            } else if (!lowPath.empty()) {
              cands.push_back("assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + withPrefab(lowPath));
            }
            if (!lowId.empty() && lowId != lowPath) {
              cands.push_back("assets/beyond/dynamicassets/gameplay/actors/postmodels/characters/" + lowId + "_postmodel.prefab");
            }
            for (const auto& c : cands) {
              if (CheckGameResourceExists(c)) return c;
            }
            return {};
          };

          // Collect & group character candidates by canonical base so we ALWAYS pick the lowest variant number.
          struct CharCand { int variant = 0; std::string rawStem, lowPath, lowId; };
          std::map<std::string, std::vector<CharCand>> charGroups;
          for (const auto& [rawId, rawPath] : entries) {
            const auto lowId = EiemRigProfile::NormalizeKey(rawId);
            const auto lowPath = FullResourceReload::NormalizeAssetPath(rawPath);
            if (lowPath.empty()) continue;
            const bool isCharPath =
                lowPath.find("postmodels/characters/") != std::string::npos ||
                lowPath.find("characters/chr_") != std::string::npos;
            if (!isCharPath) continue;
            const std::string fileStem = extractStemFromPath(lowPath);
            const std::string stem = !fileStem.empty() ? fileStem : lowId;
            std::string canonicalBase;
            int variantNum = 0;
            if (!ParseCanonicalCharacterStem(stem, canonicalBase, variantNum)) {
              if (sampleSkippedChars.size() < 160) {
                if (!sampleSkippedChars.empty()) sampleSkippedChars += ",";
                sampleSkippedChars += stem;
              }
              continue;
            }
            charGroups[canonicalBase].push_back({variantNum, stem, lowPath, lowId});
          }

          for (auto& [canonicalBase, list] : charGroups) {
            std::sort(list.begin(), list.end(), [](const CharCand& a, const CharCand& b) {
              return std::tie(a.variant, a.rawStem) < std::tie(b.variant, b.rawStem);
            });
            // Already have canonical variant 0 (or lower)? Skip all higher variants (e.g. minghe02/03)!
            if (discoveredGamePrefabs.count(canonicalBase)) {
              auto vit = discoveredBestVariant.find(canonicalBase);
              const int bestHave = vit != discoveredBestVariant.end() ? vit->second : 0;
              if (list.front().variant >= bestHave && IsPreferredPostModelPath(discoveredGamePrefabs[canonicalBase])) {
                ++charMatches;
                continue;
              }
            }
            for (const auto& cand : list) {
              const auto verified = resolveCharPrefab(cand.lowPath, cand.lowId);
              if (!verified.empty()) {
                const bool wasNew = RegisterCanonicalPrefab(canonicalBase, cand.variant, verified);
                ++charMatches;
                if (wasNew && sampleAddedChars.size() < 200) {
                  if (!sampleAddedChars.empty()) sampleAddedChars += ",";
                  sampleAddedChars += canonicalBase;
                }
                break;  // Keep ONLY the lowest-numbered valid prefab!
              }
            }
          }

          if (discoveredGamePrefabs.size() > beforeModel) catalogAdded = true;
          Log("[STAGE-MODEL-TABLE] entries=%zu chars=%zu added=%zu newChars=(%s) skippedVariants=(%s)",
              entries.size(), charMatches, discoveredGamePrefabs.size() - beforeModel,
              sampleAddedChars.empty() ? "none" : sampleAddedChars.c_str(),
              sampleSkippedChars.empty() ? "none" : sampleSkippedChars.c_str());
          finishStage();
          return;
        }
      }
    } catch (const std::exception& error) {
      modelTableDiscovered = true;
      if (errorBudget++ < 8) Log("[STAGE-MODEL-TABLE-GAP] reason=%s", error.what());
    }
    return;
    }
  }

  // 4b. Beyond.NPC.NPCCrowdGlobalConfig.s_globalConfigAllAvatarParams (in-RAM, zero JSON disk I/O!):
  //     Auto-discovers all major actor NPCs (avatarMeshName containing "AvatarMesh/Actor/", e.g. Nefys, Ruanyi,
  //     Chenpast, Andrew, Qinjc, Mon3ter...), excludes playable operator duplicates, generic pedestrians/objects/
  //     animals/monsters, and keeps ONLY the lowest-numbered template variant per major NPC codename!
  if (tableOperatorsDiscovered && npcTablesDiscovered && modelTableDiscovered && !npcPrefabsDiscovered && api.checkExists) {
    if (!api.npcGlobalAvatarParamsField || !api.npcGetAvatarGenericParams ||
        !api.npcAvatarGenericParamsClass || api.npcAvatarGenericParamsSize == 0 ||
        !api.npcCreateComponent || !il2cpp_value_box) {
      npcPrefabsDiscovered = true;
    } else {
      try {
        void* avatarParamsObj = nullptr;
        il2cpp_field_static_get_value(api.npcGlobalAvatarParamsField, &avatarParamsObj);
        if (!avatarParamsObj) {
          // Game hasn't initialized NPCCrowdGlobalConfig yet (e.g. still on login screen); retry later with zero stall.
          return;
        }
        const auto scanStart = std::chrono::steady_clock::now();
        struct MajorNpcCand {
          int variantRank = 0;
          std::string templateId;
          std::string rawCodename;
          std::string avatarTempletName;
          std::string avatarMeshName;
          std::string cpuAnimName;
          int templateType = 1;
        };
        std::map<std::string, std::vector<MajorNpcCand>> majorGroups;
        size_t totalParams = 0;
        size_t actorEntries = 0;
        std::string diagSample;

        // Bind FNpcAvatarGenericParams fields directly on its exact IL2CPP class and read via a single
        // GC-managed boxed instance populated by NPCCrowdGlobalConfig.GetNPCAvatarGenericParams(key, out params).
        // This completely avoids generic KeyValuePair<string, Struct> IL2CPP_TYPE_VAR layout pitfalls!
        void *idF = nullptr, *corrCharF = nullptr, *tplNameF = nullptr, *meshNameF = nullptr, *cpuAnimF = nullptr, *tplTypeF = nullptr;
        for (void* k = api.npcAvatarGenericParamsClass; k; k = il2cpp_class_get_parent(k)) {
          const char* kn = il2cpp_class_get_name(k);
          if (kn && (std::strcmp(kn, "Object") == 0 || std::strcmp(kn, "ValueType") == 0)) break;
          void* fit = nullptr;
          while (auto f = il2cpp_class_get_fields(k, &fit)) {
            if (il2cpp_field_get_flags(f) & 0x10) continue;
            const char* fn = il2cpp_field_get_name(f);
            if (!fn) continue;
            if (std::strcmp(fn, "id") == 0) idF = f;
            else if (std::strcmp(fn, "correspondingCharId") == 0) corrCharF = f;
            else if (std::strcmp(fn, "avatarTempletName") == 0) tplNameF = f;
            else if (std::strcmp(fn, "avatarMeshName") == 0) meshNameF = f;
            else if (std::strcmp(fn, "cpuAnimationTempletName") == 0) cpuAnimF = f;
            else if (std::strcmp(fn, "templateType") == 0) tplTypeF = f;
          }
        }
        auto readBoxedStr = [&](void* boxedObj, void* f) -> std::string {
          if (!boxedObj || !f) return {};
          void* obj = ReadFieldPtr(boxedObj, f);
          if (!IsSystemStringObject(obj)) return {};
          auto s = String(obj);
          return s == "<unreadable-string>" ? std::string{} : s;
        };
        auto readBoxedInt = [&](void* boxedObj, void* f) -> int32_t {
          if (!boxedObj || !f) return 0;
          int32_t v = 0;
          il2cpp_field_get_value(boxedObj, f, &v);
          return v;
        };

        std::set<std::string> playableShorts;
        for (const auto& [shortKey, stem] : discoveredShortToStem) {
          if (shortKey.size() >= 4 && stem.rfind("chr_", 0) == 0) {
            playableShorts.insert(shortKey);
          }
        }
        auto matchesPlayableOperator = [&](const std::string& codename, const std::string& cpuAnim) -> bool {
          if (discoveredShortToStem.count(codename)) return true;
          for (const auto& opShort : playableShorts) {
            if (codename == opShort || codename.rfind(opShort, 0) == 0) return true;
          }
          if (!cpuAnim.empty()) {
            std::string lowAnim = FullResourceReload::NormalizeAssetPath(cpuAnim);
            std::replace(lowAnim.begin(), lowAnim.end(), '.', '/');
            constexpr const char* kCpuPrefix = "data_npc_cpuanimdata_";
            if (const auto pos = lowAnim.rfind(kCpuPrefix); pos != std::string::npos) {
              std::string animActor = lowAnim.substr(pos + std::strlen(kCpuPrefix));
              if (const auto slash = animActor.find_first_of("/."); slash != std::string::npos)
                animActor.resize(slash);
              if (const auto under = animActor.find('_'); under != std::string::npos)
                animActor.resize(under);
              animActor = EiemRigProfile::NormalizeKey(animActor);
              if (animActor.size() >= 4 && playableShorts.count(animActor)) return true;
            }
          }
          return false;
        };

        std::set<std::string> allParamKeys;
        std::set<void*> visitedKeys;
        CollectTableStringKeys(avatarParamsObj, allParamKeys, visitedKeys);

        Bytes zeroParams(api.npcAvatarGenericParamsSize, 0);
        auto boxedParams = Ref::Make(il2cpp_value_box(api.npcAvatarGenericParamsClass, zeroParams.data()), false);
        void* paramsPtr = boxedParams.Get() ? il2cpp_object_unbox(boxedParams.Get()) : nullptr;

        size_t filteredDupOrInk = 0;
        if (boxedParams.Get() && paramsPtr) {
          for (const auto& key : allParamKeys) {
            ++totalParams;
            const std::string lowKey = EiemRigProfile::NormalizeKey(key);
            if (lowKey.empty() || lowKey.rfind("chr_", 0) == 0 || lowKey.rfind("npc_chr_", 0) == 0 ||
                npcCorrCharTemplates.count(lowKey))
              continue;
            auto ks = Ref::Make(il2cpp_string_new(key.c_str()), false);
            if (!ks.Get()) continue;
            void* gpArgs[] = {ks.Get(), paramsPtr};
            if (!Scalar<unsigned char>(api.npcGetAvatarGenericParams, nullptr, gpArgs)) continue;

            const std::string corrChar = readBoxedStr(boxedParams.Get(), corrCharF);
            const std::string avatarMeshName = readBoxedStr(boxedParams.Get(), meshNameF);
            const std::string avatarTempletName = readBoxedStr(boxedParams.Get(), tplNameF);
            const std::string cpuAnimName = readBoxedStr(boxedParams.Get(), cpuAnimF);
            const int tplType = int(readBoxedInt(boxedParams.Get(), tplTypeF));

            if (diagSample.empty() && lowKey.rfind("npc_spl_", 0) == 0) {
              diagSample = key + "(corr=" + corrChar + " mesh=" + avatarMeshName +
                           " tpl=" + avatarTempletName + " anim=" + cpuAnimName +
                           " type=" + std::to_string(tplType) + ")";
            }
            if (!corrChar.empty()) continue;  // Playable operator duplicate!
            std::string rawId = readBoxedStr(boxedParams.Get(), idF);
            if (rawId.empty()) rawId = key;
            const std::string lowId = EiemRigProfile::NormalizeKey(rawId);
            if (lowId.empty() || lowId.rfind("chr_", 0) == 0 || lowId.rfind("npc_chr_", 0) == 0 ||
                npcCorrCharTemplates.count(lowId))
              continue;

            std::string lowMesh = FullResourceReload::NormalizeAssetPath(avatarMeshName);
            std::string slashMesh = lowMesh;
            std::replace(slashMesh.begin(), slashMesh.end(), '.', '/');
            const auto actorPos = slashMesh.find("avatarmesh/actor/");
            if (actorPos == std::string::npos) continue;  // Exclude pedestrians, objects, animals, monsters!
            ++actorEntries;
            std::string rawCodename = slashMesh.substr(actorPos + 17);
            if (const auto cut = rawCodename.find_first_of("/."); cut != std::string::npos)
              rawCodename.resize(cut);
            rawCodename = EiemRigProfile::NormalizeKey(rawCodename);
            if (rawCodename.empty()) continue;

            // Strip trailing digits on codename (e.g. minghe02 -> minghe) so numbered variants collapse to lowest!
            std::string baseCodename = rawCodename;
            int codeVariant = 0;
            size_t digitCut = baseCodename.size();
            while (digitCut > 0 && std::isdigit(static_cast<unsigned char>(baseCodename[digitCut - 1]))) --digitCut;
            if (digitCut >= 3 && digitCut < baseCodename.size()) {
              codeVariant = std::atoi(baseCodename.substr(digitCut).c_str());
              baseCodename.resize(digitCut);
            }
            // Reject ink-wash cutscene shader variants (e.g. nefysink, ardashirink, endminfink) so normal materials win.
            if (baseCodename.size() >= 6 && baseCodename.compare(baseCodename.size() - 3, 3, "ink") == 0) {
              ++filteredDupOrInk;
              continue;
            }
            // Skip playable operators and their NPC story variants (e.g. chenpast, zhuangfyhenshin, zhuangfyoutine).
            if (matchesPlayableOperator(rawCodename, cpuAnimName) ||
                matchesPlayableOperator(baseCodename, cpuAnimName)) {
              ++filteredDupOrInk;
              continue;
            }
            if (HasExcludedVariantToken(lowId)) continue;

            std::string tplBase;
            int tplVariant = 0;
            ParseCanonicalNpcStem(lowId, tplBase, tplVariant);
            if (npcCorrCharTemplates.count(tplBase)) continue;
            if (avatarTempletName.empty() || avatarMeshName.empty()) continue;

            const std::string canonicalBase = "npc_major_" + baseCodename;
            const int rank = codeVariant * 1000 + tplVariant;
            majorGroups[canonicalBase].push_back({rank, rawId, rawCodename, avatarTempletName, avatarMeshName, cpuAnimName, tplType});
          }
        }

        // Collapse suffix-extended NPC variants (e.g. andreweyehl/andreweyemask/andrewhq -> andrew,
        // nefyspast -> nefys, ruanyihq -> ruanyi) whenever their canonical base model exists!
        if (majorGroups.size() > 1) {
          std::vector<std::string> baseCodes;
          baseCodes.reserve(majorGroups.size());
          for (const auto& [canonicalBase, _] : majorGroups) {
            if (canonicalBase.rfind("npc_major_", 0) == 0 && canonicalBase.size() > 10)
              baseCodes.push_back(canonicalBase.substr(10));
          }
          for (auto it = majorGroups.begin(); it != majorGroups.end();) {
            bool isExtendedVariant = false;
            if (it->first.rfind("npc_major_", 0) == 0 && it->first.size() > 10) {
              const std::string code = it->first.substr(10);
              for (const auto& shorter : baseCodes) {
                if (shorter.size() >= 4 && code.size() > shorter.size() && code.rfind(shorter, 0) == 0) {
                  isExtendedVariant = true;
                  break;
                }
              }
            }
            if (isExtendedVariant) {
              ++filteredDupOrInk;
              it = majorGroups.erase(it);
            } else {
              ++it;
            }
          }
        }

        auto invokePathResolver = [&](void* method, const std::string& argStr, bool hasBoolArg) -> std::string {
          if (!method || argStr.empty()) return {};
          try {
            auto s = Ref::Make(il2cpp_string_new(argStr.c_str()), false);
            if (!s.Get()) return {};
            unsigned char isJson = 0;
            void* args1[] = {s.Get()};
            void* args2[] = {s.Get(), &isJson};
            auto res = Ref::Make(Call(method, nullptr, hasBoolArg ? args2 : args1), false);
            return IsSystemStringObject(res.Get()) ? String(res.Get()) : std::string{};
          } catch (...) {
            return {};
          }
        };
        auto verifyNpcAsset = [&](const std::string& rawResolved, const std::string& fallbackAsset) -> std::string {
          auto tryPath = [&](const std::string& p) -> std::string {
            if (p.empty()) return {};
            const auto norm = FullResourceReload::NormalizeAssetPath(p);
            const auto checkVariant = [&](const std::string& s) -> std::string {
              if (CheckGameResourceExists(s)) return s;
              if (s.rfind("assets/", 0) != 0) {
                const std::string c0 = "assets/" + s;
                if (CheckGameResourceExists(c0)) return c0;
                const std::string c1 = "assets/gameplay/" + s;
                if (CheckGameResourceExists(c1)) return c1;
                const std::string c2 = "assets/beyond/dynamicassets/" + s;
                if (CheckGameResourceExists(c2)) return c2;
                const std::string c3 = "assets/beyond/dynamicassets/gameplay/" + s;
                if (CheckGameResourceExists(c3)) return c3;
              }
              return {};
            };
            if (auto hit = checkVariant(norm); !hit.empty()) return hit;
            if (norm.size() < 6 || norm.compare(norm.size() - 6, 6, ".asset") != 0) {
              if (auto hit = checkVariant(norm + ".asset"); !hit.empty()) return hit;
            }
            return {};
          };
          if (auto hit = tryPath(rawResolved); !hit.empty()) return hit;
          return tryPath(fallbackAsset);
        };

        const size_t beforeNpc = discoveredGamePrefabs.size();
        std::string addedNpcs;
        std::string samplePaths;
        std::string failedSample;
        for (auto& [canonicalBase, list] : majorGroups) {
          std::sort(list.begin(), list.end(), [](const MajorNpcCand& a, const MajorNpcCand& b) {
            const size_t aLen = a.templateId.size();
            const size_t bLen = b.templateId.size();
            return std::tie(a.variantRank, aLen, a.templateId) <
                   std::tie(b.variantRank, bLen, b.templateId);
          });
          for (const auto& cand : list) {
            const std::string rawTplPath = invokePathResolver(api.npcGetTempletPath, cand.avatarTempletName, false);
            const std::string rawMeshPath = invokePathResolver(api.npcGetMeshPath, cand.avatarMeshName, true);
            const std::string rawAnimPath = invokePathResolver(api.npcGetCpuAnimPath, cand.cpuAnimName, false);
            const std::string verifiedTpl = verifyNpcAsset(
                rawTplPath,
                "assets/beyond/dynamicassets/gameplay/npc/avatartemplet/actor/data_npc_avatartemplet_" + cand.rawCodename + ".asset");
            const std::string verifiedMesh = verifyNpcAsset(
                rawMeshPath,
                "assets/beyond/dynamicassets/gameplay/npc/avatarmesh/actor/data_npc_avatarmesh_" + cand.rawCodename + ".asset");
            const std::string verifiedAnim = verifyNpcAsset(rawAnimPath, {});
            if (verifiedTpl.empty() || verifiedMesh.empty() || verifiedAnim.empty()) {
              if (failedSample.empty()) {
                failedSample = cand.templateId + "(tpl=" + rawTplPath + "->ok:" + std::to_string(!verifiedTpl.empty()) +
                               " mesh=" + rawMeshPath + "->ok:" + std::to_string(!verifiedMesh.empty()) +
                               " anim=" + rawAnimPath + "->ok:" + std::to_string(!verifiedAnim.empty()) + ")";
              }
              continue;
            }

            // Link official localized Chinese display name from Stage 3 npcTable/npcInfoTable!
            const std::string lowTplId = EiemRigProfile::NormalizeKey(cand.templateId);
            std::string tplBase;
            int tplVar = 0;
            ParseCanonicalNpcStem(lowTplId, tplBase, tplVar);
            auto copyLocalized = [&](const std::string& srcKey) -> bool {
              if (srcKey.empty()) return false;
              auto it = RuntimeControls::liveDisplayNames.find(srcKey);
              if (it != RuntimeControls::liveDisplayNames.end() && !it->second.empty()) {
                recordDisplayName(canonicalBase, it->second, false);
                return true;
              }
              return false;
            };
            if (!RuntimeControls::liveDisplayNames.count(canonicalBase)) {
              if (!copyLocalized(lowTplId)) {
                if (!copyLocalized(tplBase)) copyLocalized(cand.rawCodename);
              }
            }

            discoveredMajorNpcs[canonicalBase] = {
                cand.templateId, cand.rawCodename, cand.avatarTempletName, cand.avatarMeshName, cand.cpuAnimName,
                verifiedTpl, verifiedMesh, verifiedAnim, cand.templateType};
            if (auto bt = EiemCharacterMods::BodyType(verifiedAnim); !bt.empty()) {
              RuntimeGameBones::RecordBodyType(canonicalBase, bt);
              RuntimeGameBones::RecordBodyType(cand.rawCodename, bt);
            }
            discoveredBestVariant[canonicalBase] = cand.variantRank;
            const bool wasNew = (discoveredGamePrefabs.find(canonicalBase) == discoveredGamePrefabs.end());
            discoveredGamePrefabs[canonicalBase] = "npc-avatar:" + cand.templateId;
            if (!discoveredShortToStem.count(cand.rawCodename))
              discoveredShortToStem[cand.rawCodename] = canonicalBase;
            if (wasNew && addedNpcs.size() < 320) {
              if (!addedNpcs.empty()) addedNpcs += ",";
              addedNpcs += canonicalBase;
            }
            if (samplePaths.empty()) {
              samplePaths = cand.templateId + " -> tpl=" + verifiedTpl + " mesh=" + verifiedMesh + " anim=" + verifiedAnim;
            }
            break;  // Keep ONLY the lowest-numbered valid template per major NPC!
          }
        }
        npcPrefabsDiscovered = true;
        if (discoveredGamePrefabs.size() > beforeNpc) catalogAdded = true;
        const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - scanStart).count();
        Log("[STAGE-MAJOR-NPC-CATALOG] avatarParams=%zu actorEntries=%zu majorGroups=%zu filtered=%zu added=%zu elapsedMs=%.2f addedNpcs=(%s)%s%s%s%s%s%s",
            totalParams, actorEntries, majorGroups.size(), filteredDupOrInk, discoveredGamePrefabs.size() - beforeNpc, ms,
            addedNpcs.empty() ? "none" : addedNpcs.c_str(),
            samplePaths.empty() ? "" : " sample=",
            samplePaths.empty() ? "" : samplePaths.c_str(),
            failedSample.empty() ? "" : " failedSample=",
            failedSample.empty() ? "" : failedSample.c_str(),
            (actorEntries == 0 && !diagSample.empty()) ? " diagSample=" : "",
            (actorEntries == 0 && !diagSample.empty()) ? diagSample.c_str() : "");
      } catch (const std::exception& error) {
        npcPrefabsDiscovered = true;
        if (errorBudget++ < 8) Log("[STAGE-MAJOR-NPC-CATALOG-GAP] reason=%s", error.what());
      }
      finishStage();
      return;
    }
  }

  // 5. Declarative INI [ActorPool*] prefer=game:... VFS verification once VFS is mounted
  if (tableOperatorsDiscovered && !iniPoolProbed && api.checkExists && !discoveredGamePrefabs.empty()) {
    iniPoolProbed = true;
    const size_t beforePool = discoveredGamePrefabs.size();
    if (RuntimeControls::controlGraph) {
      for (const auto& pkg : *RuntimeControls::controlGraph) {
        if (!pkg.program) continue;
        for (const auto& pool : pkg.program->actorPools) {
          for (const auto& src : pool.prefer) {
            if (src.rfind("game:", 0) == 0) {
              const auto stem = EiemRigProfile::NormalizeKey(src.substr(5));
              if (stem.rfind("chr_", 0) == 0 && !discoveredGamePrefabs.count(stem))
                ProbeAndRegisterCharacterStem(stem);
            }
          }
        }
      }
    }
    if (discoveredGamePrefabs.size() > beforePool) catalogAdded = true;
    finishStage();
    return;
  }

  // 6. Beyond.Cfg.Tables.itemTable (localized weapon names)
  if (!tableWeaponsDiscovered && (api.itemTableField || api.getItemTable)) {
    static int itemTableRetryCount = 0;
    try {
      if (void* itemObj = ReadStaticTableObject(api.itemTableField, api.getItemTable)) {
        std::set<std::string> itemKeys;
        std::map<std::string, std::string> wpnNames;
        std::set<void*> visited;
        std::string wpnDiag;
        CollectTableStringKeys(itemObj, itemKeys, visited, 0, &wpnNames, "wpn_", &wpnDiag);
        if (!itemKeys.empty() || ++itemTableRetryCount >= 8) {
          tableWeaponsDiscovered = true;
          for (const auto& [wpnKey, displayName] : wpnNames) recordDisplayName(wpnKey, displayName, true);
          Log("[PANEL-WEAPON-CATALOG] items=%zu localizedWeapons=%zu%s%s", itemKeys.size(), wpnNames.size(),
              (wpnNames.empty() && !wpnDiag.empty()) ? " valShape=" : "",
              (wpnNames.empty() && !wpnDiag.empty()) ? wpnDiag.c_str() : "");
        }
      } else if (++itemTableRetryCount >= 8) {
        tableWeaponsDiscovered = true;
      }
    } catch (const std::exception& error) {
      if (errorBudget++ < 8) Log("[PANEL-WEAPON-CATALOG-GAP] reason=%s", error.what());
      if (++itemTableRetryCount >= 8) tableWeaponsDiscovered = true;
    }
    finishStage();
    return;
  } else if (!tableWeaponsDiscovered && !api.itemTableField && !api.getItemTable) {
    tableWeaponsDiscovered = true;
  }
}

} } // namespace Entry::RuntimeStage
