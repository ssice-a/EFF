#define _CRT_SECURE_NO_WARNINGS
#include <string>
#include <windows.h>

#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCompile=C:\\Windows\\System32\\d3dcompiler_47.D3DCompile")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCompile2=C:\\Windows\\System32\\d3dcompiler_47.D3DCompile2")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCompileFromFile=C:\\Windows\\System32\\d3dcompiler_47.D3DCompileFromFile")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCompressShaders=C:\\Windows\\System32\\d3dcompiler_47.D3DCompressShaders")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCreateBlob=C:\\Windows\\System32\\d3dcompiler_47.D3DCreateBlob")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCreateFunctionLinkingGraph=C:\\Windows\\System32\\d3dcompiler_47.D3DCreateFunctionLinkingGraph")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DCreateLinker=C:\\Windows\\System32\\d3dcompiler_47.D3DCreateLinker")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DDecompressShaders=C:\\Windows\\System32\\d3dcompiler_47.D3DDecompressShaders")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DDisassemble=C:\\Windows\\System32\\d3dcompiler_47.D3DDisassemble")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DDisassemble10Effect=C:\\Windows\\System32\\d3dcompiler_47.D3DDisassemble10Effect")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DDisassemble11Trace=C:\\Windows\\System32\\d3dcompiler_47.D3DDisassemble11Trace")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DDisassembleRegion=C:\\Windows\\System32\\d3dcompiler_47.D3DDisassembleRegion")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DGetBlobPart=C:\\Windows\\System32\\d3dcompiler_47.D3DGetBlobPart")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DGetDebugInfo=C:\\Windows\\System32\\d3dcompiler_47.D3DGetDebugInfo")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DGetInputAndOutputSignatureBlob=C:\\Windows\\System32\\d3dcompiler_47.D3DGetInputAndOutputSignatureBlob")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DGetInputSignatureBlob=C:\\Windows\\System32\\d3dcompiler_47.D3DGetInputSignatureBlob")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DGetOutputSignatureBlob=C:\\Windows\\System32\\d3dcompiler_47.D3DGetOutputSignatureBlob")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DGetTraceInstructionOffsets=C:\\Windows\\System32\\d3dcompiler_47.D3DGetTraceInstructionOffsets")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DLoadModule=C:\\Windows\\System32\\d3dcompiler_47.D3DLoadModule")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DPreprocess=C:\\Windows\\System32\\d3dcompiler_47.D3DPreprocess")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DReadFileToBlob=C:\\Windows\\System32\\d3dcompiler_47.D3DReadFileToBlob")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DReflect=C:\\Windows\\System32\\d3dcompiler_47.D3DReflect")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DReflectLibrary=C:\\Windows\\System32\\d3dcompiler_47.D3DReflectLibrary")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DSetBlobPart=C:\\Windows\\System32\\d3dcompiler_47.D3DSetBlobPart")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DStripShader=C:\\Windows\\System32\\d3dcompiler_47.D3DStripShader")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:D3DWriteBlobToFile=C:\\Windows\\System32\\d3dcompiler_47.D3DWriteBlobToFile")
#pragma comment(                                                               \
    linker,                                                                    \
    "/export:DebugSetMute=C:\\Windows\\System32\\d3dcompiler_47.DebugSetMute")

static bool IsPluginDisabled(const char* dllName) {
  FILE* f = fopen("plugin\\applepie_manager_config.txt", "r");
  if (!f) return false;  

  bool inPluginsSection = false;
  char line[512];
  while (fgets(line, sizeof(line), f)) {
    char* end = line + strlen(line) - 1;
    while (end > line && (*end == '\n' || *end == '\r' || *end == ' ')) *end-- = 0;

    if (line[0] == '[') {
      inPluginsSection = (_stricmp(line, "[plugins]") == 0);
      continue;
    }
    if (!inPluginsSection) continue;

    char* eq = strchr(line, '=');
    if (!eq) continue;
    *eq = 0;
    const char* key = line;
    const char* val = eq + 1;

    char* kend = eq - 1;
    while (kend > key && *kend == ' ') *kend-- = 0;

    while (*val == ' ') val++;

    if (_stricmp(key, dllName) == 0 && strcmp(val, "0") == 0) {
      fclose(f);
      return true;
    }
  }
  fclose(f);
  return false;
}

void LoadPlugin() {
  WIN32_FIND_DATAA fd;
  HANDLE hFind = FindFirstFileA("plugin\\*.dll", &fd);
  if (hFind != INVALID_HANDLE_VALUE) {
    do {
      if (_stricmp(fd.cFileName, "applepie_manager.dll") == 0) continue;
      if (IsPluginDisabled(fd.cFileName)) continue;

      char path[MAX_PATH];
      snprintf(path, MAX_PATH, "plugin\\%s", fd.cFileName);
      LoadLibraryA(path);
    } while (FindNextFileA(hFind, &fd));
    FindClose(hFind);
  }

  LoadLibraryA("plugin\\applepie_manager.dll");
}

static bool IsIgnoredHostProcess() {
  wchar_t exePath[1024] = {};
  DWORD len = GetModuleFileNameW(nullptr, exePath, _countof(exePath));
  if (len == 0 || len >= _countof(exePath)) return false;
  const wchar_t* name = exePath;
  for (const wchar_t* p = exePath; *p; ++p) {
    if (*p == L'\\' || *p == L'/') name = p + 1;
  }
  auto containsCI = [](const wchar_t* hay, const wchar_t* needle) -> bool {
    for (const wchar_t* h = hay; *h; ++h) {
      const wchar_t* a = h;
      const wchar_t* b = needle;
      while (*a && *b) {
        wchar_t ca = (*a >= L'A' && *a <= L'Z') ? wchar_t(*a - L'A' + L'a') : *a;
        wchar_t cb = (*b >= L'A' && *b <= L'Z') ? wchar_t(*b - L'A' + L'a') : *b;
        if (ca != cb) break;
        ++a; ++b;
      }
      if (!*b) return true;
    }
    return false;
  };
  return containsCI(name, L"platformprocess") ||
         containsCI(name, L"qtwebengine") ||
         containsCI(name, L"crashhandler") ||
         containsCI(name, L"crashreport") ||
         containsCI(name, L"zfgamebrowser") ||
         containsCI(name, L"hgwebview");
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID reserved) {
  if (reason == DLL_PROCESS_ATTACH) {
#if defined(_DLL)
    DisableThreadLibraryCalls(hModule);
#endif
    if (!IsIgnoredHostProcess()) {
      CreateThread(NULL, 0, (LPTHREAD_START_ROUTINE)LoadPlugin, NULL, 0, NULL);
    }
  }
  return TRUE;
}
