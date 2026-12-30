#pragma once
#include "../deps/imgui/imgui.h"
#include "eiem_panel_theme.h"
#include "eiem_perf_types.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

// Reusable SPF-inspired glass UI widgets & vector telemetry charts.
namespace EiemPanelWidgets {

using EiemPanelTheme::Palette;
using EiemPanelTheme::WithAlpha;

inline ImU32 U32(const ImVec4& c) noexcept {
  return ImGui::GetColorU32(c);
}

inline void ShowWrappedTooltip(const char* text, float maxWidth = 380.f) {
  if (!text || !*text) return;
  ImGui::BeginTooltip();
  ImGui::PushTextWrapPos(std::max(180.f, maxWidth));
  ImGui::TextUnformatted(text);
  ImGui::PopTextWrapPos();
  ImGui::EndTooltip();
}

inline void DrawPillBadge(const char* text, const ImVec4& bg, const ImVec4& fg, float rounding = 10.f) {
  if (!text || !*text) return;
  const char* textEnd = ImGui::FindRenderedTextEnd(text);
  const ImVec2 ts = ImGui::CalcTextSize(text, textEnd, false);
  const float padX = 7.f, padY = 2.f;
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const ImVec2 sz(ts.x + padX * 2.f, ts.y + padY * 2.f);
  auto* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(pos, {pos.x + sz.x, pos.y + sz.y}, U32(bg), rounding);
  dl->AddRect(pos, {pos.x + sz.x, pos.y + sz.y}, U32(WithAlpha(fg, 0.35f)), rounding, 0, 1.f);
  dl->AddText({pos.x + padX, pos.y + padY}, U32(fg), text, textEnd);
  ImGui::Dummy(sz);
}

inline bool DrawAccentButton(const char* label, const Palette& p, bool primary = true, const ImVec2& size = {0, 0}) {
  if (primary) {
    ImGui::PushStyleColor(ImGuiCol_Button, p.accent);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, p.accentHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.accentActive);
    ImGui::PushStyleColor(ImGuiCol_Text, p.accentText);
  } else {
    ImGui::PushStyleColor(ImGuiCol_Button, p.btnBg);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, p.btnHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.btnActive);
    ImGui::PushStyleColor(ImGuiCol_Text, p.textPrimary);
  }
  const bool clicked = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return clicked;
}

inline bool DrawDangerButton(const char* label, const Palette& p, const ImVec2& size = {0, 0}) {
  ImGui::PushStyleColor(ImGuiCol_Button, p.btnDangerBg);
  ImGui::PushStyleColor(ImGuiCol_ButtonHovered, p.btnDangerHover);
  ImGui::PushStyleColor(ImGuiCol_ButtonActive, WithAlpha(p.btnDangerBg, 1.f));
  ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 1.f, 1.f, 1.f));
  const bool clicked = ImGui::Button(label, size);
  ImGui::PopStyleColor(4);
  return clicked;
}

inline bool DrawNavPill(const char* label, bool selected, const Palette& p, const ImVec2& size = {0, 0}) {
  ImGui::PushStyleVar(ImGuiStyleVar_FrameRounding, 7.f);
  if (selected) {
    ImGui::PushStyleColor(ImGuiCol_Button, p.accentSoft);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, WithAlpha(p.accent, 0.28f));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, WithAlpha(p.accent, 0.36f));
    ImGui::PushStyleColor(ImGuiCol_Text, p.accent);
  } else {
    ImGui::PushStyleColor(ImGuiCol_Button, WithAlpha(p.cardBg, 0.72f));
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, p.cardBgHover);
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, p.cardBgActive);
    ImGui::PushStyleColor(ImGuiCol_Text, p.textSecondary);
  }
  const bool clicked = ImGui::Button(label, size);
  if (selected) {
    const ImVec2 a = ImGui::GetItemRectMin();
    const ImVec2 b = ImGui::GetItemRectMax();
    ImGui::GetWindowDrawList()->AddRect(a, b, U32(WithAlpha(p.accent, 0.65f)), 7.f, 0, 1.25f);
  }
  ImGui::PopStyleColor(4);
  ImGui::PopStyleVar();
  return clicked;
}

