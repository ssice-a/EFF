#pragma once

#include <array>
#include <cstdint>
#include <filesystem>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include <SDL3/SDL.h>
#include <vulkan/vulkan.h>

#include "core/AssetTypes.h"
#include "core/CharacterTypes.h"
#include "core/EditHistory.h"
#include "core/SkillTimeline.h"
#include "render/Camera.h"
#include "render/EffectRenderer.h"
#include "render/ViewportTarget.h"
#include "rhi/VulkanDevice.h"

namespace ev {

enum class EditorType : int {
    Viewport3D = 0,
    Outliner,
    Inspector,
    Timeline,
    GraphEditor,
    CharacterAction,
    AssetImporterBuild
};

enum class WorkspaceLayoutPreset : int {
    Standard = 0,
    ActionSync,
    CurveFocus,
    CompareSplit
};

struct WorkspaceArea {
    int id = 0;
    EditorType type = EditorType::Viewport3D;
    bool open = true;
    int curveTarget = 0;
    int importerTab = 0;
    std::uint32_t dockId = 0;
};

struct PendingAreaSplit {
    bool pending = false;
    int sourceAreaId = -1;
    std::uint32_t sourceDockId = 0;
    int direction = 0; // 0 = Right, 1 = Down
    EditorType newType = EditorType::Inspector;
};

struct GamePrefabEntry {
    std::string containerPath;
    std::string displayName;
    bool selected = false;
    bool alreadyExported = false;
    std::filesystem::path exportedDir;
};

struct EffectLayerSlot {
    std::string label;
    std::string category; // "skill" | "idle_buff" | "summon" | "manual"
    std::filesystem::path rootDir;
    std::shared_ptr<EffectPackage> pkg;
    bool enabled = true;
    float triggerOffsetSec = 0.0f;
    float triggerEndSec = -1.0f;
    std::int32_t mountBoneIndex = -1;
    bool mountFollowRotation = true;
    glm::vec3 mountLocalOffset{0.0f};
    glm::quat mountLocalRotation{1.0f, 0.0f, 0.0f, 0.0f};
};

class WorkbenchApp {
public:
    WorkbenchApp();
    ~WorkbenchApp();

    WorkbenchApp(const WorkbenchApp&) = delete;
    WorkbenchApp& operator=(const WorkbenchApp&) = delete;

    bool initialize(const std::filesystem::path& initialPackage,
                    bool enableValidation = false,
                    const std::filesystem::path& initialCharacter = {},
                    const std::filesystem::path& initialCharAnim = {},
                    const std::string& mountBoneSubstr = {},
                    float triggerOffsetSec = 0.0f,
                    const std::filesystem::path& initialSkillTimeline = {},
                    int initialSkillEntry = 0,
                    int initialSkillEvent = 0);
    bool openPackage(const std::filesystem::path& efffxDir, bool preserveCamera = false);
    bool reloadCurrentPackage();
    bool openCharacterPackage(const std::filesystem::path& effDir);
    bool openWeaponPackage(const std::filesystem::path& effDir);
    void clearWeaponPackage();
    bool openCharacterAnimation(const std::filesystem::path& animPath);
    bool openSkillTimeline(const std::filesystem::path& jsonPath, int entryIdx = 0, int eventIdx = 0);
    void applyActiveSkillEvent();
    void applyBuffPreset(int presetKind);
    bool saveCurrentPackage();
    bool buildEffBundle();
    bool undoEdit();
    bool redoEdit();
    int run(int captureFrame = -1, int exitAfterFrames = -1);
    void shutdown();

private:
    static constexpr std::uint32_t kMaxFramesInFlight = 2;

    struct FrameSync {
        VkCommandPool cmdPool = VK_NULL_HANDLE;
        VkCommandBuffer cmdBuffer = VK_NULL_HANDLE;
        VkSemaphore imageAvailable = VK_NULL_HANDLE;
        VkSemaphore renderFinished = VK_NULL_HANDLE;
        VkFence inFlight = VK_NULL_HANDLE;
    };

    bool createSwapchain();
    void destroySwapchain();
    bool recreateSwapchain();
    bool initImGui();
    void shutdownImGui();

