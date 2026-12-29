#pragma once
#include <cstdint>
#include <vector>

namespace Entry::RuntimePointer {
// Sampled only on a physical model shortcut. These are frame-local Unity
// identities, never owning references or the pointer/raycast camera cache.
struct ShortcutView {
  enum Domain { World, UI, Story } domain=World;
  struct Camera {
    void* object;
    int width,height;
    uint32_t layers;
    void* texture=nullptr;
  };
  std::vector<Camera> cameras;
  std::vector<void*> roots;
};

bool ResolveShortcutView(ShortcutView& out) noexcept;
bool ShortcutOnScreen(const ShortcutView& view,void* renderer);
} // namespace Entry::RuntimePointer