// Big KPI metric card (e.g. FPS, EFF CPU ms, VRAM, Hitch Count)
inline void DrawMetricCard(const char* id, const char* title, const char* valueText,
                           const char* subText, const ImVec4& accentColor,
                           const Palette& p, float width, float height = 74.f,
                           const char* tooltip = nullptr) {
  ImGui::PushID(id);
  const float fs = std::max(12.f, ImGui::GetFontSize());
  const float titleFs = fs * 0.82f;
  const float valueFs = fs * 1.24f;
  const float subFs   = fs * 0.78f;
  const float cardH   = std::max(height, titleFs + valueFs + subFs + 24.f);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const ImVec2 sz(std::max(96.f, width), cardH);
  ImGui::InvisibleButton("##kpi_card", sz);
  const bool hovered = ImGui::IsItemHovered();
  auto* dl = ImGui::GetWindowDrawList();

  dl->AddRectFilled(pos, {pos.x + sz.x, pos.y + sz.y}, U32(hovered ? p.cardBgHover : p.cardBg), 9.f);
  dl->AddRect(pos, {pos.x + sz.x, pos.y + sz.y}, U32(hovered ? WithAlpha(accentColor, 0.55f) : p.borderSubtle), 9.f, 0, 1.f);
  // Left accent bar
  dl->AddRectFilled({pos.x + 2.f, pos.y + 10.f}, {pos.x + 5.5f, pos.y + sz.y - 10.f}, U32(accentColor), 2.f);

  const float tx = pos.x + 13.f;
  const float clipRight = pos.x + sz.x - 8.f;
  const float yTitle = pos.y + 7.f;
  const float yValue = yTitle + titleFs + 3.f;
  const float ySub   = sz.y > (yValue - pos.y + valueFs + subFs + 6.f)
      ? (pos.y + sz.y - subFs - 7.f)
      : (yValue + valueFs + 2.f);
  dl->PushClipRect({tx, pos.y + 4.f}, {clipRight, pos.y + sz.y - 4.f}, true);
  dl->AddText(ImGui::GetFont(), titleFs, {tx, yTitle}, U32(p.textMuted), title);
  dl->AddText(ImGui::GetFont(), valueFs, {tx, yValue}, U32(accentColor), valueText);
  if (subText && *subText) {
    dl->AddText(ImGui::GetFont(), subFs, {tx, ySub}, U32(p.textSecondary), subText);
  }
  dl->PopClipRect();

  if (hovered && tooltip && *tooltip) ShowWrappedTooltip(tooltip);
  ImGui::PopID();
}

