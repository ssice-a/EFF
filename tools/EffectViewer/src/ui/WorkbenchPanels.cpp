#include "ui/WorkbenchApp.h"
#include "ui/UiPlatform.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include <glm/gtc/type_ptr.hpp>
#include <imgui.h>
#include <implot.h>

#include "core/PackageSaver.h"
#include "core/SkillTimeline.h"

namespace fs = std::filesystem;

namespace ev {
namespace {

std::string toLowerCopy(std::string s) {
    for (char& ch : s) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    return s;
}

bool containsCaseInsensitive(const std::string& hay, const std::string& needle) {
    if (needle.empty()) return true;
    return toLowerCopy(hay).find(toLowerCopy(needle)) != std::string::npos;
}

const char* renderModeChinese(int mode) {
    switch (mode) {
        case 0: return "公告板 (Billboard)";
        case 1: return "速度拉伸公告板 (Stretched)";
        case 2: return "水平公告板 (Horizontal)";
        case 3: return "垂直公告板 (Vertical)";
        case 4: return "3D 网格粒子 (Mesh)";
        case 5: return "不渲染 (None)";
        default: return "未知模式";
    }
}

const char* curveLabelChinese(int idx) {
    switch (idx) {
        case 0: return "生命周期缩放曲线 (Size Over Lifetime)";
        case 1: return "生命周期旋转曲线 (Rotation Over Lifetime)";
        case 2: return "粒子初始大小曲线 (Start Size)";
        case 3: return "粒子存活寿命曲线 (Start Lifetime)";
        case 4: return "粒子初始速度曲线 (Start Speed)";
        case 5: return "每秒发射速率曲线 (Rate Over Time)";
        case 6: return "拖尾沿轨迹宽度 (Trail Width)";
        default: return "未知曲线";
    }
}

void drawTimelineBarItem(const char* label,
                         float t0,
                         float t1,
                         float maxT,
                         float availW,
                         ImU32 col,
                         bool* outClicked = nullptr) {
    const ImVec2 p0 = ImGui::GetCursorScreenPos();
    const float h = 18.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(p0, ImVec2(p0.x + availW, p0.y + h), IM_COL32(28, 31, 38, 220), 2.0f);

    const float u0 = std::clamp(t0 / std::max(0.01f, maxT), 0.0f, 1.0f);
    const float u1 = std::clamp(std::max(t0 + 0.015f, t1) / std::max(0.01f, maxT), 0.0f, 1.0f);
    const float x0 = p0.x + u0 * availW;
    const float x1 = std::max(x0 + 4.0f, p0.x + u1 * availW);
    dl->AddRectFilled(ImVec2(x0, p0.y + 2.0f), ImVec2(x1, p0.y + h - 2.0f), col, 2.0f);
    dl->AddText(ImVec2(p0.x + 6.0f, p0.y + 1.0f), IM_COL32(238, 242, 248, 255), label);

    ImGui::SetCursorScreenPos(p0);
    ImGui::PushID(label);
    const bool clicked = ImGui::InvisibleButton("##tlbar", ImVec2(availW, h));
    ImGui::PopID();
    if (outClicked) *outClicked = clicked;
}

} // namespace

bool WorkbenchApp::drawCurveEditor(const char* label, MinMaxCurve& curve, float defaultMinY, float defaultMaxY) {
    bool changed = false;
    ImGui::PushID(label);
    const char* states[] = {"固定常量 (Constant)", "单曲线 (Curve)", "双曲线范围 (TwoCurves)", "双常量随机 (TwoConstants)"};
    int mode = std::clamp(curve.minMaxState, 0, 3);
    if (ImGui::Combo("曲线模式", &mode, states, 4)) {
        curve.minMaxState = mode;
        if ((mode == 1 || mode == 2) && curve.maxCurve.keys.empty()) {
            curve.maxCurve.keys = {{0.0f, 1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f, 0.0f}};
        }
        changed = true;
    }
    if (curve.minMaxState == 0 || curve.minMaxState == 3) {
        if (ImGui::DragFloat("常量值", &curve.scalar, 0.02f)) changed = true;
        if (curve.minMaxState == 3 && ImGui::DragFloat("最小值下限", &curve.minScalar, 0.02f)) changed = true;
    } else {
        if (ImGui::DragFloat("曲线整体倍率", &curve.scalar, 0.02f)) changed = true;
        if (curve.maxCurve.keys.empty()) {
            curve.maxCurve.keys = {{0.0f, 1.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f, 0.0f}};
            changed = true;
        }
        auto& keys = curve.maxCurve.keys;
        int& selCurveKey = curveKeySelectionMap_[std::to_string(selectedNodeIndex_) + ":" + label];
        selCurveKey = std::clamp(selCurveKey, 0, static_cast<int>(keys.size()) - 1);

        if (ImGui::Button("+ 添加关键帧") && keys.size() < 32) {
            float nt = 0.5f;
            if (keys.size() >= 2) {
                const std::size_t idx = static_cast<std::size_t>(std::min<int>(selCurveKey, static_cast<int>(keys.size()) - 2));
                nt = 0.5f * (keys[idx].time + keys[idx + 1].time);
            }
            const float nv = curve.maxCurve.evaluate(nt);
            keys.push_back({nt, nv, 0.0f, 0.0f});
            std::stable_sort(keys.begin(), keys.end(), [](const CurveKeyframe& a, const CurveKeyframe& b) { return a.time < b.time; });
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("- 删除关键帧") && keys.size() > 1) {
            keys.erase(keys.begin() + selCurveKey);
            selCurveKey = std::clamp(selCurveKey, 0, static_cast<int>(keys.size()) - 1);
            changed = true;
        }

        const float plotH = std::clamp(ImGui::GetContentRegionAvail().y * 0.48f, 145.0f, 280.0f);
        if (ImPlot::BeginPlot("##CurvePlot", ImVec2(-1.0f, plotH), ImPlotFlags_NoLegend | ImPlotFlags_NoMenus)) {
            ImPlot::SetupAxes("生命周期比例 (0~1)", "数值");
            ImPlot::SetupAxisLimits(ImAxis_X1, 0.0, 1.0, ImGuiCond_Once);
            ImPlot::SetupAxisLimits(ImAxis_Y1, defaultMinY, defaultMaxY, ImGuiCond_Once);
            std::array<float, 64> xs{};
            std::array<float, 64> ys{};
            for (std::size_t i = 0; i < xs.size(); ++i) {
                xs[i] = static_cast<float>(i) / static_cast<float>(xs.size() - 1);
                ys[i] = curve.maxCurve.evaluate(xs[i]) * curve.scalar;
            }
            ImPlot::PlotLine(label, xs.data(), ys.data(), static_cast<int>(xs.size()));
            for (int ki = 0; ki < static_cast<int>(keys.size()); ++ki) {
                double px = keys[static_cast<std::size_t>(ki)].time;
                double py = keys[static_cast<std::size_t>(ki)].value * curve.scalar;
                const ImVec4 ptCol = (ki == selCurveKey) ? ImVec4(1.0f, 0.85f, 0.25f, 1.0f) : ImVec4(0.30f, 0.88f, 1.0f, 1.0f);
                if (ImPlot::DragPoint(ki, &px, &py, ptCol, 6.0f)) {
                    selCurveKey = ki;
                    keys[static_cast<std::size_t>(ki)].time = static_cast<float>(std::clamp(px, 0.0, 1.0));
                    const float invScale = (std::abs(curve.scalar) > 1e-4f) ? (1.0f / curve.scalar) : 1.0f;
                    keys[static_cast<std::size_t>(ki)].value = static_cast<float>(py) * invScale;
                    changed = true;
                }
            }
            ImPlot::EndPlot();
        }
        auto& sk = keys[static_cast<std::size_t>(selCurveKey)];
        ImGui::DragFloat("关键帧时间 (0~1)", &sk.time, 0.01f, 0.0f, 1.0f);
        if (ImGui::IsItemEdited()) changed = true;
        ImGui::DragFloat("关键帧数值", &sk.value, 0.02f);
        if (ImGui::IsItemEdited()) changed = true;
        std::stable_sort(keys.begin(), keys.end(), [](const CurveKeyframe& a, const CurveKeyframe& b) { return a.time < b.time; });
    }
    ImGui::PopID();
    if (changed) pendingUndoLabel_ = std::string("修改曲线：") + label;
    return changed;
}

bool WorkbenchApp::drawGradientEditor(const char* label, MinMaxGradient& grad) {
    bool changed = false;
    ImGui::PushID(label);
    const char* gModes[] = {"单一颜色", "颜色渐变 (Gradient)", "双色随机", "双渐变随机", "随机色"};
    int gm = std::clamp(grad.minMaxState, 0, 4);
    if (ImGui::Combo("颜色模式", &gm, gModes, 5)) {
        grad.minMaxState = gm;
        if ((gm == 1 || gm == 3 || gm == 4) && grad.maxGradient.colorKeys.empty()) {
            grad.maxGradient.colorKeys = {{0.0f, glm::vec3(1.0f)}, {1.0f, glm::vec3(1.0f)}};
            grad.maxGradient.alphaKeys = {{0.0f, 1.0f}, {1.0f, 0.0f}};
        }
        changed = true;
    }
    if (grad.minMaxState == 0 || grad.minMaxState == 2) {
        if (ImGui::ColorEdit4("主颜色 / HDR", glm::value_ptr(grad.maxColor), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR)) changed = true;
        if (grad.minMaxState == 2 && ImGui::ColorEdit4("次颜色 / HDR", glm::value_ptr(grad.minColor), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR)) changed = true;
    } else {
        auto& g = grad.maxGradient;
        if (g.colorKeys.empty()) g.colorKeys = {{0.0f, glm::vec3(1.0f)}, {1.0f, glm::vec3(1.0f)}};
        if (g.alphaKeys.empty()) g.alphaKeys = {{0.0f, 1.0f}, {1.0f, 1.0f}};

        const ImVec2 p0 = ImGui::GetCursorScreenPos();
        const float gw = std::max(100.0f, ImGui::GetContentRegionAvail().x - 10.0f);
        const float gh = 22.0f;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        constexpr int kSegs = 32;
        for (int s = 0; s < kSegs; ++s) {
            const float u0 = static_cast<float>(s) / kSegs;
            const float u1 = static_cast<float>(s + 1) / kSegs;
            const glm::vec4 c = glm::clamp(g.evaluate((u0 + u1) * 0.5f), glm::vec4(0.0f), glm::vec4(1.0f));
            const ImU32 col32 = ImGui::ColorConvertFloat4ToU32(ImVec4(c.r, c.g, c.b, std::max(0.15f, c.a)));
            dl->AddRectFilled(ImVec2(p0.x + u0 * gw, p0.y + 8.0f), ImVec2(p0.x + u1 * gw, p0.y + 8.0f + gh), col32);
        }
        dl->AddRect(ImVec2(p0.x, p0.y + 8.0f), ImVec2(p0.x + gw, p0.y + 8.0f + gh), IM_COL32(210, 210, 210, 150));

        const std::string gkKey = std::to_string(selectedNodeIndex_) + ":" + label;
        int& selColorKey = gradColorKeySelectionMap_[gkKey];
        int& selAlphaKey = gradAlphaKeySelectionMap_[gkKey];
        selColorKey = std::clamp(selColorKey, 0, static_cast<int>(g.colorKeys.size()) - 1);
        selAlphaKey = std::clamp(selAlphaKey, 0, static_cast<int>(g.alphaKeys.size()) - 1);

        for (int ci = 0; ci < static_cast<int>(g.colorKeys.size()); ++ci) {
            const auto& ck = g.colorKeys[static_cast<std::size_t>(ci)];
            const float kx = p0.x + std::clamp(ck.time, 0.0f, 1.0f) * gw;
            const ImU32 c32 = ImGui::ColorConvertFloat4ToU32(ImVec4(ck.color.r, ck.color.g, ck.color.b, 1.0f));
            const float py = p0.y + 8.0f + gh + 2.0f;
            dl->AddTriangleFilled(ImVec2(kx, py), ImVec2(kx - 5.0f, py + 8.0f), ImVec2(kx + 5.0f, py + 8.0f), c32);
            dl->AddTriangle(ImVec2(kx, py), ImVec2(kx - 5.0f, py + 8.0f), ImVec2(kx + 5.0f, py + 8.0f),
                            ci == selColorKey ? IM_COL32(255, 230, 80, 255) : IM_COL32(20, 20, 20, 255));
            ImGui::SetCursorScreenPos(ImVec2(kx - 6.0f, py));
            ImGui::PushID(100 + ci);
            if (ImGui::InvisibleButton("##cstop", ImVec2(12.0f, 10.0f))) selColorKey = ci;
            ImGui::PopID();
        }
        for (int ai = 0; ai < static_cast<int>(g.alphaKeys.size()); ++ai) {
            const auto& ak = g.alphaKeys[static_cast<std::size_t>(ai)];
            const float kx = p0.x + std::clamp(ak.time, 0.0f, 1.0f) * gw;
            const int g8 = std::clamp(static_cast<int>(ak.alpha * 255.0f), 0, 255);
            dl->AddTriangleFilled(ImVec2(kx, p0.y + 7.0f), ImVec2(kx - 5.0f, p0.y), ImVec2(kx + 5.0f, p0.y), IM_COL32(g8, g8, g8, 255));
            dl->AddTriangle(ImVec2(kx, p0.y + 7.0f), ImVec2(kx - 5.0f, p0.y), ImVec2(kx + 5.0f, p0.y),
                            ai == selAlphaKey ? IM_COL32(255, 230, 80, 255) : IM_COL32(180, 180, 180, 255));
            ImGui::SetCursorScreenPos(ImVec2(kx - 6.0f, p0.y));
            ImGui::PushID(200 + ai);
            if (ImGui::InvisibleButton("##astop", ImVec2(12.0f, 8.0f))) selAlphaKey = ai;
            ImGui::PopID();
        }
        ImGui::SetCursorScreenPos(ImVec2(p0.x, p0.y + gh + 20.0f));
        ImGui::Dummy(ImVec2(gw, 1.0f));

        auto& cKey = g.colorKeys[static_cast<std::size_t>(selColorKey)];
        if (ImGui::SliderFloat("色标时间点", &cKey.time, 0.0f, 1.0f)) changed = true;
        if (ImGui::ColorEdit3("色标 RGB 颜色", glm::value_ptr(cKey.color))) changed = true;
        if (ImGui::Button("+ 添加色标") && g.colorKeys.size() < 8) {
            g.colorKeys.push_back({0.5f, glm::vec3(g.evaluate(0.5f))});
            std::stable_sort(g.colorKeys.begin(), g.colorKeys.end(), [](const auto& a, const auto& b) { return a.time < b.time; });
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("- 删除色标") && g.colorKeys.size() > 1) {
            g.colorKeys.erase(g.colorKeys.begin() + selColorKey);
            selColorKey = std::clamp(selColorKey, 0, static_cast<int>(g.colorKeys.size()) - 1);
            changed = true;
        }

        auto& aKey = g.alphaKeys[static_cast<std::size_t>(selAlphaKey)];
        if (ImGui::SliderFloat("透明点时间", &aKey.time, 0.0f, 1.0f)) changed = true;
        if (ImGui::SliderFloat("不透明度 Alpha", &aKey.alpha, 0.0f, 1.0f)) changed = true;
        if (ImGui::Button("+ 添加透明点") && g.alphaKeys.size() < 8) {
            g.alphaKeys.push_back({0.5f, g.evaluate(0.5f).a});
            std::stable_sort(g.alphaKeys.begin(), g.alphaKeys.end(), [](const auto& a, const auto& b) { return a.time < b.time; });
            changed = true;
        }
        ImGui::SameLine();
        if (ImGui::Button("- 删除透明点") && g.alphaKeys.size() > 1) {
            g.alphaKeys.erase(g.alphaKeys.begin() + selAlphaKey);
            selAlphaKey = std::clamp(selAlphaKey, 0, static_cast<int>(g.alphaKeys.size()) - 1);
            changed = true;
        }
        std::stable_sort(g.colorKeys.begin(), g.colorKeys.end(), [](const auto& a, const auto& b) { return a.time < b.time; });
        std::stable_sort(g.alphaKeys.begin(), g.alphaKeys.end(), [](const auto& a, const auto& b) { return a.time < b.time; });
    }
    ImGui::PopID();
    if (changed) pendingUndoLabel_ = std::string("修改渐变：") + label;
    return changed;
}

void WorkbenchApp::drawOutlinerNode(std::int32_t nodeIdx) {
    if (nodeIdx < 0 || static_cast<std::size_t>(nodeIdx) >= package_.nodes.size()) return;
    const auto& node = package_.nodes[static_cast<std::size_t>(nodeIdx)];
    if (node.deletedInEdit) return;

    const std::string filterStr = outlinerFilterBuf_.data();
    auto subtreeMatches = [&](auto& self, std::int32_t idx) -> bool {
        if (idx < 0 || static_cast<std::size_t>(idx) >= package_.nodes.size()) return false;
        const auto& n = package_.nodes[static_cast<std::size_t>(idx)];
        if (n.deletedInEdit) return false;
        if (containsCaseInsensitive(n.name, filterStr)) return true;
        for (std::int32_t c : n.childIndices) {
            if (self(self, c)) return true;
        }
        return false;
    };
    if (!filterStr.empty() && !subtreeMatches(subtreeMatches, nodeIdx)) return;

    bool hasActiveChildren = false;
    for (std::int32_t c : node.childIndices) {
        if (c >= 0 && static_cast<std::size_t>(c) < package_.nodes.size() && !package_.nodes[static_cast<std::size_t>(c)].deletedInEdit) {
            hasActiveChildren = true;
            break;
        }
    }

    ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth | ImGuiTreeNodeFlags_AllowOverlap;
    if (nodeIdx == selectedNodeIndex_) flags |= ImGuiTreeNodeFlags_Selected;
    if (!hasActiveChildren) flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;
    if (nodeIdx == package_.rootNodeIndex || !filterStr.empty()) flags |= ImGuiTreeNodeFlags_DefaultOpen;

    std::string tag = "[分组] ";
    if (node.hasParticleSystem) {
        if (node.hasParticleRenderer && node.particleRenderer.renderMode == 4) tag = "[粒子:Mesh] ";
        else if (node.hasParticleRenderer && node.particleRenderer.renderMode == 1) tag = "[粒子:拉伸] ";
        else if (node.particleSystem.trail.enabled) tag = "[粒子:拖尾] ";
        else tag = "[粒子] ";
    } else if (node.hasVfxTrailRenderer) {
        tag = "[刀光Trail] ";
    } else if (node.hasLineRenderer) {
        tag = "[线Line] ";
    } else if (node.hasSkinnedMeshRenderer) {
        tag = "[蒙皮Mesh] ";
    } else if (node.hasMeshRenderer) {
        tag = "[静止Mesh] ";
    } else if (!node.scriptTags.empty()) {
        tag = "[脚本:" + node.scriptTags[0] + "] ";
    }
    const std::string display = tag + (node.name.empty() ? "未命名节点" : node.name) +
                                (node.isCloned ? " [新增]" : "");

    const bool effVisible = package_.isNodeEffectiveVisible(nodeIdx);
    if (!effVisible) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.50f, 0.52f, 0.56f, 1.0f));
    else if (node.isCloned) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.58f, 0.94f, 0.68f, 1.0f));

    const bool opened = ImGui::TreeNodeEx(reinterpret_cast<void*>(static_cast<std::intptr_t>(nodeIdx)), flags, "%s", display.c_str());
    if (!effVisible || node.isCloned) ImGui::PopStyleColor();

    if (ImGui::IsItemClicked()) {
        selectedNodeIndex_ = nodeIdx;
    }
    if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
        selectedNodeIndex_ = nodeIdx;
        focusCameraOnSelectionOrScene();
    }

    if (ImGui::BeginPopupContextItem()) {
        selectedNodeIndex_ = nodeIdx;
        const bool nonRoot = (nodeIdx != package_.rootNodeIndex);
        if (ImGui::MenuItem("复制节点 / 发射器", "Shift+D", false, nonRoot)) duplicateSelectedNode();
        if (ImGui::MenuItem("删除节点", "X", false, nonRoot)) deleteSelectedNode();
        ImGui::Separator();
        if (ImGui::MenuItem("切换显示 (眼)", "H")) toggleSelectedVisibility();
        if (ImGui::MenuItem("仅独显此项 (Solo)", "Shift+H")) toggleSelectedSolo();
        if (ImGui::MenuItem("显示全部节点", "Alt+H")) unhideAllNodes();
        if (ImGui::MenuItem("聚焦到此节点", "F")) focusCameraOnSelectionOrScene();
        ImGui::EndPopup();
    }

    // Right-aligned Blender-like Eye & Solo buttons
    const float btnRightX = ImGui::GetWindowContentRegionMax().x - 46.0f;
    if (btnRightX > ImGui::GetCursorPosX()) {
        ImGui::SameLine(btnRightX);
    } else {
        ImGui::SameLine();
    }
    ImGui::PushID(nodeIdx);
    SceneNode& mutNode = package_.nodes[static_cast<std::size_t>(nodeIdx)];
    if (!mutNode.visible) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.35f, 0.22f, 0.22f, 1.0f));
    if (ImGui::SmallButton(mutNode.visible ? "显" : "隐")) {
        mutNode.visible = !mutNode.visible;
        pendingUndoLabel_ = (mutNode.visible ? "显示：" : "隐藏：") + mutNode.name;
    }
    if (!mutNode.visible) ImGui::PopStyleColor();

    ImGui::SameLine();
    if (mutNode.solo) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.55f, 0.14f, 1.0f));
    if (ImGui::SmallButton("独")) {
        mutNode.solo = !mutNode.solo;
        pendingUndoLabel_ = (mutNode.solo ? "加入独显：" : "移出独显：") + mutNode.name;
    }
    if (mutNode.solo) ImGui::PopStyleColor();
    ImGui::PopID();

    if (opened && hasActiveChildren) {
        for (std::int32_t childIdx : package_.nodes[static_cast<std::size_t>(nodeIdx)].childIndices) {
            drawOutlinerNode(childIdx);
        }
        ImGui::TreePop();
    }
}

