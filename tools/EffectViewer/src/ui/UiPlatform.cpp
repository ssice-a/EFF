#include "ui/UiPlatform.h"

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shobjidl.h>
#include <shellapi.h>
#endif

#include <array>
#include <thread>

namespace fs = std::filesystem;

namespace ev {
namespace {

#ifdef _WIN32
std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return {};
    const int needed = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), nullptr, 0);
    if (needed <= 0) return {};
    std::wstring out(static_cast<std::size_t>(needed), L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), static_cast<int>(s.size()), out.data(), needed);
    return out;
}

std::string wideToUtf8(const std::wstring& w) {
    if (w.empty()) return {};
    const int needed = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), nullptr, 0, nullptr, nullptr);
    if (needed <= 0) return {};
    std::string out(static_cast<std::size_t>(needed), '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), static_cast<int>(w.size()), out.data(), needed, nullptr, nullptr);
    return out;
}

struct ComInitGuard {
    bool shouldUninit = false;
    bool ok = false;
    ComInitGuard() {
        const HRESULT hr = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
        if (SUCCEEDED(hr)) {
            shouldUninit = true;
            ok = true;
        } else if (hr == RPC_E_CHANGED_MODE) {
            ok = true;
        }
    }
    ~ComInitGuard() {
        if (shouldUninit) CoUninitialize();
    }
};

void setInitialFolder(IFileDialog* dialog, const fs::path& dir) {
    if (!dialog || dir.empty()) return;
    std::error_code ec;
    fs::path useDir = fs::is_directory(dir, ec) ? dir : dir.parent_path();
    if (useDir.empty() || !fs::exists(useDir, ec)) return;
    IShellItem* folderItem = nullptr;
    if (SUCCEEDED(SHCreateItemFromParsingName(useDir.wstring().c_str(), nullptr, IID_PPV_ARGS(&folderItem))) && folderItem) {
        dialog->SetFolder(folderItem);
        folderItem->Release();
    }
}

std::wstring quoteWindowsArg(const std::wstring& arg) {
    if (arg.empty()) return L"\"\"";
    bool needsQuotes = false;
    for (wchar_t ch : arg) {
        if (ch == L' ' || ch == L'\t' || ch == L'\n' || ch == L'\v' || ch == L'"') {
            needsQuotes = true;
            break;
        }
    }
    if (!needsQuotes) return arg;
    std::wstring out = L"\"";
    for (auto it = arg.begin(); ; ++it) {
        unsigned numBackslashes = 0;
        while (it != arg.end() && *it == L'\\') {
            ++it;
            ++numBackslashes;
        }
        if (it == arg.end()) {
            out.append(numBackslashes * 2, L'\\');
            break;
        } else if (*it == L'"') {
            out.append(numBackslashes * 2 + 1, L'\\');
            out.push_back(L'"');
        } else {
            out.append(numBackslashes, L'\\');
            out.push_back(*it);
        }
    }
    out.push_back(L'"');
    return out;
}

void readPipeFully(HANDLE pipe, std::string& out) {
    out.clear();
    if (!pipe || pipe == INVALID_HANDLE_VALUE) return;
    std::array<char, 4096> buf{};
    DWORD readBytes = 0;
    while (ReadFile(pipe, buf.data(), static_cast<DWORD>(buf.size()), &readBytes, nullptr) && readBytes > 0) {
        out.append(buf.data(), readBytes);
    }
}
#endif

} // namespace

bool UiPlatform::pickFolderDialog(const std::string& titleUtf8,
                                  const fs::path& initialDir,
                                  fs::path& outPath) {
#ifdef _WIN32
    ComInitGuard com;
    if (!com.ok) return false;
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) || !dlg) {
        return false;
    }
    DWORD opts = 0;
    if (SUCCEEDED(dlg->GetOptions(&opts))) {
        dlg->SetOptions(opts | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM | FOS_PATHMUSTEXIST);
    }
    if (!titleUtf8.empty()) {
        dlg->SetTitle(utf8ToWide(titleUtf8).c_str());
    }
    setInitialFolder(dlg, initialDir);

    bool picked = false;
    if (SUCCEEDED(dlg->Show(nullptr))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR raw = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) && raw) {
                outPath = fs::path(raw);
                CoTaskMemFree(raw);
                picked = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return picked;
#else
    (void)titleUtf8; (void)initialDir; (void)outPath;
    return false;
#endif
}

bool UiPlatform::pickOpenFileDialog(const std::string& titleUtf8,
                                    const char* filterNameUtf8,
                                    const char* filterPatternUtf8,
                                    const fs::path& initialDir,
                                    fs::path& outPath) {
#ifdef _WIN32
    ComInitGuard com;
    if (!com.ok) return false;
    IFileOpenDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) || !dlg) {
        return false;
    }
    DWORD opts = 0;
    if (SUCCEEDED(dlg->GetOptions(&opts))) {
        dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_FILEMUSTEXIST);
    }
    if (!titleUtf8.empty()) {
        dlg->SetTitle(utf8ToWide(titleUtf8).c_str());
    }
    const std::wstring fn = utf8ToWide(filterNameUtf8 ? filterNameUtf8 : "All Files");
    const std::wstring fp = utf8ToWide(filterPatternUtf8 ? filterPatternUtf8 : "*.*");
    const COMDLG_FILTERSPEC spec[2] = {
        {fn.c_str(), fp.c_str()},
        {L"所有文件 (*.*)", L"*.*"}
    };
    dlg->SetFileTypes(2, spec);
    setInitialFolder(dlg, initialDir);

    bool picked = false;
    if (SUCCEEDED(dlg->Show(nullptr))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR raw = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) && raw) {
                outPath = fs::path(raw);
                CoTaskMemFree(raw);
                picked = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return picked;
#else
    (void)titleUtf8; (void)filterNameUtf8; (void)filterPatternUtf8; (void)initialDir; (void)outPath;
    return false;
#endif
}

