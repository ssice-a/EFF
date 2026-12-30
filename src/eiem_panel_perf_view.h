#pragma once
#include "../deps/imgui/imgui.h"
#include "eiem_control_panel.h"
#include "eiem_panel_theme.h"
#include "eiem_panel_widgets.h"
#include "eiem_perf_types.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace EiemPanelPerfView {

using EiemPanelTheme::Palette;
using EiemPanelTheme::WithAlpha;
using namespace EiemPanelWidgets;

struct UiState {
  bool graphZoom50Ms = false;
  bool bucketShowPeak = false;
  bool onlyInSceneMods = true;
  int modSortMode = 0; // 0=Impact, 1=VRAM, 2=Verts/Shapes, 3=Rules, 4=DemandPrep
  char modSearch[96]{};
  std::string expandedModId;
  std::string lastExportPath;
  std::string lastExportError;
};

struct Callbacks {
  std::function<void(EiemControlPanel::Action)> sendPerfAction;
  std::function<void(const EiemPerf::PerfSnapshot&)> exportReport;
  std::function<void(const std::string& characterGroup, const std::string& modId)> locateMod;
  std::function<void(const std::string& characterGroup)> disableCharAppearance;
  std::function<void(const std::string& characterGroup, const std::string& modId)> soloModAppearance;
  std::function<void(const std::string& characterGroup)> restoreCharAppearance;
  std::function<void(bool)> setMiniHud;
#ifdef EIEM_PANEL_TEST
  std::function<void(EiemControlPanel::Action)> testAction;
#endif
};

inline bool ComparisonActive(EiemPerf::AbPhase phase) noexcept {
  using Phase = EiemPerf::AbPhase;
  return phase == Phase::SamplingOn || phase == Phase::WaitingHide ||
         phase == Phase::SamplingOff || phase == Phase::WaitingRestore;
}

inline bool ContainsCI(const std::string& hay, const char* needle) noexcept {
  if (!needle || !*needle) return true;
  std::string h = hay, n = needle;
  for (auto& c : h) if (c >= 'A' && c <= 'Z') c = char(c + ('a' - 'A'));
  for (auto& c : n) if (c >= 'A' && c <= 'Z') c = char(c + ('a' - 'A'));
  return h.find(n) != std::string::npos;
}

inline ImVec4 VerdictColor(EiemPerf::VerdictKind kind, const Palette& p) noexcept {
  switch (kind) {
    case EiemPerf::VerdictKind::Healthy:         return p.good;
    case EiemPerf::VerdictKind::ModCpuHeavy:     return p.danger;
    case EiemPerf::VerdictKind::ModGpuVramHeavy: return p.danger;
    case EiemPerf::VerdictKind::ModLoadHitch:    return p.warn;
    case EiemPerf::VerdictKind::GameBottleneck:  return p.cyan;
    case EiemPerf::VerdictKind::Mixed:           return p.warn;
    default:                                     return p.textSecondary;
  }
}

inline ImVec4 VerdictSoftBg(EiemPerf::VerdictKind kind, const Palette& p) noexcept {
  switch (kind) {
    case EiemPerf::VerdictKind::Healthy:         return p.goodSoft;
    case EiemPerf::VerdictKind::ModCpuHeavy:     return p.dangerSoft;
    case EiemPerf::VerdictKind::ModGpuVramHeavy: return p.dangerSoft;
    case EiemPerf::VerdictKind::ModLoadHitch:    return p.warnSoft;
    case EiemPerf::VerdictKind::GameBottleneck:  return p.cyanSoft;
    default:                                     return p.warnSoft;
  }
}