void WorkbenchApp::drawOutlinerAreaContent(WorkspaceArea& /*area*/) {
    // Blender Collection-style Outliner
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##OutlinerSearch", "[搜索] 搜索节点或发射器名称...", outlinerFilterBuf_.data(), outlinerFilterBuf_.size());

    if (hasPackage_) {
        const bool nonRoot = (selectedNodeIndex_ >= 0 && selectedNodeIndex_ != package_.rootNodeIndex);
        if (!nonRoot) ImGui::BeginDisabled();
        if (ImGui::Button("+ 复制")) duplicateSelectedNode();
        ImGui::SameLine();
        if (ImGui::Button("删除")) deleteSelectedNode();
        if (!nonRoot) ImGui::EndDisabled();
        ImGui::SameLine();
        if (ImGui::Button("+ 空分组")) createEmptyGroupNode();
        ImGui::SameLine();
        if (ImGui::Button("全显")) unhideAllNodes();
        if (package_.anySoloActive()) {
            ImGui::SameLine();
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.75f, 0.55f, 0.14f, 1.0f));
            if (ImGui::Button("清独")) clearAllSolo();
            ImGui::PopStyleColor();
        }
        ImGui::Checkbox("应用原生动画 (.anim.json)", &package_.applyEffectAnim);
        ImGui::Separator();
    }

    ImGui::BeginChild("##OutlinerTreeRegion", ImVec2(0.0f, 0.0f), false);

    // Collection 1: Character & Action Rig
    if (ImGui::TreeNodeEx("[集合] 角色模型与动作驱动", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (character_.valid()) {
            ImGui::Checkbox("显示角色模型", &character_.visible);
            ImGui::SameLine();
            ImGui::Checkbox("骨骼", &character_.showSkeleton);
            if (weaponModel_.valid()) {
                ImGui::SameLine();
                ImGui::Checkbox("显示武器", &weaponEnabled_);
            }
            std::string curAnim = "<无>";
            if (character_.activeAnimIndex >= 0 &&
                static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
                curAnim = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].name;
            }
            ImGui::TextDisabled("角色：%s | 动作：%s", character_.name.c_str(), curAnim.c_str());
            if (ImGui::SmallButton("前往切换角色动作 / 挂点 / 武器")) {
                addFloatingOrDockedArea(EditorType::CharacterAction, 0);
            }
            if (ImGui::TreeNode("角色与武器网格部件 (Submeshes)")) {
                for (std::size_t mi = 0; mi < character_.meshes.size(); ++mi) {
                    auto& m = character_.meshes[mi];
                    if (character_.lodFilter >= 0 && m.lodLevel >= 0 && m.lodLevel != character_.lodFilter) continue;
                    const bool isVfx = containsCaseInsensitive(m.name, "vfx");
                    std::string mlbl = (isVfx ? "[VFX部件] " : "[角色] ") + m.name + "##cm" + std::to_string(mi);
                    if (isVfx) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.78f, 0.35f, 1.0f));
                    if (ImGui::Checkbox(mlbl.c_str(), &m.visible) && isVfx) {
                        charVfxPartVisible_ = m.visible;
                    }
                    if (isVfx) ImGui::PopStyleColor();
                }
                if (weaponModel_.valid()) {
                    for (std::size_t wi = 0; wi < weaponModel_.meshes.size(); ++wi) {
                        auto& wm = weaponModel_.meshes[wi];
                        if (weaponModel_.lodFilter >= 0 && wm.lodLevel >= 0 && wm.lodLevel != weaponModel_.lodFilter) continue;
                        const bool isVfx = containsCaseInsensitive(wm.name, "vfx");
                        std::string wlbl = (isVfx ? "[武器VFX] " : "[武器] ") + wm.name + "##wm" + std::to_string(wi);
                        ImGui::Checkbox(wlbl.c_str(), &wm.visible);
                    }
                }
                ImGui::TreePop();
            }
        } else {
            ImGui::TextDisabled("未加载角色参考模型");
            if (ImGui::SmallButton("加载角色 (.eff)...")) {
                fs::path picked;
                if (UiPlatform::pickFolderDialog("选择角色模型目录 (.eff)", "E:/EIEM_Workspace", picked)) {
                    openCharacterPackage(picked);
                }
            }
        }
        ImGui::TreePop();
    }

    // Collection 2: Skill Timeline Quick Switch
    if (ImGui::TreeNodeEx("[集合] 技能与触发时间轴", skillTimeline_.valid() ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
        if (skillTimeline_.valid()) {
            ImGui::TextDisabled("已载入 %zu 个动作技能组", skillTimeline_.entries.size());
            if (const auto* entry = skillTimeline_.activeEntry()) {
                ImGui::Text("当前动作组：%s", entry->animName.c_str());
                for (std::size_t ei = 0; ei < entry->effectActions.size(); ++ei) {
                    const auto& evItem = entry->effectActions[ei];
                    const bool isCur = (static_cast<int>(ei) == skillTimeline_.activeEventIndex);
                    const std::string rowLbl = (isCur ? "> " : "  ") + evItem.effectName +
                        " [" + std::to_string(evItem.startFrame) + "~" + std::to_string(evItem.endFrame) + "f]";
                    if (ImGui::Selectable(rowLbl.c_str(), isCur)) {
                        skillTimeline_.activeEventIndex = static_cast<std::int32_t>(ei);
                        applyActiveSkillEvent();
                    }
                }
            }
        } else {
            ImGui::TextDisabled("未载入技能时间轴 JSON");
        }
        ImGui::TreePop();
    }

    // Collection 2.5: Concurrent Multi-VFX Layers (Simultaneous skill + summon + idle/buff)
    if (ImGui::TreeNodeEx("[集合] 并发特效图层 (同播 / 召唤 / 待机)", ImGuiTreeNodeFlags_DefaultOpen)) {
        bool needResync = false;
        needResync |= ImGui::Checkbox("同播", &multiSkillLayerSync_);
        ImGui::SameLine();
        needResync |= ImGui::Checkbox("自动召唤", &autoLoadAssetVfxNames_);
        ImGui::SameLine();
        needResync |= ImGui::Checkbox("待机", &idleBuffLayerActive_);
        if (needResync) syncSkillAndIdleLayersForCurrentAnim();

        ImGui::SameLine();
        if (ImGui::SmallButton("+ 叠加 .efffx")) {
            fs::path picked;
            if (UiPlatform::pickFolderDialog("添加并发叠加特效包 (.efffx)", "E:/EIEM_Workspace", picked)) {
                addManualOverlayLayer(picked, picked.stem().string(), "manual");
            }
        }

        if (hasPackage_) {
            ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.45f, 0.90f, 1.0f, 1.0f));
            ImGui::Text("[主编辑] %s (%zu节点)", fs::path(package_.rootDir).stem().string().c_str(), package_.nodes.size());
            ImGui::PopStyleColor();
        }

        std::ptrdiff_t removeIdx = -1;
        std::ptrdiff_t promoteIdx = -1;
        for (std::size_t li = 0; li < overlayLayers_.size(); ++li) {
            auto& layer = overlayLayers_[li];
            ImGui::PushID(static_cast<int>(li) + 4000);
            ImGui::Checkbox("##vis", &layer.enabled);
            ImGui::SameLine();
            const char* catBadge = (layer.category == "skill") ? "[同播]" :
                                   (layer.category == "summon") ? "[召唤]" :
                                   (layer.category == "idle_buff") ? "[待机]" : "[叠加]";
            std::string line = std::string(catBadge) + " " + layer.label;
            if (layer.pkg && layer.pkg->nodes.empty()) line += " (代理0节点)";
            if (character_.valid() && layer.mountBoneIndex >= 0 &&
                static_cast<std::size_t>(layer.mountBoneIndex) < character_.bones.size()) {
                line += " @" + character_.bones[static_cast<std::size_t>(layer.mountBoneIndex)].name;
            }
            if (!layer.enabled) ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.50f, 0.52f, 0.56f, 1.0f));
            ImGui::Text("%s", line.c_str());
            if (!layer.enabled) ImGui::PopStyleColor();
            if (ImGui::IsItemHovered()) {
                ImGui::SetTooltip("目录：%s\n窗口：%.2fs ~ %s",
                    layer.rootDir.string().c_str(), layer.triggerOffsetSec,
                    layer.triggerEndSec > 0.0f ? (std::to_string(layer.triggerEndSec) + "s").c_str() : "自然结束");
            }
            ImGui::SameLine();
            if (ImGui::SmallButton("主编辑")) promoteIdx = static_cast<std::ptrdiff_t>(li);
            ImGui::SameLine();
            if (ImGui::SmallButton("移除")) removeIdx = static_cast<std::ptrdiff_t>(li);
            ImGui::PopID();
        }
        if (removeIdx >= 0) {
            overlayLayers_.erase(overlayLayers_.begin() + removeIdx);
            syncRendererOverlayResources();
        } else if (promoteIdx >= 0) {
            promoteLayerToPrimary(static_cast<std::size_t>(promoteIdx));
        }
        if (!hasPackage_ && overlayLayers_.empty()) {
            ImGui::TextDisabled("暂无并发特效图层，切换动作或点击“+ 叠加 .efffx”即可同时预览多条特效。");
        }
        ImGui::TreePop();
    }

    // Collection 3: Effect Prefab Hierarchy
    if (ImGui::TreeNodeEx("[集合] 特效节点与发射器层级", ImGuiTreeNodeFlags_DefaultOpen)) {
        if (!hasPackage_) {
            ImGui::TextDisabled("尚未打开特效包，请在左下/导入面板打开或从游戏提取");
        } else if (package_.rootNodeIndex >= 0) {
            drawOutlinerNode(package_.rootNodeIndex);
        } else {
            for (std::size_t i = 0; i < package_.nodes.size(); ++i) {
                if (package_.nodes[i].parentIndex < 0) drawOutlinerNode(static_cast<std::int32_t>(i));
            }
        }

        if (hasPackage_) {
            int deletedCount = 0;
            for (const auto& n : package_.nodes) if (n.deletedInEdit) ++deletedCount;
            if (deletedCount > 0 && ImGui::TreeNode(("[回收站] 已删除 (" + std::to_string(deletedCount) + " 个，可恢复)").c_str())) {
                for (std::size_t i = 0; i < package_.nodes.size(); ++i) {
                    const auto& n = package_.nodes[i];
                    if (!n.deletedInEdit) continue;
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::TextDisabled("%s", n.name.c_str());
                    ImGui::SameLine();
                    if (ImGui::SmallButton("恢复")) {
                        package_.markNodeDeleted(static_cast<std::int32_t>(i), false);
                        history_.commitIfChanged(package_, "恢复节点：" + n.name);
                    }
                    ImGui::PopID();
                }
                ImGui::TreePop();
            }
        }
        ImGui::TreePop();
    }

    ImGui::EndChild();
}