// Dual-layer real-time frametime + EFF CPU curve with 60/120 FPS lines, red hitch pins, and hover scrubbing.
inline void DrawDualFrametimeGraph(const char* id, const EiemPerf::PerfSnapshot& snap,
                                   bool zoom50Ms, const Palette& p, bool english, float height = 136.f) {
  ImGui::PushID(id);
  const float availW = std::max(160.f, ImGui::GetContentRegionAvail().x);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const ImVec2 sz(availW, height);
  ImGui::InvisibleButton("##ft_canvas", sz);
  const bool hovered = ImGui::IsItemHovered();
  auto* dl = ImGui::GetWindowDrawList();

  dl->AddRectFilled(pos, {pos.x + sz.x, pos.y + sz.y}, U32(p.graphBg), 8.f);
  dl->AddRect(pos, {pos.x + sz.x, pos.y + sz.y}, U32(p.borderSubtle), 8.f, 0, 1.f);

  const float padL = 38.f, padR = 8.f, padT = 10.f, padB = 18.f;
  const float x0 = pos.x + padL, y0 = pos.y + padT;
  const float w = std::max(40.f, sz.x - padL - padR);
  const float h = std::max(40.f, sz.y - padT - padB);
  const float yBottom = y0 + h;

  const uint32_t count = std::min<uint32_t>(snap.historyCount, uint32_t(EiemPerf::kHistoryCapacity));
  float maxScaleMs = zoom50Ms ? 50.f : 34.f;
  if (!zoom50Ms && count > 0) {
    float peak = 25.f;
    for (uint32_t i = 0; i < count; ++i) {
      peak = std::max(peak, snap.historyFrameMs[i]);
    }
    maxScaleMs = std::clamp(std::ceil(peak / 10.f) * 10.f, 34.f, 150.f);
  }

  auto yForMs = [&](float ms) noexcept {
    const float norm = std::clamp(ms / maxScaleMs, 0.f, 1.f);
    return yBottom - norm * h;
  };

  // Reference lines: 120 FPS (8.33ms), 60 FPS (16.67ms), 30 FPS (33.33ms)
  struct RefLine { float ms; const char* lbl; ImVec4 col; };
  const RefLine refs[] = {
    {8.33f,  "8ms",  p.graphRef120},
    {16.67f, "16ms", p.graphRef60},
    {33.33f, "33ms", WithAlpha(p.warn, 0.48f)},
  };
  const float smallFont = ImGui::GetFontSize() * 0.74f;
  for (const auto& r : refs) {
    if (r.ms > maxScaleMs * 0.96f) continue;
    const float ry = yForMs(r.ms);
    dl->AddLine({x0, ry}, {x0 + w, ry}, U32(r.col), 1.f);
    dl->AddText(ImGui::GetFont(), smallFont, {pos.x + 5.f, ry - smallFont * 0.55f}, U32(p.textMuted), r.lbl);
  }
  char topLbl[24];
  std::snprintf(topLbl, sizeof(topLbl), "%.0fms", maxScaleMs);
  dl->AddText(ImGui::GetFont(), smallFont, {pos.x + 4.f, y0 - 2.f}, U32(p.textMuted), topLbl);

  if (count >= 2) {
    const uint32_t startIdx = (snap.historyWriteIdx + uint32_t(EiemPerf::kHistoryCapacity) - count)
                            % uint32_t(EiemPerf::kHistoryCapacity);
    const float dx = w / float(EiemPerf::kHistoryCapacity - 1);
    const float xOffset = x0 + (float(EiemPerf::kHistoryCapacity - count)) * dx;

    dl->PushClipRect({x0, y0}, {x0 + w, yBottom + 1.f}, true);
    const ImU32 frameLineCol = U32(p.graphFrameLine);
    const ImU32 frameFillCol = U32(p.graphFrameFill);
    const ImU32 effLineCol   = U32(p.graphEffLine);
    const ImU32 effFillCol   = U32(p.graphEffFill);
    const ImU32 hitchCol     = U32(p.danger);

    ImVec2 prevF{}, prevE{};
    for (uint32_t i = 0; i < count; ++i) {
      const uint32_t idx = (startIdx + i) % uint32_t(EiemPerf::kHistoryCapacity);
      const float x = xOffset + float(i) * dx;
      const float yf = yForMs(snap.historyFrameMs[idx]);
      const float ye = yForMs(snap.historyEffMs[idx]);
      const ImVec2 curF(x, yf), curE(x, ye);
      if (i > 0) {
        dl->AddQuadFilled(prevF, curF, {curF.x, yBottom}, {prevF.x, yBottom}, frameFillCol);
        dl->AddLine(prevF, curF, frameLineCol, 1.5f);
        dl->AddQuadFilled(prevE, curE, {curE.x, yBottom}, {prevE.x, yBottom}, effFillCol);
        dl->AddLine(prevE, curE, effLineCol, 1.4f);
      }
      if (snap.historyHitch[idx]) {
        dl->AddLine({x, y0}, {x, yBottom}, U32(WithAlpha(p.danger, 0.35f)), 1.2f);
        dl->AddCircleFilled({x, std::max(y0 + 3.f, yf)}, 2.8f, hitchCol);
      }
      prevF = curF;
      prevE = curE;
    }
    dl->PopClipRect();

    // Hover crosshair & exact sample tooltip
    if (hovered) {
      const float mx = ImGui::GetIO().MousePos.x;
      if (mx >= xOffset && mx <= x0 + w) {
        const uint32_t rel = std::min<uint32_t>(count - 1, uint32_t(std::round((mx - xOffset) / dx)));
        const uint32_t idx = (startIdx + rel) % uint32_t(EiemPerf::kHistoryCapacity);
        const float sx = xOffset + float(rel) * dx;
        const float fMs = snap.historyFrameMs[idx];
        const float eMs = snap.historyEffMs[idx];
        const float gMs = std::max(0.f, fMs - eMs);
        dl->AddLine({sx, y0}, {sx, yBottom}, U32(WithAlpha(p.textPrimary, 0.45f)), 1.f);
        dl->AddCircleFilled({sx, yForMs(fMs)}, 3.5f, frameLineCol);
        dl->AddCircleFilled({sx, yForMs(eMs)}, 3.0f, effLineCol);
        ImGui::BeginTooltip();
        ImGui::Text(english ? "Total Frame: %.2f ms (%.0f FPS)" : u8"总帧时间: %.2f ms (%.0f FPS)",
                    fMs, fMs > 0.1f ? 1000.f / fMs : 0.f);
        ImGui::TextColored(p.graphEffLine, english ? "EFF CPU:     %.3f ms" : u8"EFF CPU:     %.3f ms", eMs);
        ImGui::TextColored(p.textSecondary, english ? "Game / GPU:  %.2f ms" : u8"游戏 / GPU:  %.2f ms", gMs);
        if (snap.historyHitch[idx]) {
          ImGui::TextColored(p.danger, "%s", english ? "[!] Hitch Spike" : u8"[!] 检测到掉帧卡顿尖峰");
        }
        ImGui::EndTooltip();
      }
    }
  } else {
    const char* waiting = english ? "Collecting frame samples..." : u8"正在采集帧时间曲线...";
    const ImVec2 ts = ImGui::CalcTextSize(waiting);
    dl->AddText({x0 + (w - ts.x) * 0.5f, y0 + (h - ts.y) * 0.5f}, U32(p.textMuted), waiting);
  }

  // Compact bottom legend
  const float ly = yBottom + 3.f;
  dl->AddRectFilled({x0, ly + 3.f}, {x0 + 10.f, ly + 8.f}, U32(p.graphFrameLine), 1.5f);
  const char* l1 = english ? "Total Frame (ms)" : u8"总帧时 (ms)";
  dl->AddText(ImGui::GetFont(), smallFont, {x0 + 14.f, ly}, U32(p.textSecondary), l1);
  const float x2 = x0 + 14.f + ImGui::CalcTextSize(l1).x * 0.85f + 16.f;
  dl->AddRectFilled({x2, ly + 3.f}, {x2 + 10.f, ly + 8.f}, U32(p.graphEffLine), 1.5f);
  const char* l2 = english ? "EFF CPU (ms)" : u8"EFF CPU (ms)";
  dl->AddText(ImGui::GetFont(), smallFont, {x2 + 14.f, ly}, U32(p.textSecondary), l2);
  const float x3 = x2 + 14.f + ImGui::CalcTextSize(l2).x * 0.85f + 16.f;
  if (x3 + 60.f < x0 + w) {
    dl->AddCircleFilled({x3 + 4.f, ly + 5.5f}, 3.f, U32(p.danger));
    dl->AddText(ImGui::GetFont(), smallFont, {x3 + 11.f, ly}, U32(p.textSecondary),
                english ? "Hitch" : u8"卡顿尖峰");
  }

  ImGui::PopID();
}