    void renderFrame(float deltaSeconds);
    void buildDockspaceAndPanels();
    void applyWorkspacePreset(WorkspaceLayoutPreset preset);
    void processPendingSplit(std::uint32_t dockspaceId);
    void addFloatingOrDockedArea(EditorType type, int importerTab = 0);
    std::string areaWindowTitle(const WorkspaceArea& area) const;
    void drawMainMenuBar();
    void drawContextCapsuleBanner();
    void drawShortcutCheatsheetModal();

    void handleGlobalShortcuts();
    void handleViewportNodeShortcuts();
    void duplicateSelectedNode();
    void createEmptyGroupNode();
    void deleteSelectedNode();
    void toggleSelectedVisibility();
    void toggleSelectedSolo();
    void clearAllSolo();
    void unhideAllNodes();
    void focusCameraOnSelectionOrScene();
    void renameSelectedNode(const std::string& newName);
    void resetTemporalPlaybackState();
    void syncPackageTextureThumbs();
    void clearPackageTextureThumbs();
    std::filesystem::path findPackFormat3Script() const;

    void drawAreaWindow(WorkspaceArea& area);
    void drawAreaHeaderBar(WorkspaceArea& area);
    void drawViewportAreaContent(WorkspaceArea& area);
    void drawOutlinerAreaContent(WorkspaceArea& area);
    void drawOutlinerNode(std::int32_t nodeIdx);
    void drawInspectorAreaContent(WorkspaceArea& area);
    void drawGraphEditorAreaContent(WorkspaceArea& area);
    void drawCharacterActionAreaContent(WorkspaceArea& area);
    void drawTimelineAreaContent(WorkspaceArea& area);
    void drawAssetImporterBuildAreaContent(WorkspaceArea& area);

    void drawEffectRecipeCard(const SceneNode& node);
    void scanWorkspaceAssets();
    std::vector<std::filesystem::path> effectSearchDirs() const;
    void syncSkillAndIdleLayersForCurrentAnim();
    void syncRendererOverlayResources();
    void appendAssetSummonLayers(const EffectPackage& sourcePkg, float baseOffsetSec, float baseEndSec);
    bool addManualOverlayLayer(const std::filesystem::path& efffxDir, const std::string& label, const std::string& category, const std::string& mountBoneName = {});
    void promoteLayerToPrimary(std::size_t idx);
    bool queryGamePrefabs();
    bool exportSelectedGamePrefabs(bool autoOpenFirst);
    std::filesystem::path locateAnimeStudioExe() const;

    bool drawCurveEditor(const char* label, MinMaxCurve& curve, float defaultMinY = -2.0f, float defaultMaxY = 2.0f);
    bool drawGradientEditor(const char* label, MinMaxGradient& grad);

    SDL_Window* window_ = nullptr;
    std::unique_ptr<VulkanDevice> device_;
    std::unique_ptr<ViewportTarget> viewportTarget_;
    std::unique_ptr<EffectRenderer> renderer_;

    VkSwapchainKHR swapchain_ = VK_NULL_HANDLE;
    VkFormat swapchainFormat_ = VK_FORMAT_B8G8R8A8_UNORM;
    VkExtent2D swapchainExtent_{1600, 960};
    std::vector<VkImage> swapchainImages_;
    std::vector<VkImageView> swapchainViews_;
    std::vector<VkFramebuffer> swapchainFramebuffers_;
    VkRenderPass swapchainRenderPass_ = VK_NULL_HANDLE;
    VkDescriptorPool imguiPool_ = VK_NULL_HANDLE;
    std::array<FrameSync, kMaxFramesInFlight> frames_{};
    std::vector<VkSemaphore> renderFinishedPerImage_;
    std::uint32_t frameIndex_ = 0;
    bool swapchainRebuildNeeded_ = false;
    bool imguiInitialized_ = false;

    Camera camera_;
    EffectPackage package_;
    EffectPackage baselinePackage_;
    EditHistory history_;
    bool hasPackage_ = false;
    bool hasBaseline_ = false;
    int compareMode_ = 0; // 0=仅看修改后, 1=仅看原版, 2=原版vs修改分屏
    float compareSplitFrac_ = 0.5f;
    std::string pendingUndoLabel_;

    std::unordered_map<std::string, int> curveKeySelectionMap_;
    std::unordered_map<std::string, int> gradColorKeySelectionMap_;
    std::unordered_map<std::string, int> gradAlphaKeySelectionMap_;
    int inspectorCurveTarget_ = 0;
    std::vector<VkDescriptorSet> packageTexThumbs_;
    std::uint32_t pendingViewportW_ = 0;
    std::uint32_t pendingViewportH_ = 0;