inline void DrawPerfDashboard(const EiemPerf::PerfSnapshot* snap, const Palette& p,
                              UiState& ui, const Callbacks& cb, bool english,
                              bool miniHudOn, bool canDisableAppearance) {
  auto L = [&](const char* zh, const char* en) noexcept { return english ? en : zh; };

  if (!snap) {
    ImGui::Spacing();
    ImGui::TextColored(p.textSecondary, "%s",
        L(u8"正在初始化性能采样器，请稍候片刻（游戏主循环渲染 1-2 帧后自动显示实时数据）...",
          "Initializing performance telemetry (waiting for 1-2 game frames)..."));
    return;
  }

  const float availW = std::max(260.f, ImGui::GetContentRegionAvail().x);
  const auto& ab = snap->abTest;
  const bool abActive = ComparisonActive(ab.phase);
  const bool lodTest = ab.kind == EiemPerf::AbKind::ForceLod;
  auto lodName = [&](int mode) {
    return mode == int(EiemForceLod::Mode::All) ? L(u8"全场景", "All") :
           mode == int(EiemForceLod::Mode::Character) ? L(u8"角色 / NPC", "Characters / NPCs") :
           L(u8"关闭", "Off");
  };
  auto clothName = [&](bool enabled) { return enabled ? L(u8"开", "On") : L(u8"关", "Off"); };

  // ── 1. Hero Attribution Verdict Banner ────────────────────────────────────
  {
    const ImVec4 vCol = VerdictColor(snap->verdict, p);
    const ImVec4 vBg  = VerdictSoftBg(snap->verdict, p);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, vBg);
    ImGui::PushStyleColor(ImGuiCol_Border, WithAlpha(vCol, 0.55f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 10.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {14.f, 11.f});
    if (ImGui::BeginChild("##perf_verdict_card", {0.f, 0.f},
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
      const char* head = english ? snap->verdictHeadlineEn.c_str() : snap->verdictHeadlineZh.c_str();
      const char* detail = english ? snap->verdictDetailEn.c_str() : snap->verdictDetailZh.c_str();
      if (!head || !*head) head = L(u8"正在采集性能基线...", "Collecting performance baseline...");

      // Top row: verdict title + status pills
      ImGui::PushStyleColor(ImGuiCol_Text, vCol);
      ImGui::TextWrapped("%s", head);
      ImGui::PopStyleColor();
      if (snap->modsHidden) {
        DrawPillBadge(L(u8"F11 Mod 已隐藏", "Mods Hidden (F11)"), p.warnSoft, p.warn);
      }
      if (snap->inLoading) {
        if (snap->modsHidden) ImGui::SameLine();
        DrawPillBadge(L(u8"场景加载中", "Loading"), p.cyanSoft, p.cyan);
      }
      if (detail && *detail) {
        ImGui::PushStyleColor(ImGuiCol_Text, p.textSecondary);
        ImGui::TextWrapped("%s", detail);
        ImGui::PopStyleColor();
      }
      ImGui::Spacing();

      // Keep both comparisons on one command path and let narrow toolbars wrap.
      using Action = EiemControlPanel::Action;
      auto comparisonButton = [&](Action action, bool clicked) {
#ifdef EIEM_PANEL_TEST
        if (cb.testAction) cb.testAction(action);
#endif
        if (clicked && cb.sendPerfAction) cb.sendPerfAction(action);
      };
      auto flowButton = [](const char* label) {
        const auto& style = ImGui::GetStyle();
        const float width = ImGui::CalcTextSize(label, nullptr, true).x + 2.f * style.FramePadding.x;
        if (ImGui::GetItemRectMax().x + style.ItemSpacing.x + width <=
            ImGui::GetCursorScreenPos().x + ImGui::GetContentRegionAvail().x) ImGui::SameLine();
      };
      if (!abActive) {
        const bool lodEnabled = snap->lodMode == int(EiemForceLod::Mode::Character) ||
                                snap->lodMode == int(EiemForceLod::Mode::All);
        const bool canTestLod = snap->lodReady && lodEnabled && !snap->inLoading;
        if (!lodEnabled) {
          ImGui::TextWrapped("%s", L(u8"LOD0 已关闭。请在设置中启用角色或全场景模式，再做对照。",
                                    "LOD0 is off. Enable Characters or All in Settings to compare."));
        } else if (!snap->lodReady) {
          ImGui::TextWrapped("%s", L(u8"内置 LOD0 未就绪，暂时无法对照。",
                                    "Built-in LOD0 is not ready for comparison."));
        } else {
          ImGui::TextWrapped(L(u8"LOD0：%s  |  远处布料与面部：%s  |  LOD0 控制 CPU 均值 %.3f ms",
                               "LOD0: %s  |  Distant cloth & face: %s  |  LOD0 control CPU avg %.3f ms"),
                             lodName(snap->lodMode), clothName(snap->lodClothFace),
                             snap->bucketAvgMs[static_cast<size_t>(EiemPerf::Bucket::ForceLod)]);
        }
        comparisonButton(Action::PerfAbStart,
            DrawAccentButton(L(u8"F11 对照 (2 × 3 秒)", "F11 A/B (2 x 3s)"), p));
        if (ImGui::IsItemHovered()) {
          ShowWrappedTooltip(L(u8"先采样 3 秒当前 Mod，再用 F11 隐藏 Mod 采样 3 秒，最后自动恢复。LOD0 设置不变。",
                               "Sample with Mods for 3s, hide them via F11 for 3s, then restore. LOD0 stays unchanged."));
        }
        const char* lodLabel = L(u8"LOD0 对照 (2 × 3 秒)", "LOD0 A/B (2 x 3s)");
        flowButton(lodLabel);
        ImGui::BeginDisabled(!canTestLod);
        comparisonButton(Action::PerfStartLodTest, DrawAccentButton(lodLabel, p, false));
        ImGui::EndDisabled();
        if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)) {
          ShowWrappedTooltip(L(u8"保持视角不变。先按当前 LOD0 配置采样 3 秒，再临时关闭 LOD0 采样 3 秒，最后自动恢复。Mod 显隐不变。",
                               "Keep the camera still. Sample current LOD0 for 3s, turn it off for 3s, then restore. Mod visibility stays unchanged."));
        }
        const char* hudLbl = miniHudOn ? L(u8"● Mini HUD: 开", "Mini HUD: ON")
                                       : L(u8"○ Mini HUD: 关", "Mini HUD: OFF");
        flowButton(hudLbl);
        if (DrawNavPill(hudLbl, miniHudOn, p)) {
          if (cb.setMiniHud) cb.setMiniHud(!miniHudOn);
        }
        if (ImGui::IsItemHovered()) {
          ShowWrappedTooltip(L(
              u8"开启后在游戏画面角落显示轻量级半透明性能浮窗（鼠标完全穿透，不抢夺游戏操作）；关闭面板和浮窗后后台零开销。",
              "Toggles a compact click-through corner HUD overlay. Closing both panel and HUD drops telemetry cost to zero."));
        }
        const char* exportLabel = L(u8"导出诊断报告", "Export Report");
        flowButton(exportLabel);
        if (DrawAccentButton(exportLabel, p, false)) {
          if (cb.exportReport) cb.exportReport(*snap);
          else if (cb.sendPerfAction) cb.sendPerfAction(Action::PerfExportReport);
        }
        if (ImGui::IsItemHovered()) {
          ShowWrappedTooltip(L(
              u8"导出性能概览、A/B 对照、子系统耗时、Mod 排行和卡顿快照到 plugin 目录的 .txt 和 .json 文件。",
              "Exports summary, A/B results, subsystem timings, Mod ledger and hitch log to .txt and .json in the plugin directory."));
        }
      } else {
        using Phase = EiemPerf::AbPhase;
        const char* stageTxt;
        if (lodTest) {
          ImGui::TextWrapped(L(u8"LOD0 对照：%s  |  远处布料与面部：%s  |  Mod 显隐不变",
                               "LOD0 test: %s  |  Distant cloth & face: %s  |  Mod visibility unchanged"),
                             lodName(ab.lodMode), clothName(ab.lodClothFace));
          stageTxt = ab.phase == Phase::SamplingOn  ? L(u8"[1/2] 当前 LOD0 (3 秒)", "[1/2] Current LOD0 (3s)") :
                     ab.phase == Phase::WaitingHide ? L(u8"正在临时关闭 LOD0...", "Disabling LOD0 temporarily...") :
                     ab.phase == Phase::SamplingOff ? L(u8"[2/2] 原生 LOD (3 秒)", "[2/2] Native LOD (3s)") :
                                                     L(u8"正在恢复 LOD0...", "Restoring LOD0...");
        } else {
          ImGui::TextWrapped(L(u8"F11 对照：两段 LOD0 均为%s", "F11 test: LOD0 fixed at %s"), lodName(ab.lodMode));
          stageTxt = ab.phase == Phase::SamplingOn  ? L(u8"[1/2] Mod 开启 (3 秒)", "[1/2] Mods ON (3s)") :
                     ab.phase == Phase::WaitingHide ? L(u8"正在临时隐藏 Mod (F11)...", "Hiding Mods (F11)...") :
                     ab.phase == Phase::SamplingOff ? L(u8"[2/2] Mod 隐藏 (3 秒)", "[2/2] Mods hidden (3s)") :
                                                     L(u8"正在恢复 Mod...", "Restoring Mods...");
        }
        ImGui::ProgressBar(ab.progress01, {-1.f, 0.f}, stageTxt);
        comparisonButton(Action::PerfAbCancel,
            DrawDangerButton(L(u8"取消测试并恢复", "Cancel & Restore"), p));
      }

      const std::string& expPath = !ui.lastExportPath.empty() ? ui.lastExportPath : snap->lastExportPath;
      const std::string& expErr  = !ui.lastExportError.empty() ? ui.lastExportError : snap->lastExportError;
      if (!expPath.empty()) {
        ImGui::TextColored(p.good, "%s %s", L(u8"已导出报告:", "Exported:"), expPath.c_str());
      } else if (!expErr.empty()) {
        ImGui::TextColored(p.danger, "%s %s", L(u8"导出失败:", "Export failed:"), expErr.c_str());
      }
      if (ab.phase == EiemPerf::AbPhase::Cancelled) {
        const auto& reason = english ? ab.cancelReasonEn : ab.cancelReasonZh;
        if (!reason.empty()) {
          ImGui::PushStyleColor(ImGuiCol_Text, p.warn);
          ImGui::TextWrapped("%s: %s", lodTest ? "LOD0" : "F11", reason.c_str());
          ImGui::PopStyleColor();
        }
      }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
  }

  // ── 1b. Completed A/B Causal Result Card ──────────────────────────────────
  if (ab.phase == EiemPerf::AbPhase::Done) {
    ImGui::Spacing();
    ImGui::PushStyleColor(ImGuiCol_ChildBg, p.cardBg);
    ImGui::PushStyleColor(ImGuiCol_Border, WithAlpha(p.accent, 0.45f));
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 9.f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.f, 9.f});
    if (ImGui::BeginChild("##perf_ab_result", {0.f, 0.f},
                          ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
      ImGui::TextColored(p.accent, "%s", lodTest ? L(u8"LOD0 对照结果（已恢复）", "LOD0 A/B results (restored)")
                                                  : L(u8"F11 对照结果（已恢复）", "F11 A/B results (restored)"));
      if (lodTest) {
        ImGui::TextWrapped(L(u8"测试时 LOD0：%s  |  远处布料与面部：%s  |  两段 Mod 均%s",
                             "Tested LOD0: %s  |  Distant cloth & face: %s  |  Mods %s in both samples"),
                           lodName(ab.lodMode), clothName(ab.lodClothFace),
                           ab.originalModsHidden ? L(u8"隐藏", "hidden") : L(u8"显示", "visible"));
      } else {
        ImGui::TextWrapped(L(u8"测试时两段 LOD0 均为%s", "LOD0 fixed at %s during both samples"), lodName(ab.lodMode));
      }
      if (ImGui::BeginTable("##ab_tbl", 4, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_SizingStretchSame)) {
        ImGui::TableSetupColumn(L(u8"指标", "Metric"));
        ImGui::TableSetupColumn(lodTest ? "A: LOD0" : L(u8"A: Mod 开启", "A: Mods ON"));
        ImGui::TableSetupColumn(lodTest ? L(u8"B: 原生 LOD", "B: Native LOD") : L(u8"B: Mod 隐藏", "B: Mods OFF"));
        ImGui::TableSetupColumn(L(u8"差值 (B - A)", "Delta (B - A)"));
        ImGui::TableHeadersRow();

        auto row = [&](const char* name, const char* onS, const char* offS, const char* dS, const ImVec4& dCol) {
          ImGui::TableNextRow();
          ImGui::TableNextColumn(); ImGui::TextUnformatted(name);
          ImGui::TableNextColumn(); ImGui::TextUnformatted(onS);
          ImGui::TableNextColumn(); ImGui::TextUnformatted(offS);
          ImGui::TableNextColumn(); ImGui::TextColored(dCol, "%s", dS);
        };
        char a[48], b[48], d[48];
        std::snprintf(a, sizeof(a), "%.1f FPS", ab.onFps);
        std::snprintf(b, sizeof(b), "%.1f FPS", ab.offFps);
        std::snprintf(d, sizeof(d), "%+.1f%%", ab.fpsGainPct);
        row(L(u8"平均帧率", "Avg FPS"), a, b, d, ab.fpsGainPct >= 10.f ? p.danger : p.good);

        std::snprintf(a, sizeof(a), "%.1f FPS", ab.onP1LowFps);
        std::snprintf(b, sizeof(b), "%.1f FPS", ab.offP1LowFps);
        std::snprintf(d, sizeof(d), "%+.1f FPS", ab.offP1LowFps - ab.onP1LowFps);
        row(L(u8"1% Low 帧率", "1% Low FPS"), a, b, d, (ab.offP1LowFps - ab.onP1LowFps) >= 6.f ? p.warn : p.good);

        std::snprintf(a, sizeof(a), "%.2f ms", ab.onAvgFrameMs);
        std::snprintf(b, sizeof(b), "%.2f ms", ab.offAvgFrameMs);
        std::snprintf(d, sizeof(d), "%+.2f ms", ab.offAvgFrameMs - ab.onAvgFrameMs);
        row(L(u8"平均帧时", "Avg frame"), a, b, d, p.textSecondary);

        std::snprintf(a, sizeof(a), "%.2f ms", ab.onEffMs);
        std::snprintf(b, sizeof(b), "%.2f ms", ab.offEffMs);
        std::snprintf(d, sizeof(d), "%+.2f ms", -ab.effSavedMs);
        row(L(u8"EFF CPU 耗时", "EFF CPU"), a, b, d, ab.effSavedMs >= 2.f ? p.danger : p.good);

        if (ab.onVramMb > 1.f || ab.offVramMb > 1.f) {
          std::snprintf(a, sizeof(a), "%.0f MB", ab.onVramMb);
          std::snprintf(b, sizeof(b), "%.0f MB", ab.offVramMb);
          std::snprintf(d, sizeof(d), "%+.0f MB", -ab.vramSavedMb);
          row(L(u8"显存占用 (VRAM)", "VRAM Usage"), a, b, d, ab.vramSavedMb >= 512.f ? p.warn : p.textSecondary);
        }
        ImGui::EndTable();
      }
    }
    ImGui::EndChild();
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor(2);
  }

  // ── 2. Four Big KPI Cards ─────────────────────────────────────────────────
  ImGui::Spacing();
  const int kpiCols = availW >= 620.f ? 4 : 2;
  const float gap = ImGui::GetStyle().ItemSpacing.x;
  const float cardW = (availW - gap * float(kpiCols - 1)) / float(kpiCols);

  char fpsVal[48], fpsSub[96];
  std::snprintf(fpsVal, sizeof(fpsVal), "%.0f FPS", snap->currentFps);
  std::snprintf(fpsSub, sizeof(fpsSub), L(u8"1%% Low %.0f · %.1fms", "1%% Low %.0f · %.1fms"),
                snap->p1LowFps, snap->avgFrameMs);
  const ImVec4 fpsCol = snap->currentFps >= 55.f ? p.good : (snap->currentFps >= 35.f ? p.warn : p.danger);

  char effVal[48], effSub[96];
  std::snprintf(effVal, sizeof(effVal), "%.2f ms", snap->effAvgMs);
  std::snprintf(effSub, sizeof(effSub), L(u8"占比 %.1f%% · 峰值 %.1fms", "Share %.1f%% · Peak %.1fms"),
                snap->effSharePct, snap->effPeakMs);
  const ImVec4 effCol = snap->effAvgMs < 1.2f ? p.good : (snap->effAvgMs < 2.5f ? p.warn : p.danger);

  char memVal[48], memSub[128], memTip[640];
  ImVec4 memCol = p.cyan;
  const double activeModMb = double(snap->totalActiveModVramBytes) / (1024.0 * 1024.0);
  const bool modPoolBlame = snap->texStreamOverBudget && !snap->modsHidden &&
      (activeModMb >= 256.0 || (snap->texBudgetMb > 64.f && activeModMb >= double(snap->texBudgetMb) * 0.15));
  if (snap->vramAvailable) {
    std::snprintf(memVal, sizeof(memVal), "%.1f / %.1f G", snap->vramUsedMb / 1024.f, snap->vramBudgetMb / 1024.f);
    std::snprintf(memSub, sizeof(memSub), L(u8"已载Mod ~%.0fM · 内存 %.1fG", "Loaded Mods ~%.0fM · RAM %.1fG"),
                  activeModMb, snap->ramWorkingSetMb / 1024.f);
    memCol = (snap->vramOverBudget || modPoolBlame) ? p.danger
           : (snap->vramNearBudget || snap->texStreamOverBudget ? p.warn : p.cyan);
  } else if (snap->texStreamAvailable && snap->texBudgetMb > 1.f) {
    std::snprintf(memVal, sizeof(memVal), "%.0f / %.0f M", snap->texCurrentMb, snap->texBudgetMb);
    std::snprintf(memSub, sizeof(memSub), L(u8"已载Mod ~%.0fM · 内存 %.1fG", "Loaded Mods ~%.0fM · RAM %.1fG"),
                  activeModMb, snap->ramWorkingSetMb / 1024.f);
    memCol = modPoolBlame ? p.danger : (snap->texStreamOverBudget ? p.warn : p.cyan);
  } else {
    std::snprintf(memVal, sizeof(memVal), "%.1f GB", snap->ramWorkingSetMb / 1024.f);
    std::snprintf(memSub, sizeof(memSub), L(u8"已载Mod ~%.0fMB (显存估算)", "Loaded Mods ~%.0fMB est."),
                  activeModMb);
  }
  if (snap->texStreamAvailable) {
    if (snap->texNonStreamAvailable) {
      std::snprintf(memTip, sizeof(memTip),
          L(u8"DXGI 显存: %.0f / %.0f MB | EFF 已加载 Mod 贴图: %.0f MB（已按 mod_texture_max_size 封顶）\nUnity 全游戏贴图流式池（含本体地图/建筑/UI，%s）:\n  当前 %.0f MB · 非流式常驻 %.0f MB · 理想需求 %.0f MB · 预算 %.0f MB\n说明：Unity 流式池接近预算 (90%%~100%%) 属正常缓存策略；仅当“非流式常驻”逼近预算或 Mod 占比过高时才需优化。",
            "DXGI VRAM: %.0f / %.0f MB | EFF Loaded Mod Textures: %.0f MB (post-cap)\nUnity Game-Wide Texture Pool (base world/UI included, %s):\n  Current %.0f MB · Non-Stream %.0f MB · Desired %.0f MB · Budget %.0f MB\nNote: 90%%-100%% pool utilization is normal Unity cache behavior; only pinned non-streaming overflow starves mips."),
          snap->vramUsedMb, snap->vramBudgetMb, activeModMb,
          snap->texStreamActive ? L(u8"开启", "ON") : L(u8"关闭", "OFF"),
          snap->texCurrentMb, snap->texNonStreamMb, snap->texDesiredMb, snap->texBudgetMb);
    } else {
      std::snprintf(memTip, sizeof(memTip),
          L(u8"DXGI 显存: %.0f / %.0f MB | EFF 已加载 Mod 贴图: %.0f MB（已按 mod_texture_max_size 封顶）\nUnity 全游戏贴图流式池（含本体地图/建筑/UI，%s）: 当前 %.0f MB / 目标 %.0f MB / 预算 %.0f MB\n说明：流式池接近预算属于正常缓存策略，仅当实际占比远超预算且 Mod 占用偏大时才需排查。",
            "DXGI VRAM: %.0f / %.0f MB | EFF Loaded Mod Textures: %.0f MB (post-cap)\nUnity Game-Wide Texture Pool (%s): Cur %.0f MB / Target %.0f MB / Budget %.0f MB\nNote: 90%%-100%% pool utilization is normal Unity cache behavior."),
          snap->vramUsedMb, snap->vramBudgetMb, activeModMb,
          snap->texStreamActive ? L(u8"开启", "ON") : L(u8"关闭", "OFF"),
          snap->texCurrentMb, snap->texTargetMb, snap->texBudgetMb);
    }
  } else {
    std::snprintf(memTip, sizeof(memTip), "%s",
        L(u8"通过 DXGI 直接查询本进程显存与系统预算（零渲染拦截）。接近或超过 95% 会触发共享内存换页暴卡。",
          "Process local VRAM vs Windows DXGI budget (no render hook). >= 95% causes severe paging stutters."));
  }

  char hitchVal[48], hitchSub[96];
  std::snprintf(hitchVal, sizeof(hitchVal), L(u8"%u 次", "%u"), snap->hitchCountRecent);
  std::snprintf(hitchSub, sizeof(hitchSub), L(u8"近240帧(>%.0fms) · 累计 %u", "240f (>%.0fms) · Total %u"),
                snap->hitchThresholdMs, snap->hitchCountTotal);
  const ImVec4 hitchCol = snap->hitchCountRecent == 0 ? p.good : (snap->hitchCountRecent <= 3 ? p.warn : p.danger);

  DrawMetricCard("kpi_fps", L(u8"帧率与流畅度", "FPS & 1% Low"), fpsVal, fpsSub, fpsCol, p, cardW, 74.f,
      L(u8"实时平均帧率与最差 1% 帧（1% Low）。1% Low 越低说明瞬时掉帧越明显。",
        "Rolling average FPS and 1% Low (99th percentile frame time). Low 1% Low indicates stutters."));
  ImGui::SameLine();
  DrawMetricCard("kpi_eff", L(u8"EFF 插件 CPU", "EFF Plugin CPU"), effVal, effSub, effCol, p, cardW, 74.f,
      L(u8"EFF 所有子系统每帧消耗的 CPU 总耗时。通常应低于 1.2ms；若极低却卡顿，多为 GPU 或游戏本体瓶颈。",
        "Total per-frame CPU time spent inside EFF hooks & subsystems. Usually < 1.2ms."));
  if (kpiCols == 4) ImGui::SameLine();
  DrawMetricCard("kpi_vram", snap->vramAvailable ? L(u8"显存 / Mod 贴图", "VRAM / Mod Tex")
                                                 : L(u8"内存 / Mod 贴图", "RAM / Mod Tex"),
      memVal, memSub, memCol, p, cardW, 74.f, memTip);
  ImGui::SameLine();
  DrawMetricCard("kpi_hitch", L(u8"瞬时卡顿检测", "Stutter / Hitches"), hitchVal, hitchSub, hitchCol, p, cardW, 74.f,
      L(u8"超过动态阈值的单帧长耗时尖峰次数，下方图表以红点标注并在日志记录当时热点模块。",
        "Single-frame spikes exceeding the dynamic hitch threshold, marked with red pins below."));

  // ── 3. Dual Frametime Graph & Subsystem Stacked Bar ─────────────────────
  ImGui::Spacing();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, p.cardBg);
  ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 9.f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.f, 10.f});
  if (ImGui::BeginChild("##perf_charts_card", {0.f, 0.f},
                        ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
    ImGui::TextColored(p.textPrimary, "%s", L(u8"帧时间与 EFF CPU 实时曲线（最近 240 帧）", "Real-Time Frametime vs EFF CPU (Last 240 Frames)"));
    ImGui::SameLine();
    if (ImGui::SmallButton(ui.graphZoom50Ms ? L(u8"量程: 50ms 细节", "Scale: 50ms Zoom")
                                            : L(u8"量程: 自动适应", "Scale: Auto"))) {
      ui.graphZoom50Ms = !ui.graphZoom50Ms;
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(abActive);
    if (ImGui::SmallButton(L(u8"重置曲线", "Reset"))) {
      ui.lastExportPath.clear();
      ui.lastExportError.clear();
      if (cb.sendPerfAction) cb.sendPerfAction(EiemControlPanel::Action::PerfResetCounters);
    }
    ImGui::EndDisabled();
    DrawDualFrametimeGraph("eff_ft_graph", *snap, ui.graphZoom50Ms, p, english, 134.f);

    ImGui::Spacing();
    ImGui::TextColored(p.textPrimary, "%s", L(u8"EFF 子系统耗时构成", "EFF Subsystem Breakdown"));
    ImGui::SameLine();
    if (ImGui::SmallButton(ui.bucketShowPeak ? L(u8"显示: 峰值 Peak", "Mode: Peak ms")
                                             : L(u8"显示: 均值 Avg", "Mode: Avg ms"))) {
      ui.bucketShowPeak = !ui.bucketShowPeak;
    }
    DrawStackedBucketBar("eff_bucket_bar", ui.bucketShowPeak ? snap->bucketPeakMs : snap->bucketAvgMs, p, english);
  }
  ImGui::EndChild();
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(2);

  // ── 4. Per-Mod Resource & Overhead Leaderboard ────────────────────────────
  ImGui::Spacing();
  ImGui::PushStyleColor(ImGuiCol_ChildBg, p.cardBg);
  ImGui::PushStyleColor(ImGuiCol_Border, p.borderSubtle);
  ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 9.f);
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12.f, 10.f});
  if (ImGui::BeginChild("##perf_mods_card", {0.f, 0.f},
                        ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY)) {
    char hdr[128];
    std::snprintf(hdr, sizeof(hdr),
        L(u8"Mod 资源与负载排行（已装 %zu 个 · 已加载贴图约 %.0f MB）",
          "Mod Resource & Overhead Leaderboard (%zu installed · ~%.0f MB loaded textures)"),
        snap->mods.size(), double(snap->totalInstalledModVramBytes) / (1024.0 * 1024.0));
    ImGui::TextColored(p.textPrimary, "%s", hdr);

    // Filter & sort bar
    ImGui::Checkbox(L(u8"仅看当前场景激活", "In-Scene Only"), &ui.onlyInSceneMods);
    ImGui::SameLine();
    const char* sortItems[] = {
      L(u8"按综合影响", "Sort: Impact"),
      L(u8"按贴图显存", "Sort: VRAM"),
      L(u8"按模型顶点数", "Sort: Vertices"),
      L(u8"按物理与规则数", "Sort: Rules"),
      L(u8"按加载准备耗时", "Sort: Prep ms"),
    };
    ImGui::SetNextItemWidth(145.f);
    ImGui::Combo("##mod_perf_sort", &ui.modSortMode, sortItems, 5);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(std::max(100.f, ImGui::GetContentRegionAvail().x));
    ImGui::InputTextWithHint("##mod_perf_search", L(u8"搜索 Mod 名称...", "Search Mod..."),
                             ui.modSearch, sizeof(ui.modSearch));

    std::vector<const EiemPerf::ModPerfRow*> list;
    list.reserve(snap->mods.size());
    for (const auto& m : snap->mods) {
      if (ui.onlyInSceneMods && !m.activeInScene) continue;
      if (!ContainsCI(m.label, ui.modSearch) && !ContainsCI(m.id, ui.modSearch)) continue;
      list.push_back(&m);
    }

    auto sortMetric = [&](const EiemPerf::ModPerfRow* m) -> double {
      switch (ui.modSortMode) {
        case 1: return double(m->estimatedVramBytes);
        case 2: return double(m->totalMeshVertices) + double(m->totalBlendShapes) * 500.0;
        case 3: return double(m->activeClothRules * 3 + m->activeBonePoseRules * 2 +
                              m->activeRendererRules + m->activeFaceRules + m->activeInteracts + m->activeSprings);
        case 4: return double(m->recentPrepMs);
        default: return double(m->impactScore);
      }
    };
    std::stable_sort(list.begin(), list.end(), [&](const EiemPerf::ModPerfRow* a, const EiemPerf::ModPerfRow* b) {
      return sortMetric(a) > sortMetric(b);
    });

    if (list.empty()) {
      ImGui::TextColored(p.textMuted, "%s",
          ui.onlyInSceneMods ? L(u8"当前场景暂无激活的 Mod（取消勾选「仅看当前场景激活」可查看全部已安装 Mod）",
                                 "No active Mods in current scene (uncheck 'In-Scene Only' to view all installed Mods)")
                             : L(u8"没有匹配的 Mod", "No matching Mods"));
    } else {
      const double maxVal = std::max(1.0, sortMetric(list.front()));
      const size_t shownMax = std::min<size_t>(list.size(), 25);
      for (size_t i = 0; i < shownMax; ++i) {
        const auto& m = *list[i];
        const double vramMb = double(m.estimatedVramBytes) / (1024.0 * 1024.0);
        const uint32_t totalRules = m.activeClothRules + m.activeBonePoseRules +
                                    m.activeRendererRules + m.activeFaceRules + m.activeInteracts + m.activeSprings;
        char rightTxt[128];
        if (ui.modSortMode == 2) {
          std::snprintf(rightTxt, sizeof(rightTxt), L(u8"%.1f万顶点 · %u形态键", "%.1fk verts · %u shapes"),
                        double(m.totalMeshVertices) / (english ? 1000.0 : 10000.0), m.totalBlendShapes);
        } else if (ui.modSortMode == 3) {
          std::snprintf(rightTxt, sizeof(rightTxt), L(u8"%u 规则 (物理%u/骨姿%u/交互%u)", "%u rules (cloth %u/pose %u/int %u)"),
                        totalRules, m.activeClothRules, m.activeBonePoseRules, m.activeInteracts);
        } else if (ui.modSortMode == 4) {
          std::snprintf(rightTxt, sizeof(rightTxt), L(u8"准备 %.0fms (%u次)", "Prep %.0fms (%ux)"),
                        m.recentPrepMs, m.recentPrepCount);
        } else {
          std::snprintf(rightTxt, sizeof(rightTxt), L(u8"~%.0f MB · %.1f万顶 · %u渲染", "~%.0f MB · %.1fk v · %u ren"),
                        vramMb, double(m.totalMeshVertices) / (english ? 1000.0 : 10000.0), m.boundRenderers);
        }

        const char* badge = nullptr;
        ImVec4 badgeCol = p.cyan;
        if (m.textures8K > 0) { badge = "8K"; badgeCol = p.danger; }
        else if (m.textures4K >= 4 || vramMb >= 300.0) { badge = "4K+"; badgeCol = p.warn; }
        else if (m.activeClothRules > 0) { badge = L(u8"物理", "Cloth"); badgeCol = p.accent; }
        else if (m.activeInScene) { badge = L(u8"在场", "Live"); badgeCol = p.good; }

        const ImVec4 barCol = m.textures8K > 0 || vramMb >= 512.0 ? p.danger
                            : (vramMb >= 200.0 || m.recentPrepMs >= 150.f ? p.warn
                            : (m.activeInScene ? p.cyan : p.textMuted));

        const float frac = float(std::clamp(sortMetric(&m) / maxVal, 0.04, 1.0));
        if (DrawRankBarRow(m.id.c_str(), m.label.c_str(), rightTxt, frac, barCol, badge, badgeCol, p, 28.f)) {
          ui.expandedModId = (ui.expandedModId == m.id) ? std::string{} : m.id;
        }
        if (ImGui::IsItemHovered()) {
          ImGui::BeginTooltip();
          ImGui::TextColored(p.accent, "%s", m.label.c_str());
          ImGui::Text(L(u8"绑定渲染器: %u（可见 %u · 惰性槽 %u） | 部件: %u · 唯一网格: %u",
                        "Bound Renderers: %u (Visible %u · Lazy %u) | Parts: %u · Unique Meshes: %u"),
                      m.boundRenderers, m.visibleRenderers, m.lazyRenderers, m.partCount, m.uniqueMeshCount);
          ImGui::Text(L(u8"已加载显存: %.1f MB | 贴图: 已载 %u / 声明 %u 张（最大 %upx，8K:%u，4K:%u，无Mip:%u）",
                        "Loaded VRAM: %.1f MB | Textures: %u / %u loaded (max %upx, 8K:%u, 4K:%u, 1-Mip:%u)"),
                      vramMb, m.loadedTextures, m.textureCount, m.maxTextureDim, m.textures8K, m.textures4K, m.nonStreamTextures);
          ImGui::Text(L(u8"网格总顶点: %llu | 形态键: %u",
                        "Mesh Vertices: %llu | BlendShapes: %u"),
                      static_cast<unsigned long long>(m.totalMeshVertices), m.totalBlendShapes);
          if (totalRules > 0) {
            ImGui::Text(L(u8"规则数: 全局布料 %u · 骨姿 %u · 渲染规则 %u · 表情 %u · 3D交互 %u · 弹簧 %u",
                          "Rules: Cloth %u · BonePose %u · Render %u · Face %u · Interact %u · Spring %u"),
                        m.activeClothRules, m.activeBonePoseRules, m.activeRendererRules,
                        m.activeFaceRules, m.activeInteracts, m.activeSprings);
          }
          if (m.recentPrepCount > 0) {
            ImGui::TextColored(p.warn,
                L(u8"近60秒按需加载: %.1f ms（%u 次 | 读头 %.0f · 材质 %.0f · 贴图 %.0f ms）",
                  "Recent demand prep (60s): %.1f ms (%u loads | hdr %.0f · mat %.0f · tex %.0f ms)"),
                m.recentPrepMs, m.recentPrepCount, m.recentHeaderMs, m.recentMaterialMs, m.recentTextureMs);
          }
          ImGui::TextColored(p.textMuted, "%s", L(u8"点击展开快捷操作", "Click row for quick actions"));
          ImGui::EndTooltip();
        }

        if (ui.expandedModId == m.id) {
          ImGui::Indent(10.f);
          if (cb.locateMod) {
            if (ImGui::SmallButton(L(u8"定位到此 Mod 控制页", "Jump to Mod Controls"))) {
              cb.locateMod(m.characterGroup, m.id);
            }
          }
          if (!abActive && !m.characterGroup.empty() && canDisableAppearance && !snap->modsHidden) {
            if (cb.disableCharAppearance) {
              ImGui::SameLine();
              if (ImGui::SmallButton(L(u8"切回原版排查", "Switch to Original"))) {
                cb.disableCharAppearance(m.characterGroup);
              }
            }
            if (cb.soloModAppearance) {
              ImGui::SameLine();
              if (ImGui::SmallButton(L(u8"仅启用此 Mod", "Solo This Mod"))) {
                cb.soloModAppearance(m.characterGroup, m.id);
              }
            }
            if (cb.restoreCharAppearance) {
              ImGui::SameLine();
              if (ImGui::SmallButton(L(u8"恢复规则组合", "Restore Rules"))) {
                cb.restoreCharAppearance(m.characterGroup);
              }
            }
          }
          ImGui::Unindent(10.f);
        }
      }
      if (list.size() > shownMax) {
        ImGui::TextColored(p.textMuted, L(u8"仅展示前 %zu 项（共 %zu 项，可使用上方搜索过滤）",
                                          "Showing top %zu of %zu Mods (use search to filter)"),
                           shownMax, list.size());
      }
    }
  }
  ImGui::EndChild();
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor(2);

  // ── 5. Collapsible Developer / Author Leak & Hitch Diagnostics ──────────────
  ImGui::Spacing();
  if (ImGui::CollapsingHeader(L(u8"高级排查 · 内存泄漏基线对比 / 卡顿快照 / 按需加载事件###perf_dev",
                                "Advanced · Leak Baseline Diff / Hitch Log / Demand Loads###perf_dev"))) {
    // 5a. Baseline Leak Diff
    if (DrawAccentButton(L(u8"记录当前基准快照", "Capture Baseline"), p, false)) {
      if (cb.sendPerfAction) cb.sendPerfAction(EiemControlPanel::Action::PerfCaptureBaseline);
    }
    if (snap->hasBaseline) {
      ImGui::SameLine();
      if (ImGui::SmallButton(L(u8"清除基准", "Clear Baseline"))) {
        if (cb.sendPerfAction) cb.sendPerfAction(EiemControlPanel::Action::PerfClearBaseline);
      }
      ImGui::SameLine();
      const uint64_t ageSec = (snap->timestampMs >= snap->baselineTimestampMs)
          ? (snap->timestampMs - snap->baselineTimestampMs) / 1000ULL : 0ULL;
      ImGui::TextColored(p.textMuted, L(u8"已记录于 %llu 秒前（切换场景或多次 F10 后对比差值，排查泄漏）",
                                        "Captured %llus ago (compare after scene switches or F10 reloads)"),
                         static_cast<unsigned long long>(ageSec));
    } else {
      ImGui::SameLine();
      ImGui::TextColored(p.textMuted, "%s",
          L(u8"建议：记录基准 → 切换地图或 F10 重载 5 次 → 回到同地观察增量是否归零",
            "Tip: capture baseline -> teleport or F10 5x -> return and check deltas"));
    }

    if (ImGui::BeginTable("##leak_tbl", snap->hasBaseline ? 4 : 2,
                          ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
      ImGui::TableSetupColumn(L(u8"内部对象 / 计数器", "Runtime Counter"), ImGuiTableColumnFlags_WidthStretch, 1.8f);
      if (snap->hasBaseline) ImGui::TableSetupColumn(L(u8"基准", "Baseline"), ImGuiTableColumnFlags_WidthStretch, 0.8f);
      ImGui::TableSetupColumn(L(u8"当前", "Current"), ImGuiTableColumnFlags_WidthStretch, 0.8f);
      if (snap->hasBaseline) ImGui::TableSetupColumn(L(u8"变化 Δ", "Delta"), ImGuiTableColumnFlags_WidthStretch, 0.8f);
      ImGui::TableHeadersRow();

      auto uRow = [&](const char* name, uint32_t baseVal, uint32_t curVal, int warnDelta) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn(); ImGui::TextUnformatted(name);
        if (snap->hasBaseline) { ImGui::TableNextColumn(); ImGui::Text("%u", baseVal); }
        ImGui::TableNextColumn(); ImGui::Text("%u", curVal);
        if (snap->hasBaseline) {
          const int64_t d = int64_t(curVal) - int64_t(baseVal);
          const ImVec4 col = d >= warnDelta ? p.danger : (d > 0 ? p.warn : p.good);
          ImGui::TableNextColumn();
          ImGui::TextColored(col, "%+lld", static_cast<long long>(d));
        }
      };
      auto fRow = [&](const char* name, float baseVal, float curVal, float warnDelta, const char* unit) {
        ImGui::TableNextRow();
        ImGui::TableNextColumn(); ImGui::TextUnformatted(name);
        if (snap->hasBaseline) { ImGui::TableNextColumn(); ImGui::Text("%.0f %s", baseVal, unit); }
        ImGui::TableNextColumn(); ImGui::Text("%.0f %s", curVal, unit);
        if (snap->hasBaseline) {
          const float d = curVal - baseVal;
          const ImVec4 col = d >= warnDelta ? p.danger : (d > warnDelta * 0.35f ? p.warn : p.good);
          ImGui::TableNextColumn();
          ImGui::TextColored(col, "%+.0f %s", d, unit);
        }
      };
      const auto& b = snap->baseline;
      const auto& c = snap->counters;
      uRow("RuntimeShapes::bound", b.boundRenderers, c.boundRenderers, 32);
      uRow("LazyMaterial Renderers", b.lazyRenderers, c.lazyRenderers, 16);
      uRow("RendererCompositor::records", b.compositorRecords, c.compositorRecords, 32);
      uRow("Compositor::pooledClones", b.compositorPooledClones, c.compositorPooledClones, 16);
      uRow("RuntimeMaterials::bound", b.materialBoundCount, c.materialBoundCount, 24);
      uRow("Dissolve Textures", b.dissolveTextureCount, c.dissolveTextureCount, 8);
      uRow("GlobalCloth (roots / bindings)", b.globalClothBindings, c.globalClothBindings, 12);
      uRow("Pointer 3D RootCache", b.pointerRootCacheCount, c.pointerRootCacheCount, 12);
      uRow("FullReload liveParts / UI / Clones",
           b.livePartsCount + b.liveUIModelsCount + b.liveControlledClonesCount,
           c.livePartsCount + c.liveUIModelsCount + c.liveControlledClonesCount, 20);
      fRow(L(u8"进程内存 (WorkingSet)", "Process RAM (WS)"), b.ramWorkingSetMb, c.ramWorkingSetMb, 300.f, "MB");
      if (snap->vramAvailable) {
        fRow(L(u8"DXGI 显存 (VRAM)", "DXGI Local VRAM"), b.vramUsedMb, c.vramUsedMb, 300.f, "MB");
      }
      if (snap->texStreamAvailable) {
        fRow(L(u8"Unity 贴图流式池 (Current)", "Unity Texture Pool (Current)"), b.texCurrentMb, c.texCurrentMb, 256.f, "MB");
      }
      ImGui::EndTable();
    }

    // 5b. Recent Hitch Snapshots
    ImGui::Spacing();
    ImGui::TextColored(p.textPrimary, L(u8"最近卡顿快照（共 %zu 条）", "Recent Hitch Snapshots (%zu)"), snap->hitches.size());
    if (!snap->hitches.empty()) {
      ImGui::SameLine();
      if (ImGui::SmallButton(L(u8"清空快照", "Clear"))) {
        if (cb.sendPerfAction) cb.sendPerfAction(EiemControlPanel::Action::PerfClearHitches);
      }
      if (ImGui::BeginTable("##hitch_tbl", 5, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(L(u8"帧号", "Frame"), ImGuiTableColumnFlags_WidthFixed, 68.f);
        ImGui::TableSetupColumn(L(u8"总帧时", "Frame"), ImGuiTableColumnFlags_WidthFixed, 70.f);
        ImGui::TableSetupColumn("EFF CPU", ImGuiTableColumnFlags_WidthFixed, 72.f);
        ImGui::TableSetupColumn(L(u8"当时热点", "Hotspot"), ImGuiTableColumnFlags_WidthStretch, 1.2f);
        ImGui::TableSetupColumn(L(u8"状态标记", "Tags"), ImGuiTableColumnFlags_WidthStretch, 1.0f);
        ImGui::TableHeadersRow();
        for (const auto& h : snap->hitches) {
          ImGui::TableNextRow();
          ImGui::TableNextColumn(); ImGui::Text("#%d", h.frame);
          ImGui::TableNextColumn(); ImGui::TextColored(p.danger, "%.1f ms", h.frameMs);
          ImGui::TableNextColumn(); ImGui::TextColored(h.effMs >= 3.f ? p.warn : p.textSecondary, "%.2f ms", h.effMs);
          ImGui::TableNextColumn();
          ImGui::TextUnformatted(EiemPerf::BucketName(h.topBucket, english));
          ImGui::TableNextColumn();
          std::string tags;
          if (h.demandSpike) tags += L(u8"[加载准备] ", "[Demand] ");
          if (h.modsHidden) tags += L(u8"[F11隐藏] ", "[Hidden] ");
          if (!h.topMod.empty()) tags += h.topMod;
          ImGui::TextColored(p.textMuted, "%s", tags.empty() ? "-" : tags.c_str());
        }
        ImGui::EndTable();
      }
    } else {
      ImGui::TextColored(p.textMuted, "%s", L(u8"暂无记录到的长帧卡顿尖峰。", "No hitch spikes captured yet."));
    }

    // 5c. Recent Mod On-Demand Load Events
    if (!snap->demandLoads.empty()) {
      ImGui::Spacing();
      ImGui::TextColored(p.textPrimary, L(u8"最近 Mod 按需加载准备（仅统计命中 Mod 的 Bundle，%zu 条）",
                                          "Recent Mod On-Demand Preparations (%zu)"), snap->demandLoads.size());
      if (ImGui::BeginTable("##demand_tbl", 5, ImGuiTableFlags_BordersInnerH | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingStretchProp)) {
        ImGui::TableSetupColumn(L(u8"总耗时", "Total"), ImGuiTableColumnFlags_WidthFixed, 68.f);
        ImGui::TableSetupColumn(L(u8"读头 / 材质 / 贴图 (ms)", "Hdr / Mat / Tex (ms)"), ImGuiTableColumnFlags_WidthStretch, 1.15f);
        ImGui::TableSetupColumn(L(u8"涉及 Mod", "Mods"), ImGuiTableColumnFlags_WidthStretch, 1.35f);
        ImGui::TableSetupColumn(L(u8"材质/头", "Mat/Hdr"), ImGuiTableColumnFlags_WidthFixed, 68.f);
        ImGui::TableSetupColumn("Bundle", ImGuiTableColumnFlags_WidthFixed, 76.f);
        ImGui::TableHeadersRow();
        for (const auto& ev : snap->demandLoads) {
          ImGui::TableNextRow();
          ImGui::TableNextColumn();
          ImGui::TextColored(ev.prepareMs >= 150.f ? p.danger : (ev.prepareMs >= 40.f ? p.warn : p.good),
                             "%.1f ms", ev.prepareMs);
          ImGui::TableNextColumn();
          ImGui::TextColored(p.textSecondary, "%.0f / %.0f / %.0f",
                             ev.headerReadMs, ev.materialBuildMs, ev.texturePrepMs);
          ImGui::TableNextColumn();
          ImGui::TextUnformatted(ev.modsSummary.empty() ? "-" : ev.modsSummary.c_str());
          ImGui::TableNextColumn();
          ImGui::Text("%u / %u", ev.materials, ev.openedHeaders);
          ImGui::TableNextColumn();
          ImGui::Text("%08llX", static_cast<unsigned long long>(ev.bundleHash & 0xFFFFFFFFULL));
        }
        ImGui::EndTable();
      }
    }
  }
}