// 8-subsystem stacked horizontal breakdown bar + compact 2-column legend.
inline void DrawStackedBucketBar(const char* id, const std::array<float, EiemPerf::kBucketCount>& valuesMs,
                                 const Palette& p, bool english) {
  ImGui::PushID(id);
  float total = 0.f;
  for (float v : valuesMs) total += std::max(0.f, v);

  const float availW = std::max(140.f, ImGui::GetContentRegionAvail().x);
  const float barH = 16.f;
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  ImGui::InvisibleButton("##bucket_bar", {availW, barH});
  auto* dl = ImGui::GetWindowDrawList();
  dl->AddRectFilled(pos, {pos.x + availW, pos.y + barH}, U32(p.graphBg), 6.f);

  if (total > 1e-4f) {
    float curX = pos.x;
    for (size_t i = 0; i < EiemPerf::kBucketCount; ++i) {
      const float v = std::max(0.f, valuesMs[i]);
      if (v <= 1e-5f) continue;
      const float segW = std::max(2.f, availW * (v / total));
      const float nextX = std::min(pos.x + availW, curX + segW);
      if (nextX > curX + 0.5f) {
        dl->AddRectFilled({curX, pos.y + 1.f}, {nextX, pos.y + barH - 1.f}, U32(p.bucketColors[i]),
                          (curX == pos.x || nextX >= pos.x + availW - 1.f) ? 5.f : 0.f);
      }
      curX = nextX;
    }
  }
  dl->AddRect(pos, {pos.x + availW, pos.y + barH}, U32(p.borderSubtle), 6.f, 0, 1.f);

  // Compact multi-column legend sorted by value descending
  std::array<size_t, EiemPerf::kBucketCount> order{};
  for (size_t i = 0; i < order.size(); ++i) order[i] = i;
  std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
    return valuesMs[a] > valuesMs[b];
  });
  const int cols = availW >= 460.f ? 4 : 2;
  if (ImGui::BeginTable("##bucket_legend", cols, ImGuiTableFlags_SizingStretchSame)) {
    for (size_t idx : order) {
      ImGui::TableNextColumn();
      const ImVec2 cp = ImGui::GetCursorScreenPos();
      const float fh = ImGui::GetTextLineHeight();
      dl->AddRectFilled({cp.x, cp.y + fh * 0.25f}, {cp.x + 8.f, cp.y + fh * 0.78f},
                        U32(p.bucketColors[idx]), 2.f);
      ImGui::SetCursorPosX(ImGui::GetCursorPosX() + 12.f);
      const float v = valuesMs[idx];
      const float pct = total > 1e-4f ? (v * 100.f / total) : 0.f;
      char rowBuf[96];
      std::snprintf(rowBuf, sizeof(rowBuf), "%s  %.2fms (%.0f%%)",
                    EiemPerf::BucketName(static_cast<EiemPerf::Bucket>(idx), english), v, pct);
      ImGui::TextColored(v >= 0.5f ? p.textPrimary : p.textSecondary, "%s", rowBuf);
    }
    ImGui::EndTable();
  }
  ImGui::PopID();
}

