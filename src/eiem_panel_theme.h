#pragma once
#include "../deps/imgui/imgui.h"
#include "eiem_perf_types.h"
#include <algorithm>
#include <array>
#include <cmath>

// SPF-inspired Obsidian Frosted Dark Glass & Frosted Silver Light Glass theme system
// tailored for Arknights: Endfield (subtle industrial amber-gold + cyan-slate accents).
namespace EiemPanelTheme {

enum class Mode : int {
  Dark = 0,
  Light = 1,
};

struct Palette {
  Mode mode = Mode::Dark;
  float opacity = 0.96f;

  // Surfaces
  ImVec4 windowBg{};
  ImVec4 headerBg{};
  ImVec4 sidebarBg{};
  ImVec4 cardBg{};
  ImVec4 cardBgHover{};
  ImVec4 cardBgActive{};
  ImVec4 frameBg{};
  ImVec4 frameBgHover{};
  ImVec4 frameBgActive{};
  ImVec4 popupBg{};
  ImVec4 separator{};
  ImVec4 border{};
  ImVec4 borderSubtle{};

  // Text
  ImVec4 textPrimary{};
  ImVec4 textSecondary{};
  ImVec4 textMuted{};

  // Brand & interactive accents (Endfield Amber-Gold + Cyan-Slate)
  ImVec4 accent{};         // Primary interactive highlight (amber-gold)
  ImVec4 accentHover{};
  ImVec4 accentActive{};
  ImVec4 accentSoft{};     // Tinted pill/selected background
  ImVec4 accentText{};     // Text on accent fill
  ImVec4 cyan{};           // Secondary telemetry / live indicator cyan
  ImVec4 cyanSoft{};

  // Semantic health colors (for Perf & status pills)
  ImVec4 good{};
  ImVec4 goodSoft{};
  ImVec4 warn{};
  ImVec4 warnSoft{};
  ImVec4 danger{};
  ImVec4 dangerSoft{};

  // Buttons
  ImVec4 btnBg{};
  ImVec4 btnHover{};
  ImVec4 btnActive{};
  ImVec4 btnDangerBg{};
  ImVec4 btnDangerHover{};