void WorkbenchApp::drawEffectRecipeCard(const SceneNode& node) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, ImVec4(0.13f, 0.17f, 0.23f, 1.0f));
    ImGui::BeginChild("##RecipeCard", ImVec2(-1.0f, 134.0f), true);
    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "[原理] 特效制作原理解析（这个节点是如何构成的）");
    if (!node.hasParticleSystem && !node.hasMeshRenderer) {
        ImGui::TextWrapped("这是一个分组/挂点变换节点，主要用于组织子发射器的空间坐标、动画或层级继承。");
        ImGui::EndChild();
        ImGui::PopStyleColor();
        return;
    }
    if (node.hasParticleSystem) {
        const auto& ps = node.particleSystem;
        const auto& pr = node.particleRenderer;
        std::string spawnDesc = "持续发射 " + std::to_string(static_cast<int>(std::lround(ps.rateOverTime))) + " 颗/秒";
        if (!ps.bursts.empty()) {
            spawnDesc += " + " + std::to_string(ps.bursts.size()) + " 次爆发(Burst)";
        }
        ImGui::Text("1) 发射节奏：%s | 最大上限 %d 颗 | 模拟空间：%s",
                    spawnDesc.c_str(), ps.maxNumParticles, ps.moveWithTransform ? "跟随节点(Local)" : "世界空间(World)");

        std::string shapeDesc = "几何形态：";
        if (node.hasParticleRenderer) {
            shapeDesc += renderModeChinese(pr.renderMode);
            if (pr.renderMode == 4 && !pr.meshIdentity.empty()) shapeDesc += " [含3D网格]";
        } else {
            shapeDesc += "无渲染器";
        }
        ImGui::Text("2) 渲染表现：%s | 单颗寿命 %.2fs | 初始大小 %.2f",
                    shapeDesc.c_str(), ps.startLifetime, ps.startSize);

        std::vector<const char*> mods;
        if (ps.sizeOverLifetime.enabled) mods.push_back("生命缩放");
        if (ps.colorOverLifetimeEnabled) mods.push_back("生命变色");
        if (ps.rotationOverLifetime.enabled) mods.push_back("自转");
        if (ps.velocityOverLifetime.enabled) mods.push_back("速度场");
        if (ps.noise.enabled) mods.push_back("噪波扰动");
        if (ps.textureSheet.enabled) mods.push_back("序列帧动画UV");
        if (ps.trail.enabled) mods.push_back("尾部拖尾");
        if (ps.subModule.enabled && !ps.subModule.subEmitters.empty()) mods.push_back("子发射器");
        std::string modStr = "无附加动力学模块";
        if (!mods.empty()) {
            modStr.clear();
            for (std::size_t i = 0; i < mods.size(); ++i) {
                if (i > 0) modStr += "、";
                modStr += mods[i];
            }
        }
        ImGui::TextWrapped("3) 启用特效技巧：%s", modStr.c_str());

        if (node.hasParticleRenderer && !pr.materialIdentities.empty()) {
            const auto mit = package_.materialIndexById.find(pr.materialIdentities[0]);
            if (mit != package_.materialIndexById.end()) {
                const auto& mat = package_.materials[mit->second];
                ImGui::Text("4) 材质着色：%s | 队列 %d | 激活关键字 %zu 个",
                            mat.name.c_str(), mat.renderQueue, mat.liveKeywords.size());
                ImGui::SameLine();
                if (ImGui::SmallButton("选中此材质并查看引用")) {
                    selectedMaterialIndex_ = static_cast<std::int32_t>(mit->second);
                    reverseLookupMaterialId_ = mat.identity;
                }
            }
        }
    } else if (node.hasMeshRenderer) {
        ImGui::TextWrapped("这是一个静态网格特效节点 (MeshRenderer)，使用 3D 模型与材质渲染（例如刀光片模型或法阵面片）。");
    }
    ImGui::EndChild();
    ImGui::PopStyleColor();
}