bool UiPlatform::pickSaveFileDialog(const std::string& titleUtf8,
                                    const char* filterNameUtf8,
                                    const char* filterPatternUtf8,
                                    const fs::path& initialPath,
                                    fs::path& outPath) {
#ifdef _WIN32
    ComInitGuard com;
    if (!com.ok) return false;
    IFileSaveDialog* dlg = nullptr;
    if (FAILED(CoCreateInstance(CLSID_FileSaveDialog, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&dlg))) || !dlg) {
        return false;
    }
    DWORD opts = 0;
    if (SUCCEEDED(dlg->GetOptions(&opts))) {
        dlg->SetOptions(opts | FOS_FORCEFILESYSTEM | FOS_OVERWRITEPROMPT);
    }
    if (!titleUtf8.empty()) {
        dlg->SetTitle(utf8ToWide(titleUtf8).c_str());
    }
    const std::wstring fn = utf8ToWide(filterNameUtf8 ? filterNameUtf8 : "JSON");
    const std::wstring fp = utf8ToWide(filterPatternUtf8 ? filterPatternUtf8 : "*.json");
    const COMDLG_FILTERSPEC spec[1] = {{fn.c_str(), fp.c_str()}};
    dlg->SetFileTypes(1, spec);
    if (!initialPath.empty()) {
        setInitialFolder(dlg, initialPath.parent_path());
        if (initialPath.has_filename()) {
            dlg->SetFileName(initialPath.filename().wstring().c_str());
        }
    }

    bool picked = false;
    if (SUCCEEDED(dlg->Show(nullptr))) {
        IShellItem* item = nullptr;
        if (SUCCEEDED(dlg->GetResult(&item)) && item) {
            PWSTR raw = nullptr;
            if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &raw)) && raw) {
                outPath = fs::path(raw);
                CoTaskMemFree(raw);
                picked = true;
            }
            item->Release();
        }
    }
    dlg->Release();
    return picked;
#else
    (void)titleUtf8; (void)filterNameUtf8; (void)filterPatternUtf8; (void)initialPath; (void)outPath;
    return false;
#endif
}

void UiPlatform::openFolderInExplorer(const fs::path& dir) {
#ifdef _WIN32
    if (dir.empty()) return;
    ShellExecuteW(nullptr, L"open", dir.wstring().c_str(), nullptr, nullptr, SW_SHOWNORMAL);
#else
    (void)dir;
#endif
}

HiddenCommandResult UiPlatform::runHiddenConsoleCommand(const fs::path& exePath,
                                                        const std::vector<std::string>& args,
                                                        const fs::path& workingDir) {
    HiddenCommandResult res;
#ifdef _WIN32
    std::error_code ec;
    if (exePath.empty() || !fs::exists(exePath, ec)) {
        res.launchError = "可执行文件不存在：" + exePath.string();
        return res;
    }

    std::wstring cmdLine = quoteWindowsArg(exePath.wstring());
    for (const auto& a : args) {
        cmdLine.push_back(L' ');
        cmdLine += quoteWindowsArg(utf8ToWide(a));
    }

    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    sa.lpSecurityDescriptor = nullptr;

    HANDLE outRead = nullptr, outWrite = nullptr;
    HANDLE errRead = nullptr, errWrite = nullptr;
    if (!CreatePipe(&outRead, &outWrite, &sa, 0) || !CreatePipe(&errRead, &errWrite, &sa, 0)) {
        if (outRead) CloseHandle(outRead);
        if (outWrite) CloseHandle(outWrite);
        if (errRead) CloseHandle(errRead);
        if (errWrite) CloseHandle(errWrite);
        res.launchError = "创建管道失败";
        return res;
    }
    SetHandleInformation(outRead, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(errRead, HANDLE_FLAG_INHERIT, 0);

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES | STARTF_USESHOWWINDOW;
    si.wShowWindow = SW_HIDE;
    si.hStdOutput = outWrite;
    si.hStdError = errWrite;
    si.hStdInput = GetStdHandle(STD_INPUT_HANDLE);

    PROCESS_INFORMATION pi{};
    const std::wstring wdWide = workingDir.empty() ? exePath.parent_path().wstring() : workingDir.wstring();
    const BOOL ok = CreateProcessW(
        nullptr,
        cmdLine.data(),
        nullptr,
        nullptr,
        TRUE,
        CREATE_NO_WINDOW,
        nullptr,
        wdWide.empty() ? nullptr : wdWide.c_str(),
        &si,
        &pi
    );

    CloseHandle(outWrite);
    CloseHandle(errWrite);

    if (!ok) {
        const DWORD errCode = GetLastError();
        CloseHandle(outRead);
        CloseHandle(errRead);
        res.launchError = "CreateProcessW 启动失败，错误码=" + std::to_string(errCode);
        return res;
    }

    std::thread outThread([&]() { readPipeFully(outRead, res.stdoutText); });
    std::thread errThread([&]() { readPipeFully(errRead, res.stderrText); });
    WaitForSingleObject(pi.hProcess, INFINITE);
    outThread.join();
    errThread.join();

    DWORD exitCode = 1;
    GetExitCodeProcess(pi.hProcess, &exitCode);
    res.exitCode = static_cast<int>(exitCode);

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(outRead);
    CloseHandle(errRead);
    return res;
#else
    (void)exePath; (void)args; (void)workingDir;
    res.launchError = "当前平台不支持";
    return res;
#endif
}

} // namespace ev