// Compact translucent corner Mini HUD (rendered into its own click-through layered HWND)
inline void DrawMiniPerfHud(const EiemPerf::PerfSnapshot* snap, const Palette& p,
                            bool english, float w, float h) {
  ImGui::SetNextWindowPos({0.f, 0.f});
  ImGui::SetNextWindowSize({w, h});
  ImGui::PushStyleColor(ImGuiCol_WindowBg, {0.f, 0.f, 0.f, 0.f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0.f, 0.f});
  ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.f);
  ImGui::Begin("##EFF_MiniPerfHud", nullptr,
      ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoInputs |
      ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
      ImGuiWindowFlags_NoBackground);
  auto* dl = ImGui::GetWindowDrawList();

  const ImVec4 glassBg = p.mode == EiemPanelTheme::Mode::Light
      ? ImVec4(0.95f, 0.96f, 0.98f, 0.84f)
      : ImVec4(0.055f, 0.064f, 0.084f, 0.82f);
  dl->AddRectFilled({1.f, 1.f}, {w - 1.f, h - 1.f}, U32(glassBg), 10.f);
  const ImVec4 vCol = snap ? VerdictColor(snap->verdict, p) : p.textMuted;
  dl->AddRect({1.f, 1.f}, {w - 1.f, h - 1.f}, U32(WithAlpha(vCol, 0.50f)), 10.f, 0, 1.2f);
  dl->AddCircleFilled({14.f, 17.f}, 4.5f, U32(vCol));

  const float smallF = std::max(11.f, ImGui::GetFontSize() * 0.78f);
  if (snap) {
    char topLine[128];
    if (snap->vramAvailable) {
      std::snprintf(topLine, sizeof(topLine), "%.0f FPS (1%% %.0f)  EFF %.2fms  V %.1f/%.1fG",
                    snap->currentFps, snap->p1LowFps, snap->effAvgMs,
                    snap->vramUsedMb / 1024.f, snap->vramBudgetMb / 1024.f);
    } else {
      std::snprintf(topLine, sizeof(topLine), "%.0f FPS (1%% %.0f)  EFF %.2fms  RAM %.1fG",
                    snap->currentFps, snap->p1LowFps, snap->effAvgMs,
                    snap->ramWorkingSetMb / 1024.f);
    }
    dl->PushClipRect({23.f, 6.f}, {w - 8.f, 28.f}, true);
    dl->AddText(ImGui::GetFont(), smallF, {25.f, 10.f}, U32(p.textPrimary), topLine);
    dl->PopClipRect();

    // Mini 120-frame sparkline
    const float gx = 10.f, gy = 30.f, gw = w - 20.f, gh = h - 38.f;
    dl->AddRectFilled({gx, gy}, {gx + gw, gy + gh}, U32(WithAlpha(p.graphBg, 0.65f)), 5.f);
    const float ref16 = gy + gh - std::clamp(16.67f / 50.f, 0.f, 1.f) * gh;
    dl->AddLine({gx, ref16}, {gx + gw, ref16}, U32(p.graphRef60), 1.f);

    const uint32_t total = std::min<uint32_t>(snap->historyCount, uint32_t(EiemPerf::kHistoryCapacity));
    const uint32_t n = std::min<uint32_t>(total, 120u);
    if (n >= 2) {
      const uint32_t startIdx = (snap->historyWriteIdx + uint32_t(EiemPerf::kHistoryCapacity) - n)
                              % uint32_t(EiemPerf::kHistoryCapacity);
      const float dx = gw / 119.f;
      const float xOff = gx + float(120u - n) * dx;
      ImVec2 pf{}, pe{};
      for (uint32_t i = 0; i < n; ++i) {
        const uint32_t idx = (startIdx + i) % uint32_t(EiemPerf::kHistoryCapacity);
        const float x = xOff + float(i) * dx;
        const float yf = gy + gh - std::clamp(snap->historyFrameMs[idx] / 50.f, 0.f, 1.f) * gh;
        const float ye = gy + gh - std::clamp(snap->historyEffMs[idx] / 50.f, 0.f, 1.f) * gh;
        const ImVec2 cf(x, yf), ce(x, ye);
        if (i > 0) {
          dl->AddLine(pf, cf, U32(p.graphFrameLine), 1.3f);
          dl->AddLine(pe, ce, U32(p.graphEffLine), 1.2f);
        }
        if (snap->historyHitch[idx]) dl->AddCircleFilled({x, std::max(gy + 2.f, yf)}, 2.f, U32(p.danger));
        pf = cf; pe = ce;
      }
    }
  } else {
    dl->AddText(ImGui::GetFont(), smallF, {25.f, 10.f}, U32(p.textSecondary),
                english ? "EFF Perf HUD · Waiting for frames..." : u8"EFF 性能浮窗 · 等待采样...");
  }

  ImGui::End();
  ImGui::PopStyleVar(2);
  ImGui::PopStyleColor();
}

}  // namespace EiemPanelPerfView