void WorkbenchApp::drawInspectorAreaContent(WorkspaceArea& /*area*/) {
    if (!hasPackage_) {
        ImGui::TextDisabled("请先加载一个 .efffx 特效包以查看和编辑参数。");
        return;
    }

    if (selectedNodeIndex_ >= 0 && static_cast<std::size_t>(selectedNodeIndex_) < package_.nodes.size()) {
        SceneNode& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];

        std::array<char, 128> nameBuf{};
        std::snprintf(nameBuf.data(), nameBuf.size(), "%s", node.name.c_str());
        ImGui::SetNextItemWidth(180.0f);
        if (ImGui::InputText("节点名称", nameBuf.data(), nameBuf.size())) {
            renameSelectedNode(nameBuf.data());
        }
        ImGui::SameLine();
        if (selectedNodeIndex_ != package_.rootNodeIndex && !node.deletedInEdit) {
            if (ImGui::SmallButton("复制 (Shift+D)")) duplicateSelectedNode();
            ImGui::SameLine();
            if (ImGui::SmallButton("删除 (X)")) deleteSelectedNode();
        }

        if (selectedNodeIndex_ >= 0 && static_cast<std::size_t>(selectedNodeIndex_) < package_.nodes.size()) {
            SceneNode& activeNode = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
            ImGui::Checkbox("节点激活 (ActiveSelf)", &activeNode.activeSelf);
            ImGui::SameLine();
            ImGui::Checkbox("视口可见 (H)", &activeNode.visible);
            ImGui::SameLine();
            ImGui::Checkbox("独显 (Shift+H)", &activeNode.solo);

            drawEffectRecipeCard(activeNode);

            if (ImGui::CollapsingHeader("本地变换 (Transform)", ImGuiTreeNodeFlags_DefaultOpen)) {
                const auto& pkgPose = renderer_->lastPackagePose();
                const std::size_t su = static_cast<std::size_t>(selectedNodeIndex_);
                if (su < pkgPose.nodeAnimated.size() && pkgPose.nodeAnimated[su]) {
                    ImGui::TextColored(ImVec4(0.76f, 0.55f, 1.0f, 1.0f), "[正由原生特效动画 .anim.json 驱动 @ %.3fs]", timelineSec_);
                }
                bool changed = false;
                changed |= ImGui::DragFloat3("位置 (Position)", glm::value_ptr(activeNode.localPosition), 0.02f);
                glm::vec3 eulerDeg = glm::degrees(glm::eulerAngles(activeNode.localRotation));
                if (ImGui::DragFloat3("旋转角度 (Rotation)", glm::value_ptr(eulerDeg), 0.5f)) {
                    activeNode.localRotation = glm::quat(glm::radians(eulerDeg));
                    changed = true;
                }
                changed |= ImGui::DragFloat3("缩放比例 (Scale)", glm::value_ptr(activeNode.localScale), 0.02f);
                if (changed) {
                    package_.recomputeWorldMatrices();
                    pendingUndoLabel_ = "调整节点变换：" + activeNode.name;
                }
            }

            if (activeNode.hasParticleSystem && ImGui::CollapsingHeader("粒子发射器参数 (ParticleSystem)", ImGuiTreeNodeFlags_DefaultOpen)) {
                auto& ps = activeNode.particleSystem;
                ImGui::Checkbox("启用发射器组件", &ps.enabled);
                ImGui::DragFloat("持续时长 (Duration)", &ps.lengthInSec, 0.05f, 0.01f, 60.0f);
                ImGui::SameLine();
                ImGui::Checkbox("循环播放", &ps.looping);
                ImGui::SameLine();
                ImGui::Checkbox("预热 (Prewarm)", &ps.prewarm);
                ImGui::DragFloat("延时触发 (StartDelay)", &ps.startDelay, 0.02f, 0.0f, 30.0f);
                ImGui::DragFloat("模拟倍速 (SimSpeed)", &ps.simulationSpeed, 0.05f, 0.01f, 10.0f);
                if (ImGui::DragFloat("初始寿命 (StartLifetime)", &ps.startLifetime, 0.05f, 0.01f, 60.0f)) {
                    ps.startLifetimeCurve.scalar = ps.startLifetime;
                }
                if (ImGui::DragFloat("初始速度 (StartSpeed)", &ps.startSpeed, 0.05f, -50.0f, 100.0f)) {
                    ps.startSpeedCurve.scalar = ps.startSpeed;
                }
                if (ImGui::DragFloat("初始尺寸 (StartSize)", &ps.startSize, 0.02f, 0.0f, 50.0f)) {
                    ps.startSizeCurve.scalar = ps.startSize;
                }
                if (ImGui::ColorEdit4("初始颜色 (StartColor)", glm::value_ptr(ps.startColor), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR)) {
                    ps.startColorGradient.maxColor = ps.startColor;
                }
                ImGui::Checkbox("启用发射 (Emission)", &ps.emissionEnabled);
                if (ImGui::DragFloat("每秒发射率 (RateOverTime)", &ps.rateOverTime, 0.5f, 0.0f, 1000.0f)) {
                    ps.rateOverTimeCurve.scalar = ps.rateOverTime;
                }
                ImGui::DragFloat("按移动距离发射 (RateOverDist)", &ps.rateOverDistanceCurve.scalar, 0.5f, 0.0f, 500.0f);
                if (ImGui::TreeNode(("爆发点列表 Bursts (" + std::to_string(ps.bursts.size()) + ")").c_str())) {
                    if (ImGui::SmallButton("+ 添加爆发点")) {
                        ParticleBurst nb;
                        nb.time = 0.0f;
                        nb.count.scalar = 10.0f;
                        nb.cycleCount = 1;
                        ps.bursts.push_back(nb);
                        pendingUndoLabel_ = "添加爆发点：" + activeNode.name;
                    }
                    std::ptrdiff_t delBurst = -1;
                    for (std::size_t bi = 0; bi < ps.bursts.size(); ++bi) {
                        auto& b = ps.bursts[bi];
                        ImGui::PushID(static_cast<int>(bi));
                        ImGui::Text("第 %zu 次：", bi + 1);
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(65.0f);
                        ImGui::DragFloat("时刻(s)", &b.time, 0.01f, 0.0f, 30.0f);
                        ImGui::SameLine();
                        ImGui::SetNextItemWidth(65.0f);
                        ImGui::DragFloat("数量", &b.count.scalar, 1.0f, 0.0f, 500.0f, "%.0f");
                        ImGui::SameLine();
                        if (ImGui::SmallButton("删")) delBurst = static_cast<std::ptrdiff_t>(bi);
                        ImGui::PopID();
                    }
                    if (delBurst >= 0) {
                        ps.bursts.erase(ps.bursts.begin() + delBurst);
                        pendingUndoLabel_ = "删除爆发点：" + activeNode.name;
                    }
                    ImGui::TreePop();
                }

                if (ImGui::TreeNode("功能模块开关 (Shape / 渐变 / 噪波 / UV)")) {
                    ImGui::Checkbox("发射形状 (Shape)", &ps.shape.enabled);
                    if (ps.shape.enabled) {
                        ImGui::DragFloat("张角 Angle°", &ps.shape.angleDeg, 0.5f, 0.0f, 90.0f);
                        ImGui::DragFloat("形状半径", &ps.shape.radius, 0.02f, 0.0f, 50.0f);
                        ImGui::DragFloat3("形状缩放", glm::value_ptr(ps.shape.scale), 0.02f);
                    }
                    ImGui::Checkbox("生命周期大小缩放 (Size Over Lifetime)", &ps.sizeOverLifetime.enabled);
                    ImGui::Checkbox("生命周期颜色渐变 (Color Over Lifetime)", &ps.colorOverLifetimeEnabled);
                    ImGui::Checkbox("生命周期旋转 (Rotation Over Lifetime)", &ps.rotationOverLifetime.enabled);
                    ImGui::Checkbox("生命周期速度场 (Velocity Over Lifetime)", &ps.velocityOverLifetime.enabled);
                    ImGui::Checkbox("噪波扰动 (Noise)", &ps.noise.enabled);
                    if (ps.noise.enabled) {
                        ImGui::DragFloat("噪波强度", &ps.noise.strength.scalar, 0.05f, 0.0f, 20.0f);
                        ImGui::DragFloat("噪波频率", &ps.noise.frequency, 0.05f, 0.01f, 10.0f);
                    }
                    ImGui::Checkbox("序列帧贴图动画 (Texture Sheet UV)", &ps.textureSheet.enabled);
                    if (ps.textureSheet.enabled) {
                        ImGui::DragInt2("行列分格 Tiles X/Y", &ps.textureSheet.tilesX, 1, 1, 16);
                        ImGui::DragFloat("循环次数 Cycles", &ps.textureSheet.cycles, 0.1f, 0.1f, 20.0f);
                        ImGui::DragFloat("起始帧 StartFrame", &ps.textureSheet.startFrame.scalar, 0.25f, 0.0f, 64.0f);
                        ImGui::DragFloat2("翻转 FlipU/V", &ps.textureSheet.flipU, 0.05f, 0.0f, 1.0f);
                    }
                    ImGui::Checkbox("自定义着色器数据流 (Custom Data)", &ps.customData.enabled);
                    ImGui::TreePop();
                }

                if (ImGui::Button("在独立【曲线与渐变编辑器】中精调此发射器曲线")) {
                    addFloatingOrDockedArea(EditorType::GraphEditor, 0);
                }

                if (ImGui::TreeNode("快速曲线与渐变调整 (内置折叠视图)")) {
                    const char* curveNames[] = {
                        "生命缩放 (Size X)", "生命旋转 (Rot Z)", "初始大小", "初始寿命", "初始速度", "发射速率", "拖尾宽度"
                    };
                    ImGui::Combo("编辑曲线", &inspectorCurveTarget_, curveNames, 7);
                    switch (inspectorCurveTarget_) {
                        case 0: drawCurveEditor("SizeOverLifeX", ps.sizeOverLifetime.x, 0.0f, 2.5f); break;
                        case 1: drawCurveEditor("RotOverLifeZ", ps.rotationOverLifetime.z, -6.28f, 6.28f); break;
                        case 2: if (drawCurveEditor("StartSize", ps.startSizeCurve, 0.0f, 4.0f)) ps.startSize = ps.startSizeCurve.scalar; break;
                        case 3: if (drawCurveEditor("StartLife", ps.startLifetimeCurve, 0.05f, 5.0f)) ps.startLifetime = ps.startLifetimeCurve.scalar; break;
                        case 4: if (drawCurveEditor("StartSpeed", ps.startSpeedCurve, -5.0f, 15.0f)) ps.startSpeed = ps.startSpeedCurve.scalar; break;
                        case 5: if (drawCurveEditor("RateOverTime", ps.rateOverTimeCurve, 0.0f, 60.0f)) ps.rateOverTime = ps.rateOverTimeCurve.scalar; break;
                        case 6: drawCurveEditor("TrailWidth", ps.trail.widthOverTrail, 0.0f, 2.0f); break;
                    }
                    ImGui::Separator();
                    if (ps.colorOverLifetimeEnabled) {
                        drawGradientEditor("生命周期颜色", ps.colorOverLifetime);
                    } else if (drawGradientEditor("初始颜色", ps.startColorGradient)) {
                        ps.startColor = ps.startColorGradient.maxColor;
                    }
                    ImGui::TreePop();
                }

                if (ImGui::TreeNode("高级模块 (拖尾 / 子发射器 / 按速度驱动)")) {
                    ImGui::Checkbox("启用拖尾模块 (Trail)", &ps.trail.enabled);
                    if (ps.trail.enabled) {
                        const char* trailModes[] = {"单粒子尾迹 (PerParticle)", "丝带串联 (Ribbon)"};
                        ImGui::Combo("拖尾模式", &ps.trail.mode, trailModes, 2);
                        ImGui::DragFloat("拖尾触发比例", &ps.trail.ratio, 0.02f, 0.0f, 1.0f);
                        ImGui::DragFloat("拖尾持续时间", &ps.trail.lifetime.scalar, 0.02f, 0.05f, 10.0f);
                        ImGui::DragFloat("最小顶点间距", &ps.trail.minVertexDistance, 0.01f, 0.01f, 2.0f);
                        const char* texModes[] = {"拉伸", "平铺", "分布", "重复"};
                        ImGui::Combo("贴图模式", &ps.trail.textureMode, texModes, 4);
                        ImGui::DragInt("丝带数量", &ps.trail.ribbonCount, 1, 1, 16);
                        ImGui::DragFloat("拖尾宽度基准", &ps.trail.widthOverTrail.scalar, 0.02f, 0.01f, 10.0f);
                        ImGui::Checkbox("世界空间", &ps.trail.worldSpace);
                        ImGui::Checkbox("随粒子消亡", &ps.trail.dieWithParticles);
                        ImGui::Checkbox("宽度受粒子尺寸影响", &ps.trail.sizeAffectsWidth);
                        ImGui::Checkbox("继承粒子颜色", &ps.trail.inheritParticleColor);
                    }
                    ImGui::Separator();
                    ImGui::Checkbox("启用子发射器 (SubEmitters)", &ps.subModule.enabled);
                    if (ps.subModule.enabled) {
                        const char* subTypes[] = {"出生时 (Birth)", "碰撞时 (Collision)", "死亡时 (Death)"};
                        for (std::size_t si = 0; si < ps.subModule.subEmitters.size(); ++si) {
                            auto& se = ps.subModule.subEmitters[si];
                            ImGui::PushID(static_cast<int>(si));
                            const char* targetName = (se.targetNodeIndex >= 0 && static_cast<std::size_t>(se.targetNodeIndex) < package_.nodes.size())
                                ? package_.nodes[static_cast<std::size_t>(se.targetNodeIndex)].name.c_str()
                                : "<未绑定>";
                            ImGui::Text("子发射器[%zu] -> %s", si, targetName);
                            ImGui::Combo("触发时机", &se.type, subTypes, 3);
                            ImGui::DragFloat("触发概率", &se.emitProbability, 0.02f, 0.0f, 1.0f);
                            ImGui::PopID();
                        }
                    }
                    ImGui::Separator();
                    ImGui::Checkbox("继承速度 (InheritVelocity)", &ps.inheritVelocity.enabled);
                    if (ps.inheritVelocity.enabled) {
                        const char* ivModes[] = {"初始速度", "实时速度"};
                        ImGui::Combo("继承方式", &ps.inheritVelocity.mode, ivModes, 2);
                        ImGui::DragFloat("速度倍率", &ps.inheritVelocity.curve.scalar, 0.02f, -2.0f, 5.0f);
                    }
                    ImGui::Checkbox("按速度缩尺寸 (SizeBySpeed)", &ps.sizeBySpeed.enabled);
                    if (ps.sizeBySpeed.enabled) ImGui::DragFloat2("速度范围", glm::value_ptr(ps.sizeBySpeed.range), 0.1f);
                    ImGui::Checkbox("按速度旋转 (RotBySpeed)", &ps.rotationBySpeed.enabled);
                    if (ps.rotationBySpeed.enabled) ImGui::DragFloat2("旋转速度范围", glm::value_ptr(ps.rotationBySpeed.range), 0.1f);
                    ImGui::Checkbox("按速度变色 (ColorBySpeed)", &ps.colorBySpeed.enabled);
                    if (ps.colorBySpeed.enabled) ImGui::DragFloat2("变色速度范围", glm::value_ptr(ps.colorBySpeed.range), 0.1f);
                    ImGui::TreePop();
                }
            }

            if (activeNode.hasParticleRenderer && ImGui::CollapsingHeader("粒子渲染器 (ParticleSystemRenderer)", ImGuiTreeNodeFlags_DefaultOpen)) {
                auto& pr = activeNode.particleRenderer;
                ImGui::Checkbox("启用渲染器", &pr.enabled);
                const char* rModes[] = {"公告板", "速度拉伸", "水平板", "垂直板", "3D网格", "无"};
                int rmIdx = std::clamp(pr.renderMode, 0, 5);
                if (ImGui::Combo("渲染几何方式", &rmIdx, rModes, 6)) pr.renderMode = rmIdx;
                if (pr.renderMode == 1) {
                    ImGui::DragFloat("速度拉伸系数", &pr.velocityScale, 0.05f, -5.0f, 10.0f);
                    ImGui::DragFloat("长度倍数", &pr.lengthScale, 0.05f, 0.0f, 20.0f);
                }
                ImGui::DragInt("排序层级 (SortingOrder)", &pr.sortingOrder, 1, -1000, 1000);
                if (!pr.vertexStreams.empty() && ImGui::TreeNode("自定义顶点流 (VertexStreams)")) {
                    for (const auto& vs : pr.vertexStreams) {
                        ImGui::BulletText("%s (通道 %d)", vs.name.c_str(), vs.id);
                    }
                    ImGui::TreePop();
                }
            }

            if (activeNode.hasMeshRenderer && ImGui::CollapsingHeader("静态网格渲染器 (MeshRenderer)", ImGuiTreeNodeFlags_DefaultOpen)) {
                std::string meshName = activeNode.staticMeshIdentity;
                if (auto mit = package_.meshIndexById.find(activeNode.staticMeshIdentity); mit != package_.meshIndexById.end()) {
                    const auto& ma = package_.meshes[mit->second];
                    meshName = ma.name + " (" + std::to_string(ma.vertices.size()) + "顶点)";
                }
                ImGui::Text("引用网格：%s", meshName.c_str());
                for (std::size_t si = 0; si < activeNode.staticMaterialIdentities.size(); ++si) {
                    const auto& mid = activeNode.staticMaterialIdentities[si];
                    if (auto matIt = package_.materialIndexById.find(mid); matIt != package_.materialIndexById.end()) {
                        if (ImGui::SmallButton(("选中材质[" + std::to_string(si) + "] " + package_.materials[matIt->second].name + "##sm").c_str())) {
                            selectedMaterialIndex_ = static_cast<std::int32_t>(matIt->second);
                        }
                    }
                }
            }

            if (activeNode.hasLineRenderer && ImGui::CollapsingHeader("程序化线渲染器 (LineRenderer)", ImGuiTreeNodeFlags_DefaultOpen)) {
                auto& lr = activeNode.lineRenderer;
                ImGui::Checkbox("启用线渲染器", &lr.enabled);
                ImGui::SameLine();
                ImGui::Checkbox("首尾闭合 Loop", &lr.loop);
                ImGui::SameLine();
                ImGui::Checkbox("世界坐标空间", &lr.useWorldSpace);
                ImGui::DragFloat("线宽倍率 WidthMultiplier", &lr.widthMultiplier, 0.01f, 0.001f, 10.0f);
                ImGui::DragInt("排序层级 SortingOrder", &lr.sortingOrder, 1, -1000, 1000);
                ImGui::TextDisabled("控制点数量：%zu 个", lr.positions.size());
                if (!lr.materialIdentities.empty()) {
                    if (auto matIt = package_.materialIndexById.find(lr.materialIdentities[0]); matIt != package_.materialIndexById.end()) {
                        if (ImGui::SmallButton(("选中线材：" + package_.materials[matIt->second].name + "##lrm").c_str())) {
                            selectedMaterialIndex_ = static_cast<std::int32_t>(matIt->second);
                        }
                    }
                }
            }

            if (activeNode.hasVfxTrailRenderer && ImGui::CollapsingHeader("刀光拖尾组件 (VFXTrailRenderer)", ImGuiTreeNodeFlags_DefaultOpen)) {
                auto& tr = activeNode.vfxTrailRenderer;
                ImGui::Checkbox("启用刀光拖尾", &tr.enabled);
                ImGui::DragFloat("拖尾留存时长 (TimeLength)", &tr.timeLength, 0.02f, 0.02f, 5.0f);
                ImGui::DragFloat("宽度缩放 (WidthScale)", &tr.widthScale, 0.05f, 0.05f, 10.0f);
                ImGui::DragFloat("起始延时 (Delay)", &tr.delay, 0.02f, 0.0f, 10.0f);
                ImGui::TextDisabled("刀光网格采样：%s (轴=%d, 锚点=%.2f)",
                    tr.useBladeDirMesh ? "BladeDirMesh" : "Transform双点", tr.bladeDirAxis, tr.bladeAnchor);
            }

            if ((activeNode.hasVfxBillboard || activeNode.hasFollowBoneTool || !activeNode.scriptTags.empty()) &&
                ImGui::CollapsingHeader("挂载脚本与行为标签 (ScriptTags)")) {
                if (activeNode.hasVfxBillboard) {
                    const char* bbModes[] = {"完整面向相机", "仅水平面 Y轴", "锁定地面 Yaw"};
                    int bm = std::clamp(activeNode.billboardMode, 0, 2);
                    if (ImGui::Combo("VFXBillBoard 朝向模式", &bm, bbModes, 3)) {
                        activeNode.billboardMode = bm;
                    }
                    ImGui::DragFloat3("朝向附加旋转°", glm::value_ptr(activeNode.billboardRotationDeg), 1.0f);
                }
                if (activeNode.hasFollowBoneTool) {
                    ImGui::Text("FollowBoneTool：跟随骨骼旋转=%s", activeNode.followBoneRotation ? "是" : "否");
                }
                for (const auto& st : activeNode.scriptTags) {
                    ImGui::BulletText("MonoBehaviour：%s", st.c_str());
                }
            }
        }
    }

    if (package_.effectSetting.present && ImGui::CollapsingHeader("特效全局逻辑配置 (EffectSetting 114)")) {
        auto& es = package_.effectSetting;
        ImGui::Checkbox("启用全局设置", &es.enabled);
        ImGui::Checkbox("模拟游戏逻辑延时", &package_.applyLogicDelay);
        ImGui::DragFloat("逻辑总时长", &es.duration, 0.05f, 0.05f, 60.0f);
        ImGui::DragFloat("开场延时", &es.delay, 0.02f, 0.0f, 30.0f);
        ImGui::DragFloat("淡出收尾时间", &es.fadeoutTime, 0.02f, 0.0f, 10.0f);
        ImGui::Checkbox("逻辑循环", &es.isLoop);
        ImGui::DragFloat("裁剪距离", &es.cullDis, 1.0f, 0.0f, 1000.0f);
        ImGui::Checkbox("禁用远距裁剪", &es.cullDisable);
        ImGui::Checkbox("贴合地面 (Grounded)", &es.grounded);
    }

    if (package_.effectAnimation.present && ImGui::CollapsingHeader("原生状态机动画 (EffectAnimation 114)")) {
        auto& ea = package_.effectAnimation;
        ImGui::Checkbox("启用原生动画控制器", &ea.enabled);
        ImGui::Checkbox("启用状态切换 (ChangeState)", &ea.isEnableChangeState);
        ImGui::TextDisabled("入场片段：%s", ea.startClipIdentity.empty() ? "<无>" : ea.startClipIdentity.c_str());
    }

    ImGui::Separator();
    if (!package_.materials.empty()) {
        if (selectedMaterialIndex_ < 0 || static_cast<std::size_t>(selectedMaterialIndex_) >= package_.materials.size()) {
            selectedMaterialIndex_ = 0;
        }
        auto isMatUsedBySelected = [&](const std::string& mid) {
            if (selectedNodeIndex_ < 0 || static_cast<std::size_t>(selectedNodeIndex_) >= package_.nodes.size()) return false;
            const auto& sn = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
            for (const auto& id : sn.particleRenderer.materialIdentities) if (id == mid) return true;
            for (const auto& id : sn.staticMaterialIdentities) if (id == mid) return true;
            for (const auto& id : sn.lineRenderer.materialIdentities) if (id == mid) return true;
            for (const auto& id : sn.skinnedMeshRenderer.materialIdentities) if (id == mid) return true;
            return false;
        };
        if (ImGui::BeginCombo("材质编辑器 (Material)", package_.materials[static_cast<std::size_t>(selectedMaterialIndex_)].name.c_str())) {
            for (std::size_t i = 0; i < package_.materials.size(); ++i) {
                const bool sel = (selectedMaterialIndex_ == static_cast<std::int32_t>(i));
                const bool usedHere = isMatUsedBySelected(package_.materials[i].identity);
                const std::string lbl = (usedHere ? "* [当前节点] " : "") + package_.materials[i].name + "##mat" + std::to_string(i);
                if (ImGui::Selectable(lbl.c_str(), sel)) {
                    selectedMaterialIndex_ = static_cast<std::int32_t>(i);
                }
            }
            ImGui::EndCombo();
        }

        MaterialAsset& mat = package_.materials[static_cast<std::size_t>(selectedMaterialIndex_)];
        ImGui::TextDisabled("Shader: %s | 渲染队列: %d", mat.shaderIdentity.c_str(), mat.renderQueue);
        const auto shMetaIt = package_.shaderIndexById.find(mat.shaderIdentity);
        if (shMetaIt != package_.shaderIndexById.end()) {
            const auto& sh = package_.shaders[shMetaIt->second];
            if (!sh.subShaders.empty() && !sh.subShaders[0].passes.empty()) {
                const auto& pSt = sh.subShaders[0].passes[0].state;
                ImGui::TextDisabled("Pass状态: Blend(%.0f,%.0f) Cull=%.0f ZWrite=%.0f ZTest=%.0f",
                    pSt.srcBlend.val, pSt.destBlend.val, pSt.culling.val, pSt.zWrite.val, pSt.zTest.val);
            }
        }
        if (ImGui::SmallButton("[反查] 查看哪些发射器正在使用此材质")) {
            reverseLookupMaterialId_ = mat.identity;
            addFloatingOrDockedArea(EditorType::AssetImporterBuild, 1);
        }

        if (ImGui::CollapsingHeader("材质颜色、浮点与开关参数", ImGuiTreeNodeFlags_DefaultOpen)) {
            bool matEdited = false;
            for (auto& [name, col] : mat.colorProps) {
                if (ImGui::ColorEdit4(name.c_str(), glm::value_ptr(col), ImGuiColorEditFlags_Float | ImGuiColorEditFlags_HDR)) {
                    mat.uboDirty = true;
                    matEdited = true;
                }
            }
            for (auto& [name, val] : mat.floatProps) {
                if (ImGui::DragFloat(name.c_str(), &val, 0.01f)) {
                    mat.uboDirty = true;
                    matEdited = true;
                }
            }
            for (auto& [name, ival] : mat.intProps) {
                if (ImGui::DragInt(name.c_str(), &ival, 1)) {
                    mat.uboDirty = true;
                    matEdited = true;
                }
            }
            if (matEdited) pendingUndoLabel_ = "修改材质参数：" + mat.name;
        }

        if (ImGui::CollapsingHeader("材质纹理与 UV 缩放平移 (_ST)", ImGuiTreeNodeFlags_DefaultOpen)) {
            bool stEdited = false;
            for (auto& tp : mat.texProps) {
                ImGui::PushID(tp.name.c_str());
                std::string texInfo = tp.textureIdentity.empty() ? "<无>" : tp.textureIdentity;
                VkDescriptorSet thumbDs = VK_NULL_HANDLE;
                if (auto tit = package_.textureIndexById.find(tp.textureIdentity); tit != package_.textureIndexById.end()) {
                    const auto& tx = package_.textures[tit->second];
                    texInfo = tx.name + " (" + std::to_string(tx.width) + "x" + std::to_string(tx.height) + ")";
                    if (tit->second < packageTexThumbs_.size()) thumbDs = packageTexThumbs_[tit->second];
                }
                if (thumbDs != VK_NULL_HANDLE) {
                    ImGui::Image(reinterpret_cast<ImTextureID>(thumbDs), ImVec2(36.0f, 36.0f));
                    ImGui::SameLine();
                }
                ImGui::Text("%s -> %s", tp.name.c_str(), texInfo.c_str());
                if (ImGui::DragFloat2("UV 缩放 (Tiling)", glm::value_ptr(tp.scale), 0.02f)) { mat.uboDirty = true; stEdited = true; }
                if (ImGui::DragFloat2("UV 偏移 (Offset)", glm::value_ptr(tp.offset), 0.01f)) { mat.uboDirty = true; stEdited = true; }
                ImGui::PopID();
            }
            if (stEdited) pendingUndoLabel_ = "调整材质贴图 UV：" + mat.name;
        }

        const auto shIt = package_.shaderIndexById.find(mat.shaderIdentity);
        if (shIt != package_.shaderIndexById.end() && ImGui::CollapsingHeader("着色器宏关键字实时切换 (SMOL-V SPIR-V)")) {
            const ShaderAsset& shader = package_.shaders[shIt->second];
            for (const std::string& kw : shader.keywordNames) {
                auto kwIt = std::find(mat.liveKeywords.begin(), mat.liveKeywords.end(), kw);
                bool enabled = (kwIt != mat.liveKeywords.end());
                if (ImGui::Checkbox(kw.c_str(), &enabled)) {
                    if (enabled && kwIt == mat.liveKeywords.end()) {
                        mat.liveKeywords.push_back(kw);
                    } else if (!enabled && kwIt != mat.liveKeywords.end()) {
                        mat.liveKeywords.erase(kwIt);
                    }
                    mat.variantDirty = true;
                    mat.uboDirty = true;
                    renderer_->rebuildMaterialVariant(package_, static_cast<std::size_t>(selectedMaterialIndex_));
                }
            }
        }
    }
}