  // Graph & 8-bucket telemetry palette
  ImVec4 graphBg{};
  ImVec4 graphGrid{};
  ImVec4 graphFrameLine{};
  ImVec4 graphFrameFill{};
  ImVec4 graphEffLine{};
  ImVec4 graphEffFill{};
  ImVec4 graphRef60{};
  ImVec4 graphRef120{};
  std::array<ImVec4, EiemPerf::kBucketCount> bucketColors{};
};

inline ImVec4 WithAlpha(const ImVec4& c, float a) noexcept {
  return ImVec4(c.x, c.y, c.z, std::clamp(a, 0.f, 1.f));
}

inline Palette BuildPalette(Mode mode, float opacity = 0.96f) noexcept {
  Palette p;
  p.mode = mode;
  p.opacity = std::clamp(opacity, 0.72f, 1.0f);

  if (mode == Mode::Light) {
    // Frosted Silver Industrial Glass (Light)
    p.windowBg       = {0.935f, 0.945f, 0.960f, 1.00f};
    p.headerBg       = {0.895f, 0.910f, 0.932f, 1.00f};
    p.sidebarBg      = {0.905f, 0.918f, 0.938f, 0.96f};
    p.cardBg         = {0.985f, 0.988f, 0.994f, 0.96f};
    p.cardBgHover    = {0.955f, 0.965f, 0.980f, 0.98f};
    p.cardBgActive   = {0.920f, 0.942f, 0.972f, 1.00f};
    p.frameBg        = {0.865f, 0.882f, 0.908f, 0.88f};
    p.frameBgHover   = {0.825f, 0.848f, 0.882f, 0.95f};
    p.frameBgActive  = {0.790f, 0.820f, 0.865f, 1.00f};
    p.popupBg        = {0.975f, 0.980f, 0.990f, 0.98f};
    p.separator      = {0.750f, 0.780f, 0.820f, 0.65f};
    p.border         = {0.710f, 0.745f, 0.795f, 0.78f};
    p.borderSubtle   = {0.780f, 0.805f, 0.845f, 0.55f};

    p.textPrimary    = {0.095f, 0.115f, 0.145f, 1.00f};
    p.textSecondary  = {0.260f, 0.300f, 0.355f, 1.00f};
    p.textMuted      = {0.420f, 0.460f, 0.520f, 1.00f};

    p.accent         = {0.800f, 0.545f, 0.080f, 1.00f}; // Endfield industrial amber (high contrast on light)
    p.accentHover    = {0.875f, 0.610f, 0.110f, 1.00f};
    p.accentActive   = {0.700f, 0.460f, 0.055f, 1.00f};
    p.accentSoft     = {0.850f, 0.620f, 0.140f, 0.18f};
    p.accentText     = {1.000f, 1.000f, 1.000f, 1.00f};
    p.cyan           = {0.070f, 0.490f, 0.720f, 1.00f};
    p.cyanSoft       = {0.080f, 0.520f, 0.760f, 0.14f};

    p.good           = {0.085f, 0.585f, 0.365f, 1.00f};
    p.goodSoft       = {0.100f, 0.620f, 0.390f, 0.14f};
    p.warn           = {0.810f, 0.490f, 0.060f, 1.00f};
    p.warnSoft       = {0.880f, 0.580f, 0.100f, 0.16f};
    p.danger         = {0.790f, 0.195f, 0.215f, 1.00f};
    p.dangerSoft     = {0.840f, 0.220f, 0.240f, 0.15f};

    p.btnBg          = {0.845f, 0.868f, 0.900f, 0.92f};
    p.btnHover       = {0.785f, 0.818f, 0.865f, 1.00f};
    p.btnActive      = {0.720f, 0.765f, 0.825f, 1.00f};
    p.btnDangerBg    = {0.820f, 0.250f, 0.260f, 0.92f};
    p.btnDangerHover = {0.890f, 0.290f, 0.300f, 1.00f};

    p.graphBg        = {0.915f, 0.930f, 0.950f, 0.96f};
    p.graphGrid      = {0.720f, 0.760f, 0.810f, 0.45f};
    p.graphFrameLine = {0.070f, 0.490f, 0.740f, 0.96f};
    p.graphFrameFill = {0.070f, 0.520f, 0.780f, 0.18f};
    p.graphEffLine   = {0.840f, 0.520f, 0.040f, 0.98f};
    p.graphEffFill   = {0.880f, 0.580f, 0.080f, 0.34f};
    p.graphRef60     = {0.100f, 0.580f, 0.360f, 0.55f};
    p.graphRef120    = {0.420f, 0.480f, 0.560f, 0.40f};
  } else {
    // Obsidian Frosted Dark Glass (Default, SPF-inspired with Endfield accent)
    p.windowBg       = {0.068f, 0.076f, 0.095f, 1.00f};
    p.headerBg       = {0.050f, 0.058f, 0.074f, 1.00f};
    p.sidebarBg      = {0.056f, 0.064f, 0.082f, 0.96f};
    p.cardBg         = {0.098f, 0.110f, 0.136f, 0.94f};
    p.cardBgHover    = {0.125f, 0.142f, 0.176f, 0.96f};
    p.cardBgActive   = {0.155f, 0.176f, 0.218f, 1.00f};
    p.frameBg        = {0.125f, 0.142f, 0.178f, 0.86f};
    p.frameBgHover   = {0.165f, 0.190f, 0.238f, 0.94f};
    p.frameBgActive  = {0.205f, 0.238f, 0.296f, 1.00f};
    p.popupBg        = {0.082f, 0.092f, 0.116f, 0.98f};
    p.separator      = {0.220f, 0.255f, 0.315f, 0.52f};
    p.border         = {0.250f, 0.290f, 0.360f, 0.56f};
    p.borderSubtle   = {0.200f, 0.235f, 0.295f, 0.36f};

    p.textPrimary    = {0.935f, 0.950f, 0.975f, 1.00f};
    p.textSecondary  = {0.725f, 0.768f, 0.835f, 1.00f};
    p.textMuted      = {0.520f, 0.568f, 0.642f, 1.00f};

    p.accent         = {0.910f, 0.695f, 0.245f, 1.00f}; // Endfield industrial amber-gold
    p.accentHover    = {0.965f, 0.760f, 0.320f, 1.00f};
    p.accentActive   = {0.800f, 0.590f, 0.180f, 1.00f};
    p.accentSoft     = {0.910f, 0.695f, 0.245f, 0.20f};
    p.accentText     = {0.060f, 0.068f, 0.085f, 1.00f};
    p.cyan           = {0.310f, 0.745f, 0.945f, 1.00f};
    p.cyanSoft       = {0.260f, 0.680f, 0.900f, 0.18f};

    p.good           = {0.220f, 0.820f, 0.565f, 1.00f};
    p.goodSoft       = {0.160f, 0.680f, 0.455f, 0.20f};
    p.warn           = {0.960f, 0.715f, 0.235f, 1.00f};
    p.warnSoft       = {0.920f, 0.650f, 0.180f, 0.20f};
    p.danger         = {0.945f, 0.375f, 0.390f, 1.00f};
    p.dangerSoft     = {0.880f, 0.280f, 0.300f, 0.22f};

    p.btnBg          = {0.155f, 0.180f, 0.228f, 0.92f};
    p.btnHover       = {0.215f, 0.252f, 0.318f, 1.00f};
    p.btnActive      = {0.265f, 0.312f, 0.390f, 1.00f};
    p.btnDangerBg    = {0.650f, 0.210f, 0.230f, 0.92f};
    p.btnDangerHover = {0.790f, 0.265f, 0.285f, 1.00f};

    p.graphBg        = {0.048f, 0.055f, 0.070f, 0.96f};
    p.graphGrid      = {0.220f, 0.260f, 0.330f, 0.34f};
    p.graphFrameLine = {0.330f, 0.765f, 0.965f, 0.96f};
    p.graphFrameFill = {0.260f, 0.670f, 0.920f, 0.20f};
    p.graphEffLine   = {0.955f, 0.720f, 0.245f, 0.98f};
    p.graphEffFill   = {0.955f, 0.720f, 0.245f, 0.38f};
    p.graphRef60     = {0.240f, 0.800f, 0.560f, 0.48f};
    p.graphRef120    = {0.550f, 0.620f, 0.720f, 0.32f};
  }

  // Perceptually distinct bucket palette (legible on both dark & light)
  p.bucketColors = {
    ImVec4(0.54f, 0.60f, 0.72f, 1.0f), // 0 Reload / Scene (slate)
    ImVec4(0.32f, 0.76f, 0.94f, 1.0f), // 1 Input / 3D Interact (cyan)
    ImVec4(0.62f, 0.48f, 0.95f, 1.0f), // 2 Animation / Rig (violet)
    ImVec4(0.24f, 0.78f, 0.56f, 1.0f), // 3 Shapes / Parts (emerald)
    ImVec4(0.95f, 0.66f, 0.22f, 1.0f), // 4 Cloth / Physics (amber)
    ImVec4(0.92f, 0.44f, 0.62f, 1.0f), // 5 Surface / Material (rose)
    ImVec4(0.28f, 0.64f, 0.92f, 1.0f), // 6 Stage / Audio (azure)
    ImVec4(0.94f, 0.36f, 0.36f, 1.0f), // 7 Demand Load IO (crimson)
    ImVec4(0.68f, 0.79f, 0.24f, 1.0f), // 8 LOD0 (lime)
  };
  return p;
}

inline void ApplyImGuiStyle(const Palette& p, float fontSize) noexcept {
  auto& s = ImGui::GetStyle();
  if (p.mode == Mode::Light) ImGui::StyleColorsLight(&s);
  else ImGui::StyleColorsDark(&s);

  const float clamped = std::clamp(std::round(fontSize * 2.f) * 0.5f, 12.f, 28.f);
  const float k = clamped / 17.f;

  s.FontSizeBase = clamped;
  s.WindowPadding = {std::round(14.f * k), std::round(12.f * k)};
  s.FramePadding  = {std::round(9.f * k), std::round(5.f * k)};
  s.ItemSpacing   = {std::round(8.f * k), std::round(7.f * k)};
  s.ItemInnerSpacing = {std::round(6.f * k), std::round(4.f * k)};
  s.CellPadding   = {std::round(6.f * k), std::round(5.f * k)};
  s.ScrollbarSize = std::max(9.f, std::round(11.f * k));
  s.GrabMinSize   = std::max(8.f, std::round(10.f * k));

  s.WindowBorderSize = 0.f;
  s.ChildBorderSize  = 1.f;
  s.PopupBorderSize  = 1.f;
  s.FrameBorderSize  = 0.f;
  s.TabBorderSize    = 0.f;

  s.WindowRounding    = 0.f;
  s.ChildRounding     = 9.f;
  s.FrameRounding     = 6.f;
  s.PopupRounding     = 8.f;
  s.ScrollbarRounding = 6.f;
  s.GrabRounding      = 5.f;
  s.TabRounding       = 6.f;

  auto& c = s.Colors;
  c[ImGuiCol_Text]                 = p.textPrimary;
  c[ImGuiCol_TextDisabled]         = p.textMuted;
  c[ImGuiCol_WindowBg]             = p.windowBg;
  c[ImGuiCol_ChildBg]              = {0, 0, 0, 0};
  c[ImGuiCol_PopupBg]              = p.popupBg;
  c[ImGuiCol_Border]               = p.border;
  c[ImGuiCol_BorderShadow]         = {0, 0, 0, 0};
  c[ImGuiCol_FrameBg]              = p.frameBg;
  c[ImGuiCol_FrameBgHovered]       = p.frameBgHover;
  c[ImGuiCol_FrameBgActive]        = p.frameBgActive;
  c[ImGuiCol_TitleBg]              = p.headerBg;
  c[ImGuiCol_TitleBgActive]        = p.headerBg;
  c[ImGuiCol_TitleBgCollapsed]     = p.headerBg;
  c[ImGuiCol_ScrollbarBg]          = WithAlpha(p.headerBg, 0.35f);
  c[ImGuiCol_ScrollbarGrab]        = WithAlpha(p.textMuted, 0.45f);
  c[ImGuiCol_ScrollbarGrabHovered] = WithAlpha(p.textSecondary, 0.70f);
  c[ImGuiCol_ScrollbarGrabActive]  = p.accent;
  c[ImGuiCol_CheckMark]            = p.accent;
  c[ImGuiCol_SliderGrab]           = p.accent;
  c[ImGuiCol_SliderGrabActive]     = p.accentHover;
  c[ImGuiCol_Button]               = p.btnBg;
  c[ImGuiCol_ButtonHovered]        = p.btnHover;
  c[ImGuiCol_ButtonActive]         = p.btnActive;
  c[ImGuiCol_Header]               = p.cardBg;
  c[ImGuiCol_HeaderHovered]        = p.cardBgHover;
  c[ImGuiCol_HeaderActive]         = p.cardBgActive;
  c[ImGuiCol_Separator]            = p.separator;
  c[ImGuiCol_SeparatorHovered]     = p.accent;
  c[ImGuiCol_SeparatorActive]      = p.accentHover;
  c[ImGuiCol_ResizeGrip]           = WithAlpha(p.textMuted, 0.30f);
  c[ImGuiCol_ResizeGripHovered]    = p.accent;
  c[ImGuiCol_ResizeGripActive]     = p.accentHover;
  c[ImGuiCol_Tab]                  = WithAlpha(p.btnBg, 0.72f);
  c[ImGuiCol_TabHovered]           = p.btnHover;
  c[ImGuiCol_TabSelected]          = p.mode == Mode::Light
      ? ImVec4(0.97f, 0.87f, 0.68f, 1.0f)
      : ImVec4(0.24f, 0.21f, 0.14f, 1.0f);
  c[ImGuiCol_TabSelectedOverline]  = p.accent;
  c[ImGuiCol_TabDimmed]            = WithAlpha(p.btnBg, 0.50f);
  c[ImGuiCol_TabDimmedSelected]    = p.cardBgActive;
  c[ImGuiCol_TableHeaderBg]        = p.headerBg;
  c[ImGuiCol_TableBorderStrong]    = p.border;
  c[ImGuiCol_TableBorderLight]     = p.borderSubtle;
  c[ImGuiCol_TableRowBg]           = {0, 0, 0, 0};
  c[ImGuiCol_TableRowBgAlt]        = WithAlpha(p.cardBg, 0.45f);
  c[ImGuiCol_TextSelectedBg]       = p.accentSoft;
  c[ImGuiCol_NavCursor]            = p.accent;
}

}  // namespace EiemPanelTheme
