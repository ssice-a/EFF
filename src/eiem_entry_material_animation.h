#pragma once
#include "eiem_demand_material_assembly.h"
namespace Entry {
// Included inside namespace Entry after RuntimeShapes and native owner helpers.
// Layer 2 producer for RendererCompositor: evaluates authored material animation
// tracks and directional/mask dissolve transitions, submitting declarative
// MaterialAnimLayer updates to RendererCompositor (zero direct Renderer hooks).

namespace RuntimeMaterials {
using UnityApi::Ref;
using UnityApi::Call;
using UnityApi::Scalar;
using Components = std::array<float, 4>;
using Samples = std::map<std::string, double>;

struct MaterialChannel {
  std::string driver, input;
  bool sampled = false;
  std::set<std::string> dependencies;
};
struct Property {
  std::string kind, name;
  int id = 0;
  std::map<unsigned, MaterialChannel> channels;
};
struct Dissolve {
  struct Cutoff {
    int positionId = 0, directionId = 0;
    float position = 0.f;
    Components direction{};
  };
  std::shared_ptr<const EiemControlRenderRules::Dissolve> profile;
  Ref texture;
  int progress = 0, mask = 0;
  std::vector<std::pair<int, float>> floats;
  std::vector<std::pair<int, Components>> colors;
  std::optional<Cutoff> cutoff;
  float amount = 0.f;
  bool target = false;
  bool requiresBaseShader = false;
  uint64_t revision = 0, rulesRevision = 0;
  double maskWait = 0.0;
  bool WaitingForMask() const noexcept { return !profile->texture.empty() && !texture.Get(); }
};
struct PendingDefinition {
  std::map<std::string, Property> properties;
  std::string part;
  bool scoped = false;
};
struct Bound {
  std::unique_ptr<PendingDefinition> pendingDefinition;
  Ref renderer, rendererGo, mesh, sourceMaterial, visibilityOwner;
  std::string package, marker, material;
  std::vector<Property> properties;
  Samples lastValues;
  std::vector<std::shared_ptr<EiemAnimationSamples::Owner>> sampleOwners;
  uint64_t definitionRevision = 0;
  uint64_t lastCheckedStateRev = ~uint64_t(0);
  uint64_t lastInactiveRev = ~uint64_t(0);
  int nextInactiveProbeFrame = -1;
  bool installed = false, suspended = false;
  ULONGLONG observeAt = 0;
  bool observed = false;
  std::optional<Dissolve> dissolve;
  bool transient = false;
};

std::unordered_map<void*, Bound> bound;
bool enabled = false;
uint64_t revision = 0;
std::set<void*> dissolving;

struct DissolveTextureLease {
  FullResourceReload::Lease lease;
  uint64_t revision = 0;
  ULONGLONG lastUsed = 0;
};
std::map<std::string, DissolveTextureLease> dissolveTextures;
Ref dissolveTextureType;

size_t BoundCount() noexcept { return bound.size(); }
size_t DissolveTextureCount() noexcept { return dissolveTextures.size(); }

void CancelDissolve(void* renderer) noexcept;

bool Channel(const std::string& package, const std::string& variable, double& value) {
  auto channels = RuntimeControls::continuousChannels.find(package);
  bool continuous = channels != RuntimeControls::continuousChannels.end() && channels->second.count(variable);
  if (!continuous && !RuntimeControls::AnimationScalarSample(package, variable)) return false;
  value = RuntimeControls::EffectiveValues(package).at(variable);
  return true;
}

Samples Current(const Bound& b) {
  Samples samples;
  if (active && !b.suspended && b.definitionRevision == RuntimeControls::revision) {
    for (const auto& property : b.properties) {
      for (const auto& [component, channel] : property.channels) {
        double value = 0.0;
        if (channel.sampled) {
          auto sampled = RuntimeControls::AnimationScalarSample(b.package, channel.input);
          if (!sampled) continue;
          value = *sampled;
        } else if (const auto tween = RuntimeControls::MaterialTweenValue(b.package, channel.driver)) {
          value = *tween;
        } else if (!Channel(b.package, channel.input, value)) {
          continue;
        }
        if (std::isfinite(value) && std::abs(value) <= FLT_MAX) {
          samples.emplace(channel.driver, value);
        }
      }
    }
  }
  return samples;
}

void InvalidateSampleCheck(Bound& b) {
  b.lastCheckedStateRev = b.lastInactiveRev = ~uint64_t(0);
  b.nextInactiveProbeFrame = -1;
}

void Stop(Bound& b) {
  void* r = b.renderer.Get();
  if (r) RendererCompositor::ClearMaterialAnimLayer(r);
  b.installed = false;
  b.lastValues.clear();
  InvalidateSampleCheck(b);
}

void SubmitLayer2(Bound& b, Samples samples) {
  // Dissolve setup, cancellation and mask completion also submit directly,
  // without a control revision change. Only Frame can certify a steady sample.
  InvalidateSampleCheck(b);
  void* r = b.renderer.Get();
  if (!r || !UnityApi::Alive(r)) {
    b.installed = false;
    b.lastValues.clear();
    return;
  }
  if (void* adopted = RendererCompositor::CurrentLayer2BaseMaterial(r);
      UnityApi::Alive(adopted) && adopted != b.sourceMaterial.Get()) {
    b.sourceMaterial = Ref::Make(adopted, false);
  }
  RendererCompositor::MaterialAnimLayer l2;
  l2.expectedSourceMaterial = b.sourceMaterial;

  for (const auto& property : b.properties) {
    Components values{};
    uint8_t mask = 0;
    for (const auto& c : property.channels) {
      auto sample = samples.find(c.second.driver);
      if (sample == samples.end()) continue;
      const double value = sample->second;
      Require(std::isfinite(value) && std::abs(value) <= FLT_MAX, "material property exceeds float range");
      values[c.first] = float(value);
      mask |= uint8_t(1u << c.first);
    }
    if (!mask) continue;
    if (property.kind == "FLOAT") {
      EiemRender::UpsertFloatSorted(l2.animFloats, property.id, values[0]);
    } else {
      EiemRender::VecPropOverride ov{};
      ov.mask = mask;
      ov.colorMask = (property.kind == "COLOR") ? mask : 0u;
      for (int i = 0; i < 4; ++i) ov.values[i] = values[i];
      EiemRender::MergeVecSorted(l2.animVecs, property.id, ov);
    }
  }

  if (b.dissolve) {
    const auto& d = *b.dissolve;
    l2.hasDissolve = true;
    l2.dissolveWaitingForMask = d.WaitingForMask();
    l2.dissolveRequiresBaseShader = d.requiresBaseShader;
    l2.dissolveVisible = !d.WaitingForMask() || d.amount > 0.f;
    if (!l2.dissolveWaitingForMask) {
      l2.dissolveKeyword = d.profile->keyword;
      for (const auto& [id, fv] : d.floats) EiemRender::UpsertFloatSorted(l2.dissolveFloats, id, fv);
      EiemRender::UpsertFloatSorted(l2.dissolveFloats, d.progress, d.profile->Value(d.amount));
      if (d.cutoff) {
        const auto& cutoff = *d.cutoff;
        EiemRender::UpsertFloatSorted(l2.dissolveFloats, cutoff.positionId, cutoff.position);
        EiemRender::VecPropOverride dirOv{};
        dirOv.mask = 0x0Fu;
        dirOv.colorMask = 0x00u;
        for (int i = 0; i < 4; ++i) dirOv.values[i] = cutoff.direction[i];
        EiemRender::MergeVecSorted(l2.dissolveVecs, cutoff.directionId, dirOv);
      }
      for (const auto& [id, color] : d.colors) {
        EiemRender::VecPropOverride colOv{};
        colOv.mask = 0x0Fu;
        colOv.colorMask = 0x0Fu;
        for (int i = 0; i < 4; ++i) colOv.values[i] = color[i];
        EiemRender::MergeVecSorted(l2.dissolveVecs, id, colOv);
      }
      if (d.texture.Get()) {
        l2.dissolveTexId = d.mask;
        l2.dissolveTexture = d.texture;
      }
    }
  }

  if (l2.Empty()) {
    RendererCompositor::ClearMaterialAnimLayer(r);
    b.installed = false;
    b.lastValues.clear();
  } else {
    RendererCompositor::SetMaterialAnimLayer(r, l2);
    b.installed = true;
    b.lastValues = std::move(samples);
  }
}

bool SampleCutoff(void* renderer, Dissolve& dissolve, void* meshHint = nullptr) {
  if (!dissolve.cutoff) return true;
  const auto& recipe = *dissolve.profile->cutoff;
  auto readL2W = [&](void* tr, std::array<float, 16>& mat) -> bool {
    if (!UnityApi::Alive(tr)) return false;
    if (UnityApi::trLocalToWorldIcall) {
      Matrix4x4 m{};
      UnityApi::trLocalToWorldIcall(tr, &m);
      std::copy(m.m, m.m + 16, mat.begin());
      return true;
    }
    if (UnityApi::trLocalToWorld) {
      mat = Scalar<std::array<float, 16>>(UnityApi::trLocalToWorld, tr);
      return true;
    }
    return false;
  };
  std::array<double, 3> axis{recipe.axis[0], recipe.axis[1], recipe.axis[2]};
  std::array<float, 16> rendererMatrix{};
  bool hasRendererMatrix = false;
  if (!recipe.worldSpace) {
    auto transform = Call(UnityApi::componentTransform, renderer);
    if (!readL2W(transform, rendererMatrix)) return false;
    hasRendererMatrix = true;
    axis = {};
    for (size_t row = 0; row < axis.size(); ++row)
      for (size_t column = 0; column < axis.size(); ++column)
        axis[row] += double(rendererMatrix[column * 4 + row]) * recipe.axis[column];
  }
  const double length = std::hypot(axis[0], axis[1], axis[2]);
  if (!(length > 0) || !std::isfinite(length)) return false;
  for (auto& component : axis) component /= length;
  struct Bounds { std::array<float, 3> center, extents; };
  double center = 0.0, radius = 0.0;
  auto projectWorldBounds = [&](const Bounds& bounds) {
    double c = 0.0, r = 0.0;
    for (size_t i = 0; i < 3; ++i) {
      if (!(bounds.extents[i] >= 0) || !std::isfinite(bounds.center[i]) || !std::isfinite(bounds.extents[i])) return false;
      c += double(bounds.center[i]) * axis[i];
      r += double(bounds.extents[i]) * std::abs(axis[i]);
    }
    if (!(r > 0)) return false;
    center = c; radius = r;
    return true;
  };
  auto projectLocalBounds = [&](const Bounds& lb, const std::array<float, 16>& m) {
    for (size_t i = 0; i < 3; ++i)
      if (!(lb.extents[i] >= 0) || !std::isfinite(lb.center[i]) || !std::isfinite(lb.extents[i])) return false;
    std::array<double, 3> wc{double(m[12]), double(m[13]), double(m[14])};
    for (size_t col = 0; col < 3; ++col)
      for (size_t row = 0; row < 3; ++row)
        wc[row] += double(m[col * 4 + row]) * double(lb.center[col]);
    double c = 0.0, r = 0.0;
    for (size_t i = 0; i < 3; ++i) c += wc[i] * axis[i];
    for (size_t col = 0; col < 3; ++col) {
      const double proj = double(m[col * 4 + 0]) * axis[0] + double(m[col * 4 + 1]) * axis[1] + double(m[col * 4 + 2]) * axis[2];
      r += std::abs(proj) * double(lb.extents[col]);
    }
    if (!(r > 0) || !std::isfinite(c) || !std::isfinite(r)) return false;
    center = c; radius = r;
    return true;
  };
  const auto bounds = Scalar<Bounds>(UnityApi::rendererBounds, renderer);
  bool valid = projectWorldBounds(bounds);
  if (!valid) {
    try {
      if (UnityApi::smrLocalBoundsGet && RuntimeShapes::RendererKind(renderer) == 137) {
        const auto lb = Scalar<Bounds>(UnityApi::smrLocalBoundsGet, renderer);
        void* spaceTr = UnityApi::smrRootBoneGet ? Call(UnityApi::smrRootBoneGet, renderer) : nullptr;
        if (!UnityApi::Alive(spaceTr) && UnityApi::componentTransform) spaceTr = Call(UnityApi::componentTransform, renderer);
        std::array<float, 16> sm{};
        if (readL2W(spaceTr, sm)) valid = projectLocalBounds(lb, sm);
      }
      if (!valid && UnityApi::meshBounds) {
        void* m = UnityApi::Alive(meshHint) ? meshHint : RuntimeShapes::SourceMesh(renderer);
        if (UnityApi::Alive(m)) {
          const auto mb = Scalar<Bounds>(UnityApi::meshBounds, m);
          if (!hasRendererMatrix && UnityApi::componentTransform)
            hasRendererMatrix = readL2W(Call(UnityApi::componentTransform, renderer), rendererMatrix);
          if (hasRendererMatrix) valid = projectLocalBounds(mb, rendererMatrix);
        }
      }
    } catch (...) {}
  }
  if (!valid) return false;
  const double paddedRadius = radius * (1.0 + 2.0 * recipe.padding);
  const double fraction = recipe.reverse ? 1.0 - dissolve.amount : dissolve.amount;
  const double position = center + (2.0 * fraction - 1.0) * paddedRadius;
  if (!(radius > 0) || !std::isfinite(position) || std::abs(position) > FLT_MAX) return false;
  dissolve.cutoff->position = float(position);
  dissolve.cutoff->direction = {float(axis[0]), float(axis[1]), float(axis[2]), 0.f};
  return true;
}

void Observe(Bound& b) {
  if (b.observed || GetTickCount64() < b.observeAt) return;
  b.observed = true;
  if (!settings.Get().detailedDiagnostics) return;
  auto player = RuntimeControls::animations.find(b.package);
  void* r = b.renderer.Get();
  const bool gameReplacing = RendererCompositor::IsGameReplacingSlot0(r);
  Log("[MATERIAL-ANIMATION-STATE] package=%s renderer=%p installed=%d sampleOwners=%zu outputs=%zu "
      "extOverride=%d gameReplacing=%d source=%p",
      b.package.c_str(), r, int(b.installed), b.sampleOwners.size(),
      player == RuntimeControls::animations.end() ? 0 : player->second.output.size(),
      int(RendererCompositor::HasExternalMaterialOverride(r)), int(gameReplacing), b.sourceMaterial.Get());
  if (!b.installed || !UnityApi::mpbGetVector || !UnityApi::Alive(r)) return;
  auto readback = UnityApi::NewPropertyBlock();
  RendererCompositor::ReadSlot0BlockRaw(r, readback.Get());
  void* cloned = gameReplacing ? UnityApi::GetSharedMaterial(r) : RendererCompositor::CurrentClonedMaterial(r);
  for (const auto& p : b.properties) {
    if (p.kind != "VECTOR" && p.kind != "COLOR") continue;
    int pid = p.id;
    void* args[] = {&pid};
    auto actual = Scalar<std::array<float, 4>>(UnityApi::mpbGetVector, readback.Get(), args);
    std::array<double, 4> wanted{};
    for (const auto& c : p.channels) {
      if (auto sample = b.lastValues.find(c.second.driver); sample != b.lastValues.end())
        wanted[c.first] = sample->second;
    }
    void* getter = p.kind == "COLOR" ? UnityApi::matGetColor : UnityApi::matGetVector;
    auto material = (getter && UnityApi::Alive(cloned))
                        ? Scalar<std::array<float, 4>>(getter, cloned, args)
                        : std::array<float, 4>{};
    Log("[MATERIAL-ANIMATION-VECTOR] package=%s renderer=%p property=%s wanted=(%.6g,%.6g,%.6g,%.6g) "
        "native=(%.6g,%.6g,%.6g,%.6g) material=(%.6g,%.6g,%.6g,%.6g) instance=%p donor=%p",
        b.package.c_str(), r, p.name.c_str(),
        wanted[0], wanted[1], wanted[2], wanted[3],
        actual[0], actual[1], actual[2], actual[3],
        material[0], material[1], material[2], material[3],
        cloned, b.sourceMaterial.Get());
  }
}

void ClearDefinition(Bound& b) {
  b.pendingDefinition.reset();
  b.properties.clear();
  b.sampleOwners.clear();
  b.definitionRevision = RuntimeControls::revision;
  Stop(b);
}

void Failed(Bound& b, const char* operation, const std::exception& e) noexcept {
  Log("[MATERIAL-ANIMATION-GAP] %s=%s", operation, e.what());
  try { ClearDefinition(b); }
  catch (const std::exception& error) { Log("[MATERIAL-ANIMATION-GAP] restore=%s", error.what()); }
}

void Forget(void* renderer) {
  dissolving.erase(renderer);
  auto it = bound.find(renderer);
  if (it == bound.end()) return;
  auto& b = it->second;
  if (!b.transient && b.renderer.Get() == renderer)
    RendererCompositor::RememberAnimationSource(renderer, b.mesh.Get(), b.sourceMaterial.Get(), b.definitionRevision);
  b.dissolve.reset();
  try { Stop(b); }
  catch (const std::exception& e) { Log("[MATERIAL-ANIMATION-GAP] forget=%s", e.what()); }
  bound.erase(it);
}

void Suspend(void* renderer) {
  auto it = bound.find(renderer);
  if (it == bound.end()) return;
  if (it->second.transient) { Forget(renderer); return; }
  dissolving.erase(renderer);
  it->second.dissolve.reset();
  it->second.suspended = true;
  try { Stop(it->second); }
  catch (const std::exception& e) { Failed(it->second, "suspend", e); }
}

void OnExternalSlotReplaced(void* renderer) noexcept {
  CancelDissolve(renderer);
}

std::set<std::tuple<uint64_t, std::string, std::string>> loggedSkippedMatProps;

std::vector<Property> Describe(void* material, std::map<std::string, Property> properties, const std::string& part) {
  std::vector<Property> result;
  for (auto& row : properties) {
    auto& property = row.second;
    const int pid = UnityApi::PropertyId(row.first);
    if (!UnityApi::MatHasPropertyId(material, pid) ||
        (property.kind != "FLOAT" && property.channels.size() < 4 &&
         (!UnityApi::mpbGetVector || !(property.kind == "COLOR" ? UnityApi::matGetColor : UnityApi::matGetVector)))) {
      if (loggedSkippedMatProps.size() > 512) loggedSkippedMatProps.clear();
      if (loggedSkippedMatProps.emplace(RuntimeControls::revision, part, row.first).second) {
        Log("[MATERIAL-ANIMATION-GAP] property=%s part=%s skipped=1", row.first.c_str(), part.c_str());
      }
      continue;
    }
    property.id = pid;
    result.push_back(std::move(property));
  }
  return result;
}

void Define(Bound& b, const Package& owner, std::vector<Property> properties) {
  std::vector<std::shared_ptr<EiemAnimationSamples::Owner>> owners;
  std::set<EiemAnimationSamples::Activity*> activities;
  for (const auto& clip : owner.shapeAnimations) {
    bool consumes = false;
    for (const auto& property : properties) {
      for (const auto& channel : property.channels) {
        consumes |= clip.second.tracks.count(channel.second.input) != 0;
        for (const auto& dep : channel.second.dependencies) consumes |= clip.second.tracks.count(dep) != 0;
      }
    }
    auto source = clip.second.sampleSource;
    if (consumes && source && source->activity && activities.insert(source->activity.get()).second) {
      owners.push_back(std::make_shared<EiemAnimationSamples::Owner>(source->activity));
    }
  }
  if (properties.empty()) Stop(b);
  // A control-only reload can map the same driver/value to another property
  // or component. Keep the old layer until its replacement is submitted.
  b.lastValues.clear();
  InvalidateSampleCheck(b);
  b.properties = std::move(properties);
  b.sampleOwners = std::move(owners);
  b.definitionRevision = RuntimeControls::revision;
}

// Only retire the binding owned by the departing lease. Forget also stops
// animation and dissolve, so a renderer-wide reset would affect a new owner.
void ForgetLazySource(void* renderer, void* source) {
  auto it = bound.find(renderer);
  if (it != bound.end() && it->second.renderer.Get() == renderer &&
      it->second.sourceMaterial.Get() == source)
    Forget(renderer);
}

bool HasScopedMaterialTag(void* source) {
  if (!UnityApi::matGetTag) return false;
  auto key = Ref::Make(il2cpp_string_new(EiemDemandMaterialAssembly::scopedMaterialTag), false);
  auto fallback = UnityApi::matGetTagWithDefault ? Ref::Make(il2cpp_string_new(""), false) : Ref{};
  bool searchFallbacks = false;
  void* args[] = {key.Get(), &searchFallbacks, fallback.Get()};
  return String(Call(UnityApi::matGetTag, source, args)) == "1";
}

void BindProperties(Bound& b, const Package& owner, void* source,
                    std::map<std::string, Property> properties, const std::string& part) {
  b.sourceMaterial = Ref::Make(source, false);
  auto definition = Describe(source, std::move(properties), part);
  b.observed = definition.empty();
  b.observeAt = definition.empty() ? 0 : (GetTickCount64() + 1000);
  Define(b, owner, std::move(definition));
  if (!b.properties.empty() && settings.Get().detailedDiagnostics) {
    Log("[MATERIAL-ANIMATION-BIND] package=%s part=%s properties=%zu rendererSlot=0 sharedMaterialUnchanged=1 renderer=%p",
        b.package.c_str(), part.c_str(), b.properties.size(), b.renderer.Get());
  }
}

// False indicates a retryable registration failure. An untracked material is complete.
bool Register(void* renderer, void* mesh, const RuntimeControls::Spec& spec) try {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialRegister);
  if (!enabled || spec.material.empty()) return true;
  const bool externallyReplaced =
      RendererCompositor::HasExternalMaterialOverride(renderer) ||
      RendererCompositor::IsGameReplacingSlot0(renderer);
  void* liveBase = externallyReplaced ? nullptr : RendererCompositor::UnwrappedBaseMaterial(renderer);
  auto prior = bound.find(renderer);
  if (prior != bound.end() && prior->second.suspended && RendererCompositor::IsGameReplacingMaterial(renderer, liveBase))
    liveBase = nullptr; // The suspended binding still owns its real source.
  if (prior != bound.end() && prior->second.renderer.Get() != renderer) { Forget(renderer); prior = bound.end(); }
  if (prior != bound.end()) {
    auto& b = prior->second;
    const bool sourceMismatch = !b.transient && UnityApi::Alive(liveBase) && b.sourceMaterial.Get() != liveBase;
    if (b.mesh.Get() != mesh || b.marker != spec.marker || b.material != spec.material || sourceMismatch ||
        (b.pendingDefinition && b.definitionRevision != RuntimeControls::revision)) {
      Forget(renderer);
      prior = bound.end();
    } else {
      b.suspended = false;
      if (!b.transient && b.definitionRevision == RuntimeControls::revision) return true;
    }
  }
  auto graph = RuntimeControls::controlGraph;
  if (!graph) return false;
  const Package* owner = nullptr;
  for (const auto& p : *graph) if (p.id == spec.package) { owner = &p; break; }
  if (!owner) return true;
  std::map<std::string, Property> properties;
  for (const auto& [variable, track] : owner->materialTracks) {
    if (track.material != spec.material || (!track.part.empty() && track.part != spec.part)) continue;
    auto& property = properties[track.property];
    Require(property.kind.empty() || property.kind == track.kind, "material animated property type differs");
    property.kind = track.kind;
    property.name = track.property;
    Require(property.channels.emplace(track.component, MaterialChannel{variable, track.Input(variable), !track.sampleVariable.empty(), track.dependencies}).second,
            "material animated component duplicate");
  }
  if (prior != bound.end()) {
    auto& b = prior->second;
    if (b.transient) {
      if (properties.empty()) return true;
      void* targetSource = UnityApi::Alive(liveBase) ? liveBase : b.sourceMaterial.Get();
      Require(UnityApi::Alive(targetSource), "material animation requires a live material in the assembled slot");
      if (spec.scopedMaterial && !HasScopedMaterialTag(targetSource)) return true;
      b.transient = false;
      if (b.sourceMaterial.Get() != targetSource) b.sourceMaterial = Ref::Make(targetSource, false);
    }
    if (!b.rendererGo.handle && UnityApi::componentGo) {
      try {
        if (void* go = Call(UnityApi::componentGo, renderer); UnityApi::Alive(go))
          b.rendererGo = Ref::Make(go, true);
      } catch (...) {}
    }
    Define(b, *owner, Describe(b.sourceMaterial.Get(), std::move(properties), spec.part));
    return true;
  }
  if (properties.empty()) return true;
  performance.hit = true;
  void* source = RendererCompositor::AnimationSource(renderer, mesh, RuntimeControls::revision);
  if (source && spec.scopedMaterial && !HasScopedMaterialTag(source)) return true;
  Bound b;
  b.renderer = Ref::Make(renderer, true);
  if (UnityApi::componentGo) {
    try {
      if (void* go = Call(UnityApi::componentGo, renderer); UnityApi::Alive(go))
        b.rendererGo = Ref::Make(go, true);
    } catch (...) {}
  }
  b.mesh = Ref::Make(mesh, false);
  b.package = spec.package;
  b.marker = spec.marker;
  b.material = spec.material;
  if (!source) {
    // A renderer first seen during vanish/VFX has no trustworthy base yet.
    // Keep only the authored channels, never a strong handle to the effect.
    b.definitionRevision = RuntimeControls::revision;
    b.pendingDefinition = std::make_unique<PendingDefinition>(
        PendingDefinition{std::move(properties), spec.part, spec.scopedMaterial});
  } else {
    BindProperties(b, *owner, source, std::move(properties), spec.part);
  }
  bound.emplace(renderer, std::move(b));
  return true;
} catch (const std::exception& error) {
  Log("[MATERIAL-ANIMATION-GAP] package=%s part=%s renderer=%p registration=%s",
      spec.package.c_str(), spec.part.c_str(), renderer, error.what());
  return false;
}

const FullResourceReload::Lease* RequestDissolveTexture(const std::string& path) {
  if (!dissolveTextureType.Get() || !FullResourceReload::enabled) return nullptr;
  const auto now = GetTickCount64();
  auto found = dissolveTextures.find(path);
  if (found != dissolveTextures.end()) {
    found->second.lastUsed = now;
    found->second.revision = RuntimeControls::revision;
    return &found->second.lease;
  }
  if (dissolveTextures.size() >= 16) return nullptr;
  namespace R = FullResourceReload;
  R::SourceReadScope scope;
  R::Lease lease;
  lease.pathHash = R::Path(path);
  void* args[] = {R::Self(lease.pathHash, R::api.pathClass), dissolveTextureType.Get(),
                  R::api.rootCategory.Data(), R::api.priority.Data()};
  lease.handle = Ref::Make(Call(R::api.load, nullptr, args), false);
  if (!lease.handle.Get()) return nullptr;
  return &dissolveTextures.emplace(path, DissolveTextureLease{std::move(lease), RuntimeControls::revision, now}).first->second.lease;
}

void UpdateDissolveTextures() {
  const auto now = GetTickCount64();
  for (auto it = dissolveTextures.begin(); it != dissolveTextures.end();) {
    auto& lease = it->second.lease;
    namespace R = FullResourceReload;
    const bool stale = it->second.revision != RuntimeControls::revision || RuntimeControls::panel.modsHidden;
    if (lease.handle.Get() && !lease.done) {
      auto self = R::Self(lease.handle, R::api.handleClass);
      lease.done = Scalar<unsigned char>(R::api.done, self) != 0;
      if (lease.done && !stale) {
        try {
          if (!Scalar<unsigned char>(R::api.error, self)) {
            R::SourceReadScope scope;
            lease.source = Ref::Make(Call(R::api.get, self), false);
          }
        } catch (const std::exception& error) {
          Log("[LUA-DISSOLVE-GAP] path=%s mask=%s", it->first.c_str(), error.what());
        }
      }
      if (lease.done) {
        Log("[LUA-DISSOLVE-TEXTURE] path=%s ready=%d stale=%d",
            it->first.c_str(), int(bool(lease.source.Get())), int(stale));
      }
    }
    bool waitingInUse = false;
    for (void* r : dissolving) {
      auto bi = bound.find(r);
      if (bi != bound.end() && bi->second.dissolve && bi->second.dissolve->profile &&
          bi->second.dissolve->profile->texture == it->first) {
        waitingInUse = true;
        break;
      }
    }
    if (!waitingInUse && !stale && RuntimeControls::renderRules.activeDissolves && !RuntimeShapes::bound.empty()) {
      for (const auto& prof : *RuntimeControls::renderRules.activeDissolves) {
        if (prof && prof->texture == it->first) {
          waitingInUse = true;
          break;
        }
      }
    }
    if (waitingInUse) it->second.lastUsed = now;
    if (lease.done && (stale || !lease.source.Get() || (!waitingInUse && now - it->second.lastUsed > 300000))) {
      auto retired = dissolveTextures.extract(it++);
      try { R::Dispose(retired.mapped().lease); }
      catch (const std::exception& error) { Log("[LUA-DISSOLVE-GAP] path=%s retireMask=%s", retired.key().c_str(), error.what()); }
    } else {
      ++it;
    }
  }
}

void CancelDissolve(void* renderer) noexcept {
  if (!dissolving.erase(renderer)) return;
  auto it = bound.find(renderer);
  if (it == bound.end()) return;
  auto& b = it->second;
  if (b.transient) { Forget(renderer); return; }
  b.dissolve.reset();
  if (b.renderer.Get() != renderer) { Forget(renderer); return; }
  try {
    if (!UnityApi::Alive(renderer)) return;
    auto samples = RuntimeShapes::OwnsMesh(renderer, RuntimeShapes::SourceMesh(renderer), b.mesh.Get())
                       ? Current(b) : Samples{};
    SubmitLayer2(b, std::move(samples));
  } catch (const std::exception& error) {
    Log("[LUA-DISSOLVE-GAP] restore=%s", error.what());
  }
}

std::optional<bool> DissolveVisibility(void* renderer) noexcept {
  if (dissolving.empty() || RuntimeControls::panel.modsHidden) return std::nullopt;
  auto found = bound.find(renderer);
  if (found == bound.end() || !found->second.dissolve || found->second.renderer.Get() != renderer ||
      found->second.dissolve->revision != RuntimeControls::revision) return std::nullopt;
  const auto& d = *found->second.dissolve;
  return !d.WaitingForMask() || d.amount > 0.f;
}

std::optional<float> DissolveAmount(void* renderer) noexcept {
  auto found = bound.find(renderer);
  if (found == bound.end() || !found->second.dissolve || found->second.renderer.Get() != renderer ||
      found->second.dissolve->revision != RuntimeControls::revision) return std::nullopt;
  return found->second.dissolve->amount;
}

void RetireDissolve(void* renderer) noexcept {
  auto entry = bound.find(renderer);
  if (entry != bound.end() && entry->second.transient) { Forget(renderer); return; }
  CancelDissolve(renderer);
}

bool ShaderSupportsKeyword(void* shader, void* kwString) {
  if (!UnityApi::Alive(shader) || !kwString || !UnityApi::localKwIndex || !UnityApi::localKwCount) return false;
  void* args[] = {shader, kwString};
  return Scalar<uint32_t>(UnityApi::localKwIndex, nullptr, args) <
         Scalar<uint32_t>(UnityApi::localKwCount, nullptr, args);
}

bool TryDissolve(void* renderer, void* mesh, const RuntimeControls::Spec& spec, float initial, bool target,
                 const std::shared_ptr<const EiemControlRenderRules::Dissolve>& profile,
                 const Ref& source, const Ref& baseShader, void* effectiveShader, void* visibilityOwner) {
  auto prior = bound.find(renderer);
  if (initial == float(target)) { CancelDissolve(renderer); return true; }
  if (prior != bound.end() && prior->second.dissolve && prior->second.dissolve->profile == profile &&
      prior->second.dissolve->revision == RuntimeControls::revision) {
    prior->second.dissolve->target = target;
    return true;
  }
  void* kwStr = UnityApi::InternString(profile->keyword);
  if (!kwStr) return false;
  if (UnityApi::MatIsKeywordEnabled(source.Get(), profile->keyword)) return false;

  // Scenario A: Check whether Layer 1's active shader already supports dissolve keyword.
  // If yes, dissolve coexists with Body-Rain-Flow shader seamlessly (requiresBaseShader=false);
  // if not, validate against baseShader and temporarily yield Layer 1 shader during dissolve!
  const bool effSupports = UnityApi::Alive(effectiveShader) && ShaderSupportsKeyword(effectiveShader, kwStr);
  const bool baseSupports = ShaderSupportsKeyword(baseShader.Get(), kwStr);
  if (!effSupports && !baseSupports) return false;

  auto property = [&](const std::string& name) -> std::optional<int> {
    const int pid = UnityApi::PropertyId(name);
    if (!UnityApi::MatHasPropertyId(source.Get(), pid)) return {};
    return pid;
  };
  auto progress = property(profile->progress);
  if (!progress) return false;

  Dissolve d;
  d.profile = profile;
  d.progress = *progress;
  d.amount = initial;
  d.target = target;
  d.requiresBaseShader = !effSupports;
  d.revision = RuntimeControls::revision;
  d.rulesRevision = RuntimeControls::dissolveRulesRevision;
  if (!profile->mask.empty()) {
    auto mask = property(profile->mask);
    if (!mask) return false;
    d.mask = *mask;
  }
  for (const auto& [name, value] : profile->floats) {
    auto id = property(name);
    if (!id) return false;
    d.floats.emplace_back(*id, value);
  }
  for (const auto& [name, value] : profile->colors) {
    auto id = property(name);
    if (!id) return false;
    d.colors.emplace_back(*id, value);
  }
  if (profile->cutoff) {
    if (!UnityApi::rendererBounds || !UnityApi::matSetVector || !UnityApi::mpbSetVector ||
        (!profile->cutoff->worldSpace && (!UnityApi::componentTransform || !UnityApi::trLocalToWorld))) return false;
    auto position = property(profile->cutoff->position);
    auto direction = property(profile->cutoff->direction);
    if (!position || !direction) return false;
    d.cutoff = Dissolve::Cutoff{*position, *direction};
    if (!SampleCutoff(renderer, d, mesh)) return false;
  }
  if (!profile->texture.empty()) {
    if (!UnityApi::mpbSetTexture || !UnityApi::matSetTexture) return false;
    const auto lease = RequestDissolveTexture(profile->texture);
    if (!lease) return false;
    d.texture = lease->source;
    if (lease->done && !UnityApi::Alive(d.texture.Get())) return false;
  }
  if (prior != bound.end() && prior->second.dissolve) {
    CancelDissolve(renderer);
    prior = bound.find(renderer);
  }
  bool insertedTransient = false;
  if (prior == bound.end()) {
    Bound b;
    b.renderer = Ref::Make(renderer, true);
    b.mesh = Ref::Make(mesh, false);
    b.visibilityOwner = Ref::Make(visibilityOwner, true);
    b.sourceMaterial = source;
    b.package = spec.package;
    b.marker = spec.marker;
    b.material = spec.material;
    b.definitionRevision = RuntimeControls::revision;
    b.transient = true;
    prior = bound.emplace(renderer, std::move(b)).first;
    insertedTransient = true;
  }
  auto& b = prior->second;
  if (b.mesh.Get() != mesh || b.renderer.Get() != renderer || b.suspended) {
    if (insertedTransient) bound.erase(prior);
    return false;
  }
  b.sourceMaterial = source;
  b.definitionRevision = RuntimeControls::revision;
  dissolving.insert(renderer);
  b.dissolve = std::move(d);
  try {
    SubmitLayer2(b, Current(b));
  } catch (...) {
    dissolving.erase(renderer);
    b.dissolve.reset();
    if (insertedTransient) bound.erase(prior);
    throw;
  }
  if (!b.dissolve->WaitingForMask()) {
    Log("[LUA-DISSOLVE] package=%s part=%s renderer=%p target=%d keyword=%s seconds=%.3f reqBaseSh=%d",
        spec.package.c_str(), spec.part.c_str(), renderer, int(target),
        profile->keyword.c_str(), profile->seconds, int(b.dissolve->requiresBaseShader));
  }
  return true;
}

bool CanRenderDissolve(void* renderer) {
  if (UnityApi::rendererForceOffGet && Scalar<unsigned char>(UnityApi::rendererForceOffGet, renderer)) return false;
  if (!UnityApi::componentGo || !UnityApi::goActiveInHierarchy) return true;
  auto object = Call(UnityApi::componentGo, renderer);
  return object && UnityApi::ActiveInHierarchy(object);
}

bool BeginDissolve(void* renderer, void* mesh, const RuntimeControls::Spec& spec, float previous, bool target,
                   const std::shared_ptr<const RuntimeControls::DissolveProfiles>& profiles,
                   void* visibility, void* owner) try {
  if (!enabled || !UnityApi::matEnableKeyword || !UnityApi::matDisableKeyword || !UnityApi::matIsKeywordEnabled ||
      !UnityApi::localKwIndex || !UnityApi::localKwCount || !UnityApi::matShaderGet ||
      !RendererCompositor::materialHooksEnabled) return false;
  if (profiles && !profiles->empty() &&
      (dissolving.size() < 64 || dissolving.count(renderer)) && CanRenderDissolve(renderer) &&
      RuntimeShapes::ModelRendered(visibility) && UnityApi::ShadowMode(renderer) != 3) {
    // Zero DetachMaterialOverlay! Unwrap through RendererCompositor so Body-Rain-Flow stays active!
    auto prior = bound.find(renderer);
    const float initial = (prior != bound.end() && prior->second.dissolve &&
                           prior->second.dissolve->revision == RuntimeControls::revision)
                              ? prior->second.dissolve->amount : float(previous);
    if (!RendererCompositor::HasExternalMaterialOverride(renderer)) {
      auto source = Ref::Make(RendererCompositor::UnwrappedBaseMaterial(renderer), false);
      if (UnityApi::Alive(source.Get())) {
        const auto baseShader = Ref::Make(Call(UnityApi::matShaderGet, source.Get()), false);
        void* effectiveShader = RendererCompositor::EffectiveShaderForDissolve(renderer, source.Get());
        if (UnityApi::Alive(baseShader.Get())) {
          const auto baseName = UnityApi::Name(baseShader.Get());
          const auto effName = (UnityApi::Alive(effectiveShader) && effectiveShader != baseShader.Get())
                                   ? UnityApi::Name(effectiveShader) : std::string{};
          for (const auto& profile : *profiles) {
            if ((profile->shader == baseName || (!effName.empty() && profile->shader == effName)) &&
                RuntimeControls::DissolveProfileActive(profile) &&
                TryDissolve(renderer, mesh, spec, initial, target, profile, source, baseShader, effectiveShader, owner)) {
              return dissolving.count(renderer) != 0;
            }
          }
        }
      }
    }
  }
  CancelDissolve(renderer);
  return false;
} catch (const std::exception& error) {
  CancelDissolve(renderer);
  Log("[LUA-DISSOLVE-GAP] start=%s", error.what());
  return false;
}

void BeginDissolve(void* renderer, void* mesh, const RuntimeControls::Spec& spec, bool previous, bool target) {
  const auto entry = RuntimeControls::partTransitions.find({spec.package, spec.part});
  BeginDissolve(renderer, mesh, spec, float(previous), target,
                entry != RuntimeControls::partTransitions.end() && entry->second.visible == target
                    ? entry->second.profiles : nullptr, renderer);
}

void DissolveFrame(double elapsed) {
  RuntimeControls::RefreshDissolveRules();
  const auto generation = RuntimeControls::revision;
  const auto rulesRevision = RuntimeControls::dissolveRulesRevision;
  static uint64_t prewarmedGen = ~uint64_t(0);
  static uint64_t prewarmedRulesRev = ~uint64_t(0);
  if ((prewarmedGen != generation || prewarmedRulesRev != rulesRevision) &&
      !RuntimeControls::panel.modsHidden && FullResourceReload::enabled &&
      dissolveTextureType.Get() && !RuntimeShapes::bound.empty()) {
    prewarmedGen = generation;
    prewarmedRulesRev = rulesRevision;
    if (const auto& activeProfs = RuntimeControls::renderRules.activeDissolves) {
      for (const auto& prof : *activeProfs) {
        if (prof && !prof->texture.empty()) {
          try { RequestDissolveTexture(prof->texture); } catch (...) {}
        }
      }
    }
  }
  if (!dissolveTextures.empty()) {
    static ULONGLONG nextDissolveTexTick = 0;
    bool anyPendingTex = !dissolving.empty();
    if (!anyPendingTex) {
      for (const auto& [k, dt] : dissolveTextures) {
        if (!dt.lease.done) { anyPendingTex = true; break; }
      }
    }
    const ULONGLONG nowTick = GetTickCount64();
    if (anyPendingTex || nowTick >= nextDissolveTexTick) {
      nextDissolveTexTick = nowTick + 2000;
      try { UpdateDissolveTextures(); }
      catch (const std::exception& error) { Log("[LUA-DISSOLVE-GAP] texture=%s", error.what()); }
    }
  }
  for (auto it = dissolving.begin(); it != dissolving.end();) {
    auto renderer = *it++;
    auto material = bound.find(renderer);
    const bool switchOutput = material != bound.end() && bool(material->second.visibilityOwner.handle);
    const auto owner = switchOutput ? material->second.visibilityOwner.Get() : renderer;
    const bool outgoing = switchOutput && owner != renderer;
    auto shape = RuntimeShapes::bound.find(owner);
    if (material == bound.end() || shape == RuntimeShapes::bound.end()) {
      CancelDissolve(renderer);
      continue;
    }
    auto& b = material->second;
    auto& state = shape->second;
    try {
      if (b.renderer.Get() != renderer || !UnityApi::Alive(renderer)) {
        const bool retiresOutgoing = outgoing && state.materialSwitch &&
                                     state.materialSwitch->outgoingRenderer.Get() == b.renderer.Get();
        CancelDissolve(renderer);
        if (retiresOutgoing) state.materialSwitch->outgoingMaterial.reset();
        continue;
      }
      if (!RuntimeControls::panel.modsHidden && state.nativeEnabled && b.dissolve &&
          b.dissolve->revision == generation &&
          (b.dissolve->rulesRevision == rulesRevision || RuntimeControls::DissolveProfileActive(b.dissolve->profile)) &&
          (outgoing ? (state.materialSwitch && state.materialSwitch->outgoingRenderer.Get() == renderer &&
                       state.materialSwitch->outgoingMaterial && CanRenderDissolve(owner) &&
                       RuntimeShapes::OwnsMesh(owner, RuntimeShapes::SourceMesh(owner), state.mesh.Get()))
                    : state.authorVisible == b.dissolve->target) &&
          RuntimeShapes::OwnsMesh(renderer, RuntimeShapes::SourceMesh(renderer), b.mesh.Get()) &&
          !RendererCompositor::HasExternalMaterialOverride(renderer)) {
        if (outgoing) RendererCompositor::CopyPerDraw(owner, renderer, false);
        auto& d = *b.dissolve;
        d.rulesRevision = rulesRevision;
        if (d.WaitingForMask()) {
          const auto request = dissolveTextures.find(d.profile->texture);
          d.maskWait += elapsed;
          if (request != dissolveTextures.end()) {
            request->second.lastUsed = GetTickCount64();
            if (!request->second.lease.done) {
              if (d.maskWait <= 1.0) continue;
            } else {
              auto texture = request->second.lease.source;
              if (UnityApi::Alive(texture.Get()) && SampleCutoff(renderer, d, b.mesh.Get())) {
                d.texture = std::move(texture);
                SubmitLayer2(b, Current(b));
                Log("[LUA-DISSOLVE] package=%s renderer=%p target=%d keyword=%s seconds=%.3f maskWaitMs=%.0f",
                    b.package.c_str(), renderer, int(d.target), d.profile->keyword.c_str(),
                    d.profile->seconds, d.maskWait * 1000.0);
                continue;
              }
            }
          }
        } else {
          const float step = float(std::min(1.0, elapsed / d.profile->seconds));
          d.amount = std::clamp(d.amount + (d.target ? step : -step), 0.f, 1.f);
          if (d.amount != float(d.target) && SampleCutoff(renderer, d, b.mesh.Get())) {
            SubmitLayer2(b, Current(b));
            continue;
          }
        }
      }
      if (outgoing && state.materialSwitch) RuntimeShapes::StopSwitchOutgoing(renderer, state);
      else CancelDissolve(renderer);
    } catch (const std::exception& error) {
      CancelDissolve(renderer);
      Log("[LUA-DISSOLVE-GAP] frame=%s", error.what());
      try {
        if (outgoing && state.materialSwitch) RuntimeShapes::StopSwitchOutgoing(renderer, state);
      } catch (const std::exception& restore) { Log("[LUA-DISSOLVE-GAP] visibility=%s", restore.what()); }
    }
  }
}

void Frame() {
  EiemLoadPerformance::Scope performance(EiemLoadPerformance::MaterialFrame);
  if (!enabled) return;
  if (RuntimeControls::panel.modsHidden && RuntimeControls::specs.empty() && dissolving.empty() && bound.empty()) return;
  performance.hit = !bound.empty();
  if (revision != RuntimeControls::revision) {
    revision = RuntimeControls::revision;
    for (auto& row : RuntimeShapes::bound) {
      auto spec = RuntimeControls::specs.find(row.second.marker);
      if (spec != RuntimeControls::specs.end() && row.second.modelReady) {
        const auto& lazy = row.second.lazyMaterial;
        if (lazy) {
          void* r = row.second.renderer.Get();
          if (!lazy->displayed || !UnityApi::Alive(lazy->displayed->object.Get())) continue;
          if (lazy->bindingPending ||
              RendererCompositor::UnwrappedBaseMaterial(r) != lazy->displayed->object.Get()) {
            lazy->bindingPending = true;
            lazy->bindingRetryAt = 0;
            if (!RendererCompositor::HasExternalMaterialOverride(r) &&
                !RendererCompositor::IsGameReplacingSlot0(r))
              RuntimeShapes::WakeLazyRenderer(r);
            continue;
          }
          if (!Register(r, row.second.mesh.Get(), spec->second)) {
            lazy->bindingSource = {};
            lazy->bindingPending = true;
            lazy->bindingRetryAt = GetTickCount64() + 2000;
            RuntimeShapes::WakeLazyRenderer(r);
          } else {
            lazy->bindingSource = lazy->displayed->object;
          }
          continue;
        }
        Register(row.second.renderer.Get(), row.second.mesh.Get(), spec->second);
      }
    }
  }
  const bool assigned = RendererCompositor::materialHooksEnabled;
  const int curFrame = RuntimeShapes::lastFrame;
  for (auto it = bound.begin(); it != bound.end();) {
    auto entry = it++;
    auto& b = entry->second;
    if (b.transient) continue;
    try {
      auto renderer = b.renderer.Get();
      if (!UnityApi::Alive(renderer)) { Forget(entry->first); continue; }
      if (b.definitionRevision != revision) { ClearDefinition(b); continue; }
      if (b.pendingDefinition) {
        if (b.suspended || b.dissolve || (curFrame >= 0 && (curFrame & 7))) continue;
        if (!RuntimeShapes::OwnsMesh(renderer, RuntimeShapes::SourceMesh(renderer), b.mesh.Get())) continue;
        void* source = RendererCompositor::AnimationSource(renderer, b.mesh.Get(), b.definitionRevision);
        if (!source) continue;
        auto pending = std::move(b.pendingDefinition);
        if (pending->scoped && !HasScopedMaterialTag(source)) { Forget(renderer); continue; }
        const auto graph = RuntimeControls::controlGraph;
        if (!graph) { Forget(renderer); continue; }
        auto owner = std::find_if(graph->begin(), graph->end(), [&](const Package& p) { return p.id == b.package; });
        if (owner == graph->end()) { Forget(renderer); continue; }
        BindProperties(b, *owner, source, std::move(pending->properties), pending->part);
      }
      if ((b.dissolve && !b.dissolve->WaitingForMask()) || b.properties.empty() || b.suspended) continue;
      const uint64_t curStateRev = (uint64_t(active.load(std::memory_order_relaxed)) << 63) ^
                                   RuntimeControls::StateRevision(b.package);
      const bool hasTween = !RuntimeControls::materialTweens.empty() &&
                            RuntimeControls::materialTweens.count(b.package) != 0;
      bool extOverride = RendererCompositor::HasExternalMaterialOverride(renderer);
      if (extOverride && assigned && RendererCompositor::SyncExternalOverrideIfRestored(renderer)) {
        extOverride = false;
      }
      if (assigned && b.observed && !extOverride && !b.dissolve && !hasTween && b.lastCheckedStateRev == curStateRev)
        continue;
      // Throttle disabled LOD1/2/3 or inactive/off-field renderer probes to every 8 frames
      // when control state is unchanged, eliminating per-frame ActualEnabled/ActiveInHierarchy churn.
      // Restore a transient layer once even on an inactive LOD. Otherwise
      // it can appear with the last tween value on reactivation before the
      // next inactive probe. Never skip the mesh or external-owner checks.
      const bool restorePending = b.installed && !hasTween && b.lastCheckedStateRev == ~uint64_t(0);
      if (!b.dissolve && assigned && !restorePending) {
        if (!hasTween && !extOverride && curStateRev == b.lastInactiveRev &&
            curFrame >= 0 && curFrame < b.nextInactiveProbeFrame)
          continue;
        if (!RuntimeShapes::ActualEnabled(renderer) ||
            (b.rendererGo.Get() && UnityApi::Alive(b.rendererGo.Get()) &&
             !RuntimeShapes::ActiveInHierarchy(b.rendererGo.Get()))) {
          b.lastInactiveRev = hasTween ? ~uint64_t(0) : curStateRev;
          const int step = settings.DetailedDiagnostics() ? 8 : 16;
          b.nextInactiveProbeFrame = curFrame >= 0 ? curFrame + step : step;
          continue;
        }
        b.nextInactiveProbeFrame = -1;
      }
      if (!RuntimeShapes::OwnsMesh(renderer, RuntimeShapes::SourceMesh(renderer), b.mesh.Get())) {
        if (b.installed) Stop(b);
        continue;
      }
      if (!extOverride || !assigned) {
        auto samples = Current(b);
        if (samples.empty()) {
          if (b.installed) Stop(b);
        } else if (!assigned || !b.installed || samples != b.lastValues) {
          SubmitLayer2(b, std::move(samples));
        }
        // Expiry and clear_material do not have to change StateRevision.
        b.lastCheckedStateRev = (hasTween || b.dissolve) ? ~uint64_t(0) : curStateRev;
      }
      Observe(b); // The one-shot diagnostic must reflect this frame's submission, not the previous frame.
    } catch (const std::exception& e) { Failed(b, "frame", e); }
  }
}

void Install(void**, size_t) {
  try {
    dissolveTextureType = UnityApi::texture2DType;
    Require(RendererCompositor::blockHooksEnabled && UnityApi::blockClass &&
            UnityApi::matSetFloat && UnityApi::mpbSetFloat && UnityApi::shaderPropertyToId,
            "material animation compositor/UnityApi bindings unavailable");
    revision = RuntimeControls::revision;
    enabled = true;
    Log("[MATERIAL-ANIMATION-READY] rendererSlotOwnership=1 gameBlockPreserved=1 slotAssignments=%d arrayAssignments=%d scopedMaterialTag=%d workerUnityCalls=0",
        int(RendererCompositor::originalSetMaterial != nullptr),
        int(RendererCompositor::originalSetMaterialArray != nullptr),
        int(UnityApi::matGetTag != nullptr));
    Log("[LUA-DISSOLVE-READY] keywordValidation=%d directionalCutoff=%d modelVisibility=%d",
        int(UnityApi::localKwIndex && UnityApi::localKwCount),
        int(UnityApi::rendererBounds && UnityApi::matSetVector && UnityApi::mpbSetVector),
        int(UnityApi::rendererIsVisible || UnityApi::rendererIsVisibleIcall));
  } catch (const std::exception& e) {
    enabled = false;
    Log("[MATERIAL-ANIMATION-GAP] install=%s existingModStartupPreserved=1", e.what());
  }
}

}  // namespace RuntimeMaterials
} // namespace Entry