void WorkbenchApp::drawGraphEditorAreaContent(WorkspaceArea& area) {
    if (!hasPackage_ || selectedNodeIndex_ < 0 ||
        static_cast<std::size_t>(selectedNodeIndex_) >= package_.nodes.size()) {
        ImGui::TextDisabled("请在大纲视图中选择一个「[粒子]」发射器节点以编辑它的动态曲线与色彩渐变。");
        return;
    }
    auto& node = package_.nodes[static_cast<std::size_t>(selectedNodeIndex_)];
    if (!node.hasParticleSystem) {
        ImGui::TextDisabled("当前节点「%s」不包含粒子系统，请选择一个粒子发射器节点。", node.name.c_str());
        return;
    }

    auto& ps = node.particleSystem;
    ImGui::Text("正在编辑节点曲线：【%s】", node.name.c_str());
    ImGui::Separator();

    const char* curveNames[7] = {
        curveLabelChinese(0), curveLabelChinese(1), curveLabelChinese(2),
        curveLabelChinese(3), curveLabelChinese(4), curveLabelChinese(5), curveLabelChinese(6)
    };
    ImGui::SetNextItemWidth(320.0f);
    ImGui::Combo("目标参数曲线", &area.curveTarget, curveNames, 7);
    ImGui::Separator();

    switch (area.curveTarget) {
        case 0: drawCurveEditor("生命缩放曲线", ps.sizeOverLifetime.x, 0.0f, 2.5f); break;
        case 1: drawCurveEditor("生命旋转曲线", ps.rotationOverLifetime.z, -6.28f, 6.28f); break;
        case 2: if (drawCurveEditor("初始大小曲线", ps.startSizeCurve, 0.0f, 4.0f)) ps.startSize = ps.startSizeCurve.scalar; break;
        case 3: if (drawCurveEditor("初始寿命曲线", ps.startLifetimeCurve, 0.05f, 5.0f)) ps.startLifetime = ps.startLifetimeCurve.scalar; break;
        case 4: if (drawCurveEditor("初始速度曲线", ps.startSpeedCurve, -5.0f, 15.0f)) ps.startSpeed = ps.startSpeedCurve.scalar; break;
        case 5: if (drawCurveEditor("发射速率曲线", ps.rateOverTimeCurve, 0.0f, 60.0f)) ps.rateOverTime = ps.rateOverTimeCurve.scalar; break;
        case 6: drawCurveEditor("拖尾宽度曲线", ps.trail.widthOverTrail, 0.0f, 2.0f); break;
    }

    ImGui::Separator();
    ImGui::TextColored(ImVec4(0.95f, 0.80f, 0.40f, 1.0f),
        ps.colorOverLifetimeEnabled ? "色彩渐变：随生命周期变化 (Color Over Lifetime)" : "色彩渐变：粒子初始颜色 (Start Color)");
    if (ps.colorOverLifetimeEnabled) {
        drawGradientEditor("Graph_ColorOverLife", ps.colorOverLifetime);
    } else if (drawGradientEditor("Graph_StartColor", ps.startColorGradient)) {
        ps.startColor = ps.startColorGradient.maxColor;
    }
}

