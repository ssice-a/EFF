#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <windows.h>
#include "MinHook.h"

void Log(const char *fmt, ...);

#define D(ret, name, ...)                                                      \
  typedef ret (*t_##name)(__VA_ARGS__);                                        \
  inline t_##name name = nullptr
D(void *, il2cpp_domain_get);
D(void *, il2cpp_thread_attach, void *);
D(void, il2cpp_thread_detach, void *);
D(void **, il2cpp_domain_get_assemblies, void *, size_t *);
D(void *, il2cpp_assembly_get_image, void *);
D(const char *, il2cpp_image_get_name, void *);
D(size_t, il2cpp_image_get_class_count, void *);
D(void *, il2cpp_image_get_class, void *, size_t);
D(void *, il2cpp_class_get_methods, void *, void **);
D(const char *, il2cpp_method_get_name, void *);
D(uint32_t, il2cpp_method_get_param_count, void *);
D(const char *, il2cpp_class_get_name, void *);
D(const char *, il2cpp_class_get_namespace, void *);
D(void *, il2cpp_object_get_class, void *);
D(void *, il2cpp_object_get_virtual_method, void *, void *);
D(void *, il2cpp_object_unbox, void *);
D(void *, il2cpp_class_from_name, void *, const char *, const char *);
D(void *, il2cpp_method_get_param, void *, uint32_t);
D(const char *, il2cpp_type_get_name, void *);
D(bool, il2cpp_type_is_byref, void *);
D(void *, il2cpp_class_get_fields, void *, void **);
D(const char *, il2cpp_field_get_name, void *);
D(size_t, il2cpp_field_get_offset, void *);
D(int, il2cpp_field_get_flags, void *);
D(void, il2cpp_field_get_value, void *, void *, void *);
D(void, il2cpp_field_set_value, void *, void *, void *);
D(void, il2cpp_field_set_value_object, void *, void *, void *);
D(uint32_t, il2cpp_method_get_flags, void *, uint32_t *);
D(void, il2cpp_free, void *);
D(uintptr_t, il2cpp_array_length, void *);
D(void *, il2cpp_runtime_invoke, void *, void *, void **, void **);
D(void *, il2cpp_class_get_parent, void *);
D(void *, il2cpp_class_get_nested_types, void *, void **);
D(void *, il2cpp_class_get_element_class, void *);
D(void, il2cpp_field_static_get_value, void *, void *);
D(void *, il2cpp_field_get_type, void *);
D(int, il2cpp_type_get_type, void *);
D(void *, il2cpp_method_get_return_type, void *);
D(void *, il2cpp_class_from_type, void *);
D(void *, il2cpp_class_from_system_type, void *);
D(void *, il2cpp_resolve_icall, const char *);
D(void *, il2cpp_string_new, const char *);
D(void *, il2cpp_class_get_type, void *);
D(int32_t, il2cpp_class_value_size, void *, uint32_t *);
D(void *, il2cpp_type_get_object, void *);
D(void *, il2cpp_value_box, void *, void *);
D(void *, il2cpp_object_new, void *);
D(void *, il2cpp_array_new, void *, size_t);
D(uint32_t, il2cpp_gchandle_new, void *, bool);
D(void *, il2cpp_gchandle_get_target, uint32_t);
D(void, il2cpp_gchandle_free, uint32_t);
#undef D

inline HMODULE hGA = nullptr;
struct MInfo {
  void *mp;
};

struct Vector3 { float x, y, z; };
struct Vector2 { float x, y; };
struct Vector4 { float x, y, z, w; };
struct Color { float r, g, b, a; };
struct BoneWeight {
  float weight0, weight1, weight2, weight3;
  int boneIndex0, boneIndex1, boneIndex2, boneIndex3;
};
struct Matrix4x4 { float m[16]; };
struct Quaternion { float x, y, z, w; };

inline int ReadStrUtf8(void *s, char *b, int sz) {
  __try {
    if (!s) { b[0] = 0; return -1; }
    int32_t l = *(int32_t *)((char *)s + 16);
    if (l == 0) { b[0] = 0; return 0; }
    if (l < 0 || l > 2048) { b[0] = 0; return -1; }
    wchar_t *c = (wchar_t *)((char *)s + 20);
    int written = WideCharToMultiByte(CP_UTF8, 0, c, l, b, sz - 1, NULL, NULL);
    b[written] = 0;
    return written;
  } __except (1) {
    b[0] = 0;
    return -2;
  }
}

inline bool Resolve() {
  hGA = GetModuleHandleW(L"GameAssembly.dll");
  if (!hGA)
    return false;
#define R(n) n = (t_##n)GetProcAddress(hGA, #n)
  R(il2cpp_domain_get);
  R(il2cpp_thread_attach);
  R(il2cpp_thread_detach);
  R(il2cpp_domain_get_assemblies);
  R(il2cpp_assembly_get_image);
  R(il2cpp_image_get_name);
  R(il2cpp_image_get_class_count);
  R(il2cpp_image_get_class);
  R(il2cpp_class_get_methods);
  R(il2cpp_method_get_name);
  R(il2cpp_method_get_param_count);
  R(il2cpp_class_get_name);
  R(il2cpp_class_get_namespace);
  R(il2cpp_object_get_class);
  R(il2cpp_object_get_virtual_method);
  R(il2cpp_object_unbox);
  R(il2cpp_class_from_name);
  R(il2cpp_method_get_param);
  R(il2cpp_type_get_name);
  R(il2cpp_type_is_byref);
  R(il2cpp_class_get_fields);
  R(il2cpp_field_get_name);
  R(il2cpp_field_get_offset);
  R(il2cpp_field_get_flags);
  R(il2cpp_field_get_value);
  R(il2cpp_field_set_value);
  R(il2cpp_field_set_value_object);
  R(il2cpp_method_get_flags);
  R(il2cpp_free);
  R(il2cpp_array_length);
  R(il2cpp_runtime_invoke);
  R(il2cpp_class_get_parent);
  R(il2cpp_class_get_nested_types);
  R(il2cpp_class_get_element_class);
  R(il2cpp_field_static_get_value);
  R(il2cpp_field_get_type);
  R(il2cpp_type_get_type);
  R(il2cpp_method_get_return_type);
  R(il2cpp_class_from_type);
  R(il2cpp_class_from_system_type);
  R(il2cpp_resolve_icall);
  R(il2cpp_string_new);
  R(il2cpp_class_get_type);
  R(il2cpp_class_value_size);
  R(il2cpp_type_get_object);
  R(il2cpp_value_box);
  R(il2cpp_object_new);
  R(il2cpp_array_new);
  R(il2cpp_gchandle_new);
  R(il2cpp_gchandle_get_target);
  R(il2cpp_gchandle_free);
#undef R
  return il2cpp_domain_get && il2cpp_class_get_methods &&
         il2cpp_method_get_name;
}

inline void *FindClass(const char *ns, const char *n, void **a, size_t c) {
  for (size_t i = 0; i < c; i++) {
    void *img = il2cpp_assembly_get_image(a[i]);
    if (!img)
      continue;
    size_t cc = il2cpp_image_get_class_count(img);
    for (size_t j = 0; j < cc; j++) {
      void *k = il2cpp_image_get_class(img, j);
      if (!k)
        continue;
      const char *cn = il2cpp_class_get_name(k);
      if (!cn || strcmp(cn, n) != 0)
        continue;
      const char *kns =
          il2cpp_class_get_namespace ? il2cpp_class_get_namespace(k) : "";
      if (strcmp(kns ? kns : "", ns) == 0)
        return k;
    }
  }
  return nullptr;
}