    CharacterModel character_;
    SkillTimelineDocument skillTimeline_;
    std::vector<std::filesystem::path> discoveredCharEffs_;
    std::vector<std::filesystem::path> discoveredWeaponEffs_;
    std::vector<std::filesystem::path> discoveredWorkspaceEffects_;
    std::vector<std::filesystem::path> recentEffectDirs_;
    bool scannedWorkspaceEffs_ = false;

    CharacterModel weaponModel_;
    bool weaponEnabled_ = true;
    std::int32_t weaponAttachBoneIdx_ = -1;
    glm::vec3 weaponLocalPos_{0.0f};
    glm::vec3 weaponLocalEulerDeg_{0.0f};
    float weaponScale_ = 1.0f;

    std::vector<EffectLayerSlot> overlayLayers_;
    bool multiSkillLayerSync_ = true;
    bool autoLoadAssetVfxNames_ = true;
    bool idleBuffLayerActive_ = true;
    bool charVfxPartVisible_ = false;
    std::array<char, 128> weaponBoneFilterBuf_{};

    std::int32_t selectedNodeIndex_ = -1;
    std::int32_t selectedMaterialIndex_ = -1;
    std::string reverseLookupMaterialId_;
    int gizmoOp_ = 0; // 0=移动(G), 1=旋转(R), 2=缩放(S)
    int viewportNavMode_ = 0; // 0=Blender习惯, 1=Unity习惯
    bool showShortcutModal_ = false;

    float timelineSec_ = 0.25f;
    float timelineDuration_ = 5.0f;
    bool playing_ = true;
    bool looping_ = true;
    float playbackSpeed_ = 1.0f;

    bool showGrid_ = true;
    bool showAxes_ = true;
    bool wireframe_ = false;
    bool showBoundsGizmo_ = false;
    bool showShapeGizmo_ = true;
    float exposure_ = 1.0f;
    float bloomIntensity_ = 0.22f;
    float bloomThreshold_ = 2.2f;
    bool bloomEnabled_ = true;
    bool outlineEnabled_ = true;
    int aaMode_ = 1; // 0=Off, 1=Endfield TAA+CAS, 2=FXAA
    float casStrength_ = 1.0f;
    std::uint32_t taaPhase_ = 0;
    int debugViewMode_ = 0; // 0=完整光照+泛光, 1=HDR原图, 2=透明通道, 3=运动矢量, 4=G-Buffer法线, 5=G-Buffer反照率, 6=深度缓冲, 7=泛光缓冲
    int bgPreset_ = 0;      // 0=深色工作室, 1=中性灰, 2=晴空日照, 3=深邃夜战, 4=纯黑对比
    WorldEnvironmentConfig worldEnv_{};

    bool layoutBuilt_ = false;
    bool rebuildPresetNextFrame_ = false;
    WorkspaceLayoutPreset activePreset_ = WorkspaceLayoutPreset::Standard;
    std::vector<WorkspaceArea> areas_;
    int nextAreaId_ = 1;
    int primaryViewportAreaId_ = 1;
    PendingAreaSplit pendingSplit_;

    std::array<char, 512> packagePathBuf_{};
    std::array<char, 512> charPathBuf_{};
    std::array<char, 512> charAnimPathBuf_{};
    std::array<char, 512> skillPathBuf_{};
    std::array<char, 128> boneFilterBuf_{};
    std::array<char, 128> outlinerFilterBuf_{};
    std::array<char, 128> animFilterBuf_{};
    int animCategoryFilter_ = 0;
    bool skillOnlyForCurrentAnim_ = false;

    std::array<char, 512> gameDirBuf_{};
    std::array<char, 512> gameWorkspaceBuf_{};
    std::array<char, 512> exportTargetRootBuf_{};
    std::array<char, 128> gameFilterBuf_{};
    std::vector<GamePrefabEntry> gamePrefabResults_;
    std::string gameImportStatus_;

    std::filesystem::path lastBuiltOutputDir_;
    std::filesystem::path lastBuiltFormat3ModDir_;
    std::string buildLogSummary_;
    std::string statusMessage_;
};

} // namespace ev