void WorkbenchApp::drawCharacterActionAreaContent(WorkspaceArea& /*area*/) {
    if (ImGui::Button("选择角色模型 (.eff)...")) {
        fs::path picked;
        if (UiPlatform::pickFolderDialog("选择角色模型目录 (.eff)", "E:/EIEM_Workspace", picked)) {
            openCharacterPackage(picked);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("导入动作库 (.eanim)...")) {
        fs::path picked;
        if (UiPlatform::pickOpenFileDialog("导入角色动画库 (.eanim / .json)", "角色动作 (*.eanim;*.json)", "*.eanim;*.json", "E:/EIEM_Workspace", picked)) {
            openCharacterAnimation(picked);
        }
    }
    ImGui::SameLine();
    if (ImGui::Button("加载技能时间轴 (.json)...")) {
        fs::path picked;
        if (UiPlatform::pickOpenFileDialog("选择技能/动作触发配置 (.json)", "JSON (*.json)", "*.json", "E:/EIEM_Workspace", picked)) {
            openSkillTimeline(picked);
        }
    }

    if (!character_.valid()) {
        ImGui::Spacing();
        ImGui::TextWrapped("当前未加载角色。加载角色模型和 .eanim 动作后，这里会像 Blender 骨架动作选择器一样列出全部动作，并标明每个动作调用了哪些技能与特效！");
        return;
    }

    ImGui::Separator();
    ImGui::Checkbox("显示角色", &character_.visible);
    ImGui::SameLine();
    ImGui::Checkbox("播放动作", &character_.playingAnim);
    ImGui::SameLine();
    ImGui::Checkbox("原地锁定(去位移)", &character_.inPlace);
    ImGui::SameLine();
    ImGui::Checkbox("显示骨骼", &character_.showSkeleton);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(95.0f);
    int lodChoice = (character_.lodFilter == 0) ? 0 : 1;
    const char* lodLabels[] = {"仅 LOD0", "全部 LOD"};
    if (ImGui::Combo("##CharLod", &lodChoice, lodLabels, 2)) {
        character_.lodFilter = (lodChoice == 0) ? 0 : -1;
    }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(110.0f);
    const char* shadeLabels[] = {"标准光照", "白模黏土", "深度遮挡", "纯贴图无光"};
    ImGui::Combo("##CharShade", &character_.shadingMode, shadeLabels, 4);

    // Mount bone selector
    ImGui::SetNextItemWidth(140.0f);
    ImGui::InputTextWithHint("##MountBoneFilter", "筛选挂点骨骼...", boneFilterBuf_.data(), boneFilterBuf_.size());
    ImGui::SameLine();
    const char* mountPreview = (character_.mountBoneIndex >= 0 &&
        static_cast<std::size_t>(character_.mountBoneIndex) < character_.bones.size())
        ? character_.bones[static_cast<std::size_t>(character_.mountBoneIndex)].name.c_str()
        : "<原点世界坐标(未挂载骨骼)>";
    ImGui::SetNextItemWidth(240.0f);
    if (ImGui::BeginCombo("当前挂点骨骼", mountPreview)) {
        if (ImGui::Selectable("<原点世界坐标(未挂载骨骼)>", character_.mountBoneIndex < 0)) {
            character_.mountBoneIndex = -1;
        }
        const std::string filt = boneFilterBuf_.data();
        for (std::size_t bi = 0; bi < character_.bones.size(); ++bi) {
            const auto& b = character_.bones[bi];
            if (!containsCaseInsensitive(b.path, filt) && !containsCaseInsensitive(b.name, filt)) continue;
            const bool sel = (character_.mountBoneIndex == static_cast<std::int32_t>(bi));
            if (ImGui::Selectable((b.name + "##b" + std::to_string(bi)).c_str(), sel)) {
                character_.mountBoneIndex = static_cast<std::int32_t>(bi);
            }
        }
        ImGui::EndCombo();
    }

    // Weapon Mounting & Idle/Buff/Summon Controls
    if (ImGui::CollapsingHeader("武器挂载 (.eff) 与常驻待机/Buff/召唤控制", ImGuiTreeNodeFlags_DefaultOpen)) {
        scanWorkspaceAssets();
        const std::string wpnPreview = weaponModel_.valid() ? weaponModel_.name : "<未装配武器模型 (.eff)>";
        ImGui::SetNextItemWidth(220.0f);
        if (ImGui::BeginCombo("武器模型##WeaponCombo", wpnPreview.c_str())) {
            if (ImGui::Selectable("<卸载武器>", !weaponModel_.valid())) {
                clearWeaponPackage();
            }
            for (std::size_t wi = 0; wi < discoveredWeaponEffs_.size(); ++wi) {
                const auto& wp = discoveredWeaponEffs_[wi];
                const bool sel = weaponModel_.valid() && weaponModel_.rootDir.lexically_normal() == wp.lexically_normal();
                if (ImGui::Selectable((wp.filename().string() + "##wpn" + std::to_string(wi)).c_str(), sel)) {
                    openWeaponPackage(wp);
                }
            }
            ImGui::EndCombo();
        }
        ImGui::SameLine();
        if (ImGui::Button("选择武器.eff...")) {
            fs::path picked;
            if (UiPlatform::pickFolderDialog("选择武器 .eff 目录", "E:/EIEM_Workspace/assets/beyond/dynamicassets/gameplay/prefabs/weapons", picked)) {
                openWeaponPackage(picked);
            }
        }
        if (weaponModel_.valid()) {
            ImGui::SameLine();
            ImGui::Checkbox("显示武器##CharActionWpnVis", &weaponEnabled_);
            ImGui::SetNextItemWidth(130.0f);
            ImGui::InputTextWithHint("##WpnBoneFilter", "筛武器手部骨骼...", weaponBoneFilterBuf_.data(), weaponBoneFilterBuf_.size());
            ImGui::SameLine();
            const char* wpnBoneLbl = (weaponAttachBoneIdx_ >= 0 &&
                static_cast<std::size_t>(weaponAttachBoneIdx_) < character_.bones.size())
                ? character_.bones[static_cast<std::size_t>(weaponAttachBoneIdx_)].name.c_str()
                : "<原点>";
            ImGui::SetNextItemWidth(190.0f);
            if (ImGui::BeginCombo("武器骨骼挂点", wpnBoneLbl)) {
                const std::string wf = weaponBoneFilterBuf_.data();
                for (std::size_t bi = 0; bi < character_.bones.size(); ++bi) {
                    const auto& b = character_.bones[bi];
                    if (!containsCaseInsensitive(b.path, wf) && !containsCaseInsensitive(b.name, wf)) continue;
                    const bool sel = (weaponAttachBoneIdx_ == static_cast<std::int32_t>(bi));
                    if (ImGui::Selectable((b.name + "##wb" + std::to_string(bi)).c_str(), sel)) {
                        weaponAttachBoneIdx_ = static_cast<std::int32_t>(bi);
                    }
                }
                ImGui::EndCombo();
            }
            ImGui::SetNextItemWidth(190.0f);
            ImGui::DragFloat3("武器局部偏移", glm::value_ptr(weaponLocalPos_), 0.01f);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(190.0f);
            ImGui::DragFloat3("武器局部旋转°", glm::value_ptr(weaponLocalEulerDeg_), 1.0f, -180.0f, 180.0f);
            ImGui::SameLine();
            ImGui::SetNextItemWidth(75.0f);
            ImGui::DragFloat("缩放", &weaponScale_, 0.01f, 0.1f, 3.0f);
            ImGui::SameLine();
            if (ImGui::SmallButton("重置武器姿态")) {
                weaponLocalPos_ = glm::vec3(0.0f);
                weaponLocalEulerDeg_ = glm::vec3(0.0f);
                weaponScale_ = 1.0f;
            }
        }

        bool resyncFx = false;
        resyncFx |= ImGui::Checkbox("技能多特效同播", &multiSkillLayerSync_);
        ImGui::SameLine();
        resyncFx |= ImGui::Checkbox("自动加载*_asset召唤", &autoLoadAssetVfxNames_);
        ImGui::SameLine();
        resyncFx |= ImGui::Checkbox("无配表动作自适应待机特效", &idleBuffLayerActive_);
        if (resyncFx) syncSkillAndIdleLayersForCurrentAnim();

        ImGui::SameLine();
        if (ImGui::Checkbox("角色VFX部件", &charVfxPartVisible_)) {
            for (auto& m : character_.meshes) {
                if (containsCaseInsensitive(m.name, "vfx")) m.visible = charVfxPartVisible_;
            }
        }

        if (ImGui::SmallButton("Preset: 武器火焰Buff")) applyBuffPreset(1);
        ImGui::SameLine();
        if (ImGui::SmallButton("Preset: 潜能头环+VFX部件")) applyBuffPreset(2);
        ImGui::SameLine();
        if (ImGui::SmallButton("Preset: 休闲待机Sp01")) applyBuffPreset(3);
        ImGui::SameLine();
        if (ImGui::SmallButton("清空待机/Buff层")) applyBuffPreset(0);
    }

    ImGui::Separator();

    // Two-column Blender Action -> VFX browser
    const float leftW = std::max(220.0f, ImGui::GetContentRegionAvail().x * 0.45f);
    ImGui::BeginChild("##AnimClipListCol", ImVec2(leftW, 0.0f), true);
    ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "角色动作库（点击切换动作并高亮其特效）");
    ImGui::SetNextItemWidth(-1.0f);
    ImGui::InputTextWithHint("##AnimFilter", "[筛选] 输入动作名称关键词...", animFilterBuf_.data(), animFilterBuf_.size());

    const char* catNames[] = {"全部", "普攻", "战技", "连携", "终结", "其他"};
    for (int ci = 0; ci < 6; ++ci) {
        if (ci > 0) ImGui::SameLine();
        if (animCategoryFilter_ == ci) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.50f, 0.78f, 1.0f));
        if (ImGui::SmallButton(catNames[ci])) animCategoryFilter_ = ci;
        if (animCategoryFilter_ == ci) ImGui::PopStyleColor();
    }
    ImGui::Separator();

    std::string activeClipName;
    if (character_.activeAnimIndex >= 0 &&
        static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
        activeClipName = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)].name;
    }

    for (std::size_t ai = 0; ai < character_.animations.size(); ++ai) {
        const auto& clip = character_.animations[ai];
        if (!containsCaseInsensitive(clip.name, animFilterBuf_.data())) continue;
        const std::string low = toLowerCopy(clip.name);
        if (animCategoryFilter_ == 1 && low.find("attack") == std::string::npos) continue;
        if (animCategoryFilter_ == 2 && low.find("normal_skill") == std::string::npos) continue;
        if (animCategoryFilter_ == 3 && low.find("combo") == std::string::npos) continue;
        if (animCategoryFilter_ == 4 && low.find("ultimate") == std::string::npos) continue;
        if (animCategoryFilter_ == 5 && (low.find("attack") != std::string::npos ||
            low.find("normal_skill") != std::string::npos || low.find("combo") != std::string::npos ||
            low.find("ultimate") != std::string::npos)) continue;

        const auto matches = SkillTimelineLoader::findSkillEventsForAnim(skillTimeline_, clip.name);
        const bool isSel = (character_.activeAnimIndex == static_cast<std::int32_t>(ai));
        std::string rowText = clip.name + "  (" + std::to_string(static_cast<int>(std::lround(clip.duration * 30.0f))) + "f)";
        if (!matches.empty()) rowText += "  [调用 " + std::to_string(matches.size()) + " 特效]";
        if (ImGui::Selectable((rowText + "##anim" + std::to_string(ai)).c_str(), isSel)) {
            character_.activeAnimIndex = static_cast<std::int32_t>(ai);
            timelineDuration_ = std::max(1.5f, clip.duration);
            timelineSec_ = 0.0f;
            resetTemporalPlaybackState();
            if (!matches.empty()) {
                skillTimeline_.activeEntryIndex = matches[0].first;
                if (matches[0].second >= 0) {
                    skillTimeline_.activeEventIndex = matches[0].second;
                    applyActiveSkillEvent();
                } else {
                    syncSkillAndIdleLayersForCurrentAnim();
                }
            } else {
                syncSkillAndIdleLayersForCurrentAnim();
            }
        }
    }
    ImGui::EndChild();

    ImGui::SameLine();

    ImGui::BeginChild("##AnimSkillVfxCol", ImVec2(0.0f, 0.0f), true);
    ImGui::TextColored(ImVec4(1.0f, 0.78f, 0.35f, 1.0f), "动作对应的技能与触发特效明细");
    ImGui::Checkbox("仅显示当前动作关联的特效", &skillOnlyForCurrentAnim_);
    if (skillTimeline_.valid()) {
        ImGui::SameLine();
        if (ImGui::SmallButton("[保存] 动作触发配置 JSON...")) {
            fs::path outJson;
            if (UiPlatform::pickSaveFileDialog("保存 EFF 动作触发配置 JSON", "JSON (*.json)", "*.json",
                "E:/EIEM_Workspace/laevat_workbench/custom_triggers.skill.json", outJson)) {
                std::string err;
                if (SkillTimelineLoader::saveEffTriggerPreset(skillTimeline_, outJson, err)) {
                    statusMessage_ = "已保存动作触发 JSON：" + outJson.string();
                } else {
                    statusMessage_ = "保存失败：" + err;
                }
            }
        }
    }
    ImGui::Separator();

    if (!skillTimeline_.valid()) {
        ImGui::TextDisabled("未加载技能/动作时间轴 JSON（例如 laevat_all_skills.json）。");
    } else {
        for (std::size_t ei = 0; ei < skillTimeline_.entries.size(); ++ei) {
            const auto& entry = skillTimeline_.entries[ei];
            if (skillOnlyForCurrentAnim_ && !activeClipName.empty() &&
                !containsCaseInsensitive(entry.animName, activeClipName) &&
                !containsCaseInsensitive(activeClipName, entry.animName) &&
                !containsCaseInsensitive(entry.skillId, activeClipName)) {
                continue;
            }
            const bool isCurEntry = (static_cast<int>(ei) == skillTimeline_.activeEntryIndex);
            const std::string hdr = entry.skillId + " -> " + entry.animName +
                                    " (" + std::to_string(entry.effectActions.size()) + "个特效)";
            if (ImGui::TreeNodeEx(hdr.c_str(), isCurEntry ? ImGuiTreeNodeFlags_DefaultOpen : 0)) {
                for (std::size_t ai = 0; ai < entry.effectActions.size(); ++ai) {
                    const auto& evItem = entry.effectActions[ai];
                    const bool isCurEvt = (isCurEntry && static_cast<int>(ai) == skillTimeline_.activeEventIndex);
                    ImGui::PushID(static_cast<int>(ai));
                    if (isCurEvt) ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.24f, 0.52f, 0.78f, 1.0f));
                    const std::string btnLbl = (evItem.effectName.empty() ? "未命名特效" : evItem.effectName) +
                        "  [" + std::to_string(evItem.startFrame) + "~" + std::to_string(evItem.endFrame) + "f | 挂点:" +
                        (evItem.mountPointName.empty() ? "Root" : evItem.mountPointName) + "]";
                    if (ImGui::Button(btnLbl.c_str())) {
                        skillTimeline_.activeEntryIndex = static_cast<std::int32_t>(ei);
                        skillTimeline_.activeEventIndex = static_cast<std::int32_t>(ai);
                        applyActiveSkillEvent();
                        timelineSec_ = evItem.startSec();
                        resetTemporalPlaybackState();
                    }
                    if (isCurEvt) ImGui::PopStyleColor();
                    ImGui::PopID();
                }
                ImGui::TreePop();
            }
        }

        // Editable active event window
        if (skillTimeline_.activeEntryIndex >= 0 &&
            static_cast<std::size_t>(skillTimeline_.activeEntryIndex) < skillTimeline_.entries.size()) {
            auto& entry = skillTimeline_.entries[static_cast<std::size_t>(skillTimeline_.activeEntryIndex)];
            if (skillTimeline_.activeEventIndex >= 0 &&
                static_cast<std::size_t>(skillTimeline_.activeEventIndex) < entry.effectActions.size()) {
                auto& evMut = entry.effectActions[static_cast<std::size_t>(skillTimeline_.activeEventIndex)];
                ImGui::Separator();
                ImGui::TextColored(ImVec4(0.55f, 0.92f, 0.65f, 1.0f), "当前触发时机微调：%s", evMut.effectName.c_str());
                bool updated = false;
                updated |= ImGui::DragInt("触发开始帧", &evMut.startFrame, 1, 0, 600);
                updated |= ImGui::DragInt("提前结束帧", &evMut.endFrame, 1, evMut.startFrame, 800);
                updated |= ImGui::Checkbox("随角色动作结束强行释放特效", &evMut.releaseByAction);
                updated |= ImGui::DragFloat("动作播放倍率", &entry.speed, 0.05f, 0.1f, 4.0f);
                updated |= ImGui::DragFloat3("局部偏移 Offset", glm::value_ptr(evMut.positionOffset), 0.02f);
                updated |= ImGui::DragFloat3("局部旋转 Euler", glm::value_ptr(evMut.rotationOffsetEuler), 1.0f);
                if (updated) {
                    applyActiveSkillEvent();
                }
            }
        }
    }
    ImGui::EndChild();
}

