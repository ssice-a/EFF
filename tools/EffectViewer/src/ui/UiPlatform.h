#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace ev {

struct HiddenCommandResult {
    int exitCode = -1;
    std::string stdoutText;
    std::string stderrText;
    std::string launchError;
};

class UiPlatform {
public:
    static bool pickFolderDialog(const std::string& titleUtf8,
                                 const std::filesystem::path& initialDir,
                                 std::filesystem::path& outPath);

    static bool pickOpenFileDialog(const std::string& titleUtf8,
                                   const char* filterNameUtf8,
                                   const char* filterPatternUtf8,
                                   const std::filesystem::path& initialDir,
                                   std::filesystem::path& outPath);

    static bool pickSaveFileDialog(const std::string& titleUtf8,
                                   const char* filterNameUtf8,
                                   const char* filterPatternUtf8,
                                   const std::filesystem::path& initialPath,
                                   std::filesystem::path& outPath);

    static void openFolderInExplorer(const std::filesystem::path& dir);

    static HiddenCommandResult runHiddenConsoleCommand(const std::filesystem::path& exePath,
                                                       const std::vector<std::string>& args,
                                                       const std::filesystem::path& workingDir = {});
};

} // namespace ev