// Horizontal rank bar (Spark / Dubs Performance Analyzer style)
inline bool DrawRankBarRow(const char* id, const char* title, const char* rightMetric,
                           float fillFrac, const ImVec4& barColor,
                           const char* badgeText, const ImVec4& badgeColor,
                           const Palette& p, float height = 28.f) {
  ImGui::PushID(id);
  height = std::max(height, ImGui::GetTextLineHeight() + 12.f);
  const float availW = std::max(140.f, ImGui::GetContentRegionAvail().x);
  const ImVec2 pos = ImGui::GetCursorScreenPos();
  const bool clicked = ImGui::InvisibleButton("##rank_row", {availW, height});
  const bool hovered = ImGui::IsItemHovered();
  auto* dl = ImGui::GetWindowDrawList();

  dl->AddRectFilled(pos, {pos.x + availW, pos.y + height}, U32(hovered ? p.cardBgHover : p.cardBg), 6.f);
  const float fw = availW * std::clamp(fillFrac, 0.f, 1.f);
  if (fw > 2.f) {
    dl->AddRectFilled(pos, {pos.x + fw, pos.y + height}, U32(WithAlpha(barColor, p.mode == EiemPanelTheme::Mode::Light ? 0.20f : 0.24f)), 6.f);
    dl->AddRectFilled({pos.x, pos.y + height - 2.5f}, {pos.x + fw, pos.y + height}, U32(barColor), 2.f);
  }
  dl->AddRect(pos, {pos.x + availW, pos.y + height}, U32(hovered ? WithAlpha(barColor, 0.60f) : p.borderSubtle), 6.f, 0, 1.f);

  const float ty = pos.y + (height - ImGui::GetTextLineHeight()) * 0.5f;
  const ImVec2 rSize = ImGui::CalcTextSize(rightMetric, nullptr, true);
  float rightEdge = pos.x + availW - 10.f;
  dl->AddText({rightEdge - rSize.x, ty}, U32(p.textPrimary), rightMetric);
  rightEdge -= rSize.x + 8.f;

  if (badgeText && *badgeText) {
    const float bf = ImGui::GetFontSize() * 0.78f;
    const ImVec2 bSize = ImGui::GetFont()->CalcTextSizeA(bf, FLT_MAX, 0.f, badgeText);
    const float bw = bSize.x + 10.f, bh = bSize.y + 4.f;
    const float bx = rightEdge - bw, by = pos.y + (height - bh) * 0.5f;
    if (bx > pos.x + 80.f) {
      dl->AddRectFilled({bx, by}, {bx + bw, by + bh}, U32(WithAlpha(badgeColor, 0.22f)), 5.f);
      dl->AddRect({bx, by}, {bx + bw, by + bh}, U32(WithAlpha(badgeColor, 0.55f)), 5.f, 0, 1.f);
      dl->AddText(ImGui::GetFont(), bf, {bx + 5.f, by + 2.f}, U32(badgeColor), badgeText);
      rightEdge = bx - 8.f;
    }
  }

  dl->PushClipRect({pos.x + 10.f, pos.y}, {std::max(pos.x + 12.f, rightEdge), pos.y + height}, true);
  dl->AddText({pos.x + 10.f, ty}, U32(p.textPrimary), title);
  dl->PopClipRect();

  ImGui::PopID();
  return clicked;
}

}  // namespace EiemPanelWidgets