void WorkbenchApp::drawTimelineAreaContent(WorkspaceArea& /*area*/) {
    if (ImGui::Button(playing_ ? "暂停" : "播放")) playing_ = !playing_;
    ImGui::SameLine();
    if (ImGui::Button("归零")) {
        timelineSec_ = 0.0f;
        resetTemporalPlaybackState();
    }
    ImGui::SameLine();
    ImGui::Checkbox("循环播放", &looping_);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(75.0f);
    ImGui::DragFloat("倍速", &playbackSpeed_, 0.05f, 0.05f, 4.0f);
    ImGui::SameLine();
    ImGui::SetNextItemWidth(90.0f);
    ImGui::DragFloat("总时长(s)", &timelineDuration_, 0.1f, 0.5f, 60.0f);
    ImGui::SameLine();
    if (hasPackage_) {
        ImGui::Checkbox("原生动画(.anim)", &package_.applyEffectAnim);
        ImGui::SameLine();
    }
    ImGui::Text("时间：%.2fs / %.2fs（第 %d 帧 @30fps）",
        timelineSec_, timelineDuration_, static_cast<int>(std::lround(timelineSec_ * 30.0f)));

    // Interactive Scrubber bar
    const float trackAvailW = std::max(140.0f, ImGui::GetContentRegionAvail().x);
    const ImVec2 rulerP0 = ImGui::GetCursorScreenPos();
    const float rulerH = 24.0f;
    ImDrawList* dl = ImGui::GetWindowDrawList();
    dl->AddRectFilled(rulerP0, ImVec2(rulerP0.x + trackAvailW, rulerP0.y + rulerH), IM_COL32(34, 38, 46, 255), 3.0f);
    const int ticks = std::max(2, static_cast<int>(std::ceil(timelineDuration_ * 2.0f)));
    for (int t = 0; t <= ticks; ++t) {
        const float sec = static_cast<float>(t) * 0.5f;
        if (sec > timelineDuration_) break;
        const float x = rulerP0.x + (sec / std::max(0.01f, timelineDuration_)) * trackAvailW;
        dl->AddLine(ImVec2(x, rulerP0.y + rulerH - 8.0f), ImVec2(x, rulerP0.y + rulerH), IM_COL32(150, 160, 180, 200));
        if ((t % 2) == 0) {
            char buf[32]{};
            std::snprintf(buf, sizeof(buf), "%.0fs/%df", sec, static_cast<int>(std::lround(sec * 30.0f)));
            dl->AddText(ImVec2(x + 2.0f, rulerP0.y + 2.0f), IM_COL32(185, 195, 210, 220), buf);
        }
    }
    const float headX = rulerP0.x + std::clamp(timelineSec_ / std::max(0.01f, timelineDuration_), 0.0f, 1.0f) * trackAvailW;
    dl->AddLine(ImVec2(headX, rulerP0.y), ImVec2(headX, rulerP0.y + rulerH), IM_COL32(255, 95, 95, 255), 2.5f);
    ImGui::SetCursorScreenPos(rulerP0);
    ImGui::InvisibleButton("##ScrubRuler", ImVec2(trackAvailW, rulerH));
    if (ImGui::IsItemActive()) {
        const float rel = std::clamp((ImGui::GetIO().MousePos.x - rulerP0.x) / trackAvailW, 0.0f, 1.0f);
        timelineSec_ = rel * timelineDuration_;
        resetTemporalPlaybackState();
    }

    ImGui::BeginChild("##TrackBars", ImVec2(-1.0f, 0.0f), true);
    const float innerW = std::max(100.0f, ImGui::GetContentRegionAvail().x - 8.0f);

    if (character_.valid() && character_.activeAnimIndex >= 0 &&
        static_cast<std::size_t>(character_.activeAnimIndex) < character_.animations.size()) {
        const auto& clip = character_.animations[static_cast<std::size_t>(character_.activeAnimIndex)];
        const std::string lbl = "[角色动作] " + clip.name;
        bool clicked = false;
        drawTimelineBarItem(lbl.c_str(), 0.0f, clip.duration, timelineDuration_, innerW, IM_COL32(215, 132, 48, 225), &clicked);
        if (clicked) addFloatingOrDockedArea(EditorType::CharacterAction, 0);
    }

    if (const auto* entry = skillTimeline_.activeEntry()) {
        for (std::size_t ai = 0; ai < entry->effectActions.size(); ++ai) {
            const auto& evt = entry->effectActions[ai];
            const bool active = (static_cast<int>(ai) == skillTimeline_.activeEventIndex);
            const std::string lbl = "[技能调用] " + evt.effectName +
                (evt.mountPointName.empty() ? "" : (" @" + evt.mountPointName));
            bool clicked = false;
            drawTimelineBarItem(lbl.c_str(), evt.startSec(), evt.endSec(), timelineDuration_, innerW,
                active ? IM_COL32(60, 178, 220, 235) : IM_COL32(48, 108, 138, 190), &clicked);
            if (clicked) {
                skillTimeline_.activeEventIndex = static_cast<std::int32_t>(ai);
                applyActiveSkillEvent();
            }
        }
    }

    for (std::size_t li = 0; li < overlayLayers_.size(); ++li) {
        const auto& layer = overlayLayers_[li];
        if (!layer.enabled || !layer.pkg) continue;
        const float stSec = std::max(0.0f, layer.triggerOffsetSec);
        const float enSec = (layer.triggerEndSec > stSec) ? layer.triggerEndSec : timelineDuration_;
        const ImU32 barCol = (layer.category == "idle_buff") ? IM_COL32(215, 165, 58, 220) :
                             (layer.category == "summon") ? IM_COL32(68, 195, 130, 220) :
                             IM_COL32(64, 175, 195, 200);
        const std::string lbl = "[" + std::string(layer.category == "idle_buff" ? "待机/Buff" :
                                                  layer.category == "summon" ? "召唤/联动" :
                                                  layer.category == "skill" ? "同播图层" : "手动叠加") +
                                "] " + layer.label + "##ovt" + std::to_string(li);
        bool clicked = false;
        drawTimelineBarItem(lbl.c_str(), stSec, enSec, timelineDuration_, innerW, barCol, &clicked);
        if (clicked) {
            promoteLayerToPrimary(li);
            break;
        }
    }

    const float trigOff = character_.valid() ? character_.triggerOffsetSec : 0.0f;
    const float logicOff = (hasPackage_ && package_.applyLogicDelay && package_.effectSetting.present)
        ? package_.effectSetting.delay : 0.0f;
    if (hasPackage_) {
        for (std::size_t i = 0; i < package_.nodes.size(); ++i) {
            const auto& n = package_.nodes[i];
            if (n.deletedInEdit || !n.hasParticleSystem) continue;
            const float st = trigOff + logicOff + n.particleSystem.startDelay;
            const float en = st + n.particleSystem.lengthInSec;
            const bool active = (static_cast<std::int32_t>(i) == selectedNodeIndex_);
            const std::string lbl = "[发射器] " + n.name;
            bool clicked = false;
            drawTimelineBarItem(lbl.c_str(), st, en, timelineDuration_, innerW,
                active ? IM_COL32(138, 92, 230, 235) : IM_COL32(82, 86, 104, 170), &clicked);
            if (clicked) selectedNodeIndex_ = static_cast<std::int32_t>(i);
        }
    }
    ImGui::EndChild();
}

void WorkbenchApp::drawAssetImporterBuildAreaContent(WorkspaceArea& area) {
    scanWorkspaceAssets();

    if (ImGui::BeginTabBar("##ImporterTabs")) {
        auto tabFlags = [&](int idx) {
            return (area.importerTab == idx) ? ImGuiTabItemFlags_SetSelected : 0;
        };

        if (ImGui::BeginTabItem("游戏直接导入 / 本地打开", nullptr, tabFlags(0))) {
            area.importerTab = 0;

            ImGui::TextColored(ImVec4(0.45f, 0.85f, 1.0f, 1.0f), "第一步：从《终末地》游戏包搜索并一键导出特效 (.efffx)");
            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 110.0f);
            ImGui::InputText("游戏根目录", gameDirBuf_.data(), gameDirBuf_.size());
            ImGui::SameLine();
            if (ImGui::Button("浏览游戏##PickGame")) {
                fs::path picked;
                if (UiPlatform::pickFolderDialog("选择《明日方舟：终末地》游戏目录", gameDirBuf_.data(), picked)) {
                    std::snprintf(gameDirBuf_.data(), gameDirBuf_.size(), "%s", picked.string().c_str());
                }
            }

            ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 110.0f);
            ImGui::InputText("导出输出到", exportTargetRootBuf_.data(), exportTargetRootBuf_.size());
            ImGui::SameLine();
            if (ImGui::Button("浏览导出##PickOut")) {
                fs::path picked;
                if (UiPlatform::pickFolderDialog("选择解包导出保存文件夹", exportTargetRootBuf_.data(), picked)) {
                    std::snprintf(exportTargetRootBuf_.data(), exportTargetRootBuf_.size(), "%s", picked.string().c_str());
                }
            }

            ImGui::SetNextItemWidth(220.0f);
            ImGui::InputTextWithHint("##GameFxSearch", "关键词（如 laevat / atk / slash）", gameFilterBuf_.data(), gameFilterBuf_.size());
            ImGui::SameLine();
            if (ImGui::Button("[搜索] 检索游戏特效")) {
                queryGamePrefabs();
            }
            ImGui::SameLine();
            if (ImGui::Button("[导出] 一键导出选中并打开")) {
                exportSelectedGamePrefabs(/*autoOpenFirst=*/true);
            }
            if (!gameImportStatus_.empty()) {
                ImGui::TextWrapped("%s", gameImportStatus_.c_str());
            }

            if (!gamePrefabResults_.empty()) {
                ImGui::BeginChild("##GamePrefabList", ImVec2(-1.0f, 140.0f), true);
                for (std::size_t i = 0; i < gamePrefabResults_.size(); ++i) {
                    auto& item = gamePrefabResults_[i];
                    ImGui::PushID(static_cast<int>(i));
                    ImGui::Checkbox("", &item.selected);
                    ImGui::SameLine();
                    ImGui::Text("%s", item.displayName.c_str());
                    if (item.alreadyExported) {
                        ImGui::SameLine();
                        if (ImGui::SmallButton("直接打开")) openPackage(item.exportedDir);
                    }
                    ImGui::SameLine();
                    ImGui::TextDisabled("%s", item.containerPath.c_str());
                    ImGui::PopID();
                }
                ImGui::EndChild();
            }

            ImGui::Separator();
            ImGui::TextColored(ImVec4(0.58f, 0.94f, 0.68f, 1.0f), "本地已解包工作区快速打开（%zu 个特效包 / %zu 个角色）",
                discoveredWorkspaceEffects_.size(), discoveredCharEffs_.size());
            if (ImGui::Button("刷新工作区列表")) {
                scannedWorkspaceEffs_ = false;
                scanWorkspaceAssets();
            }
            ImGui::SameLine();
            if (ImGui::Button("选择本地 .efffx 目录...")) {
                fs::path picked;
                if (UiPlatform::pickFolderDialog("打开特效包 (.efffx)", "E:/EIEM_Workspace", picked)) openPackage(picked);
            }
            ImGui::SameLine();
            if (ImGui::Button("选择本地角色 .eff...")) {
                fs::path picked;
                if (UiPlatform::pickFolderDialog("打开角色目录 (.eff)", "E:/EIEM_Workspace", picked)) openCharacterPackage(picked);
            }

            ImGui::BeginChild("##LocalWsList", ImVec2(-1.0f, 0.0f), true);
            for (const auto& fxPath : discoveredWorkspaceEffects_) {
                const bool cur = hasPackage_ && package_.rootDir.lexically_normal() == fxPath.lexically_normal();
                if (ImGui::Selectable(("[特效] " + fxPath.filename().string() + "##" + fxPath.string()).c_str(), cur)) {
                    openPackage(fxPath);
                }
            }
            for (const auto& chPath : discoveredCharEffs_) {
                if (ImGui::Selectable(("[角色] " + chPath.filename().string() + "##" + chPath.string()).c_str())) {
                    openCharacterPackage(chPath);
                }
            }
            ImGui::EndChild();
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("材质贴图反查", nullptr, tabFlags(1))) {
            area.importerTab = 1;
            if (!hasPackage_) {
                ImGui::TextDisabled("请先打开一个 .efffx 特效包以查看其所有材质、贴图与引用关系。");
            } else {
                ImGui::Text("点击任意材质，即可查看它被哪些发射器节点引用，以及使用了哪些贴图与 Shader。");
                if (!reverseLookupMaterialId_.empty()) {
                    ImGui::SameLine();
                    if (ImGui::SmallButton("清除定位过滤")) reverseLookupMaterialId_.clear();
                }
                ImGui::BeginChild("##MatReverseList", ImVec2(-1.0f, 0.0f), true);
                for (std::size_t mi = 0; mi < package_.materials.size(); ++mi) {
                    const auto& mat = package_.materials[mi];
                    if (!reverseLookupMaterialId_.empty() && mat.identity != reverseLookupMaterialId_) continue;
                    const bool open = ImGui::TreeNodeEx((mat.name + "  [Queue=" + std::to_string(mat.renderQueue) + "]##m" + std::to_string(mi)).c_str(),
                        reverseLookupMaterialId_ == mat.identity ? ImGuiTreeNodeFlags_DefaultOpen : 0);
                    if (ImGui::IsItemClicked()) selectedMaterialIndex_ = static_cast<std::int32_t>(mi);
                    if (open) {
                        ImGui::TextDisabled("Shader：%s", mat.shaderIdentity.c_str());
                        ImGui::Text("引用此材质的节点：");
                        int refCount = 0;
                        for (std::size_t ni = 0; ni < package_.nodes.size(); ++ni) {
                            const auto& n = package_.nodes[ni];
                            if (n.deletedInEdit) continue;
                            bool uses = false;
                            for (const auto& id : n.particleRenderer.materialIdentities) if (id == mat.identity) uses = true;
                            for (const auto& id : n.staticMaterialIdentities) if (id == mat.identity) uses = true;
                            if (!uses) continue;
                            ++refCount;
                            ImGui::SameLine();
                            if (ImGui::SmallButton((n.name + "##sel" + std::to_string(ni)).c_str())) {
                                selectedNodeIndex_ = static_cast<std::int32_t>(ni);
                            }
                        }
                        if (refCount == 0) {
                            ImGui::SameLine();
                            ImGui::TextDisabled("（无活动节点引用）");
                        }
                        for (const auto& tp : mat.texProps) {
                            std::string texInfo = tp.textureIdentity;
                            VkDescriptorSet thumbDs = VK_NULL_HANDLE;
                            if (auto tit = package_.textureIndexById.find(tp.textureIdentity); tit != package_.textureIndexById.end()) {
                                const auto& tx = package_.textures[tit->second];
                                texInfo = tx.name + " (" + std::to_string(tx.width) + "x" + std::to_string(tx.height) + ")";
                                if (tit->second < packageTexThumbs_.size()) thumbDs = packageTexThumbs_[tit->second];
                            }
                            if (thumbDs != VK_NULL_HANDLE) {
                                ImGui::Image(reinterpret_cast<ImTextureID>(thumbDs), ImVec2(28.0f, 28.0f));
                                ImGui::SameLine();
                            }
                            ImGui::BulletText("%s：%s", tp.name.c_str(), texInfo.c_str());
                        }
                        ImGui::TreePop();
                    }
                }
                ImGui::EndChild();
            }
            ImGui::EndTabItem();
        }

        if (ImGui::BeginTabItem("修改清单与打包导出", nullptr, tabFlags(2))) {
            area.importerTab = 2;
            if (!hasPackage_) {
                ImGui::TextDisabled("未打开特效包，无法查看改动清单。");
            } else {
                const auto diffs = hasBaseline_
                    ? history_.diff(EditHistory::capture(baselinePackage_), EditHistory::capture(package_), package_)
                    : std::vector<PackageDiffEntry>{};

                if (ImGui::Button("撤销 (Ctrl+Z)", ImVec2(110, 0))) undoEdit();
                ImGui::SameLine();
                if (ImGui::Button("重做 (Ctrl+Y)", ImVec2(110, 0))) redoEdit();
                ImGui::SameLine();
                if (ImGui::Button("保存到本地")) saveCurrentPackage();
                ImGui::SameLine();
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.18f, 0.45f, 0.28f, 1.0f));
                if (ImGui::Button("打包导出游戏 EFF Mod")) buildEffBundle();
                ImGui::PopStyleColor();

                if (!lastBuiltOutputDir_.empty() && fs::exists(lastBuiltOutputDir_)) {
                    ImGui::SameLine();
                    if (ImGui::Button("打开原生构建目录")) UiPlatform::openFolderInExplorer(lastBuiltOutputDir_);
                }
                if (!lastBuiltFormat3ModDir_.empty() && fs::exists(lastBuiltFormat3ModDir_)) {
                    ImGui::SameLine();
                    if (ImGui::Button("打开 Format 3 Mod (mod.ini)")) UiPlatform::openFolderInExplorer(lastBuiltFormat3ModDir_);
                }

                if (!buildLogSummary_.empty()) {
                    ImGui::TextWrapped("%s", buildLogSummary_.c_str());
                }

                ImGui::Separator();
                ImGui::Text("相比导入原版共有 %zu 项修改：", diffs.size());
                ImGui::BeginChild("##DiffListChild", ImVec2(-1.0f, 0.0f), true);
                for (const auto& d : diffs) {
                    ImGui::BulletText("[%s] %s -> %s", d.category.c_str(), d.target.c_str(), d.detail.c_str());
                }
                if (diffs.empty()) {
                    ImGui::TextDisabled("当前未修改任何属性，您可以直接调参、Shift+D 复制或 X 删除发射器后在此处预览对比并导出。");
                }
                ImGui::EndChild();
            }
            ImGui::EndTabItem();
        }
        ImGui::EndTabBar();
    }
    area.importerTab = -1; // Clear forced tab selection after initial focus
}

} // namespace ev
