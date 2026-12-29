#pragma once
#include <commctrl.h>
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "comctl32.lib")
namespace Entry {

// Generic Photo-Mode style 3D stage manipulation primitives (INI-configurable per [Stage...]):
//   - 3D projected Ground Yaw Ring + 4-way Move Arrows + Forward Chevron rendered via a
//     transparent click-through Win32 layered ARGB overlay (100% HGRP/DX11/DX12/Vulkan-proof)
//   - Direct viewport mouse drag: drag character / inside ring to move, drag ring rim to rotate yaw
//   - Stable terrain-adaptive ground snapping via Physics.RaycastAll(..., QueryTriggerInteraction.Ignore)
//     with fixed grabPlaneY (zero feedback oscillation on flowerbeds/stairs/curbs)
namespace RuntimeStageGizmo {
using RuntimeShapes::Alive;
using RuntimeShapes::Call;
using RuntimeShapes::Ref;
using RuntimeShapes::Scalar;

struct Api {
  // Camera ray & projection
  void* getMainCamera = nullptr;
  void* getAllCameras = nullptr;
  void* getTargetTexture = nullptr;
  void* getCullingMask = nullptr;
  void *rawImageClass=nullptr,*findImages=nullptr,*imageTexture=nullptr,*graphicDepth=nullptr;
  void *canvasRenderer=nullptr,*canvasCull=nullptr,*canvasAlpha=nullptr;
  void* getPixelWidth = nullptr;
  void* getPixelHeight = nullptr;
  void* screenPointToRay = nullptr;
  void* worldToScreenPoint = nullptr;
  void* rayOrigin = nullptr;
  void* rayDirection = nullptr;

  // Physics terrain raycast
  void* raycastAll5 = nullptr;
  void* raycastAll4 = nullptr;
  void* raycastAll3 = nullptr;
  void* arrayGetValue = nullptr;
  void* hitGetPoint = nullptr;
  void* hitGetNormal = nullptr;
  void* hitGetTransform = nullptr;

  // Unity UGUI EventSystem pointer-over-UI detection (prevents open-world clicks from swallowing HUD/Map/ESC menus)
  void* eventSystemCurrent = nullptr;
  void* isPointerOverGameObject = nullptr;
} api;

inline bool IsPointerOverGameUi() noexcept {
  if (!api.eventSystemCurrent || !api.isPointerOverGameObject || !RuntimeShapes::managedAlive) return false;
  try {
    void* es = Call(api.eventSystemCurrent, nullptr);
    if (!Alive(es)) return false;
    return Scalar<unsigned char>(api.isPointerOverGameObject, es) != 0;
  } catch (...) {
    return false;
  }
}

bool rayReady = false;
bool terrainReady = false;
bool visualReady = false;

enum class DragMode { None, Move, AxisX, AxisY, AxisZ, Rotate };
enum class HoverPart { None, Move, AxisX, AxisY, AxisZ, Ring };

struct OverlayWindow {
  HWND hwnd = nullptr;
  ATOM clsAtom = 0;
  HDC memDc = nullptr;
  HBITMAP dib = nullptr;
  HGDIOBJ oldBmp = nullptr;
  uint32_t* bits = nullptr;
  int width = 0;
  int height = 0;
  bool visible = false;
  bool failed = false;

  static LRESULT CALLBACK WndProc(HWND h, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_NCHITTEST) return HTTRANSPARENT;
    if (msg == WM_MOUSEACTIVATE) return MA_NOACTIVATE;
    if (msg == WM_ERASEBKGND) return 1;
    return DefWindowProcW(h, msg, wp, lp);
  }

  bool EnsureWindow() noexcept {
    if (hwnd && IsWindow(hwnd)) return true;
    if (failed) return false;
    HINSTANCE inst = GetModuleHandleW(nullptr);
    static const wchar_t kClassName[] = L"EFF_StageGizmoOverlay_v1";
    if (!clsAtom) {
      WNDCLASSEXW wc{};
      wc.cbSize = sizeof(wc);
      wc.lpfnWndProc = WndProc;
      wc.hInstance = inst;
      wc.lpszClassName = kClassName;
      clsAtom = RegisterClassExW(&wc);
      if (!clsAtom && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        failed = true;
        return false;
      }
    }
    const DWORD exStyle = WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST;
    hwnd = CreateWindowExW(exStyle, kClassName, L"", WS_POPUP, 0, 0, 1, 1, nullptr, nullptr, inst, nullptr);
    if (!hwnd) {
      failed = true;
      return false;
    }
    return true;
  }

  // Cached visual signature to skip redundant CPU SDF rasterization + DWM UpdateLayeredWindow when static.
  int lastDstX = 0, lastDstY = 0, lastBw = 0, lastBh = 0;
  float lastInv[9]{};
  float lastRotHi = -1.f, lastMoveHi = -1.f, lastRotDelta = 0.f;
  float lastAxisHi[3]{-1.f, -1.f, -1.f};
  float lastAxisTips[8]{};
  float lastAxisDelta = 0.f;
  int lastYawInt = 0;
  DragMode lastMode = DragMode::None;
  bool lastShowAxes3d = false;
  bool lastPendingPlacement = false;
  bool hasVisualCache = false;
  HWND lastInsertAfter = nullptr;
  ULONGLONG lastRedrawTick = 0;

  bool EnsureSurface(int w, int h) noexcept {
    if (w <= 0 || h <= 0) return false;
    // Grow-only 256px capacity bucketing so zooming/orbiting near the gizmo NEVER thrashes
    // CreateDIBSection / DeleteObject GDI allocations frame-to-frame (freed on Destroy()).
    if (memDc && dib && bits && width >= w && height >= h) return true;
    const int capW = ((std::max)(w, width) + 255) / 256 * 256;
    const int capH = ((std::max)(h, height) + 255) / 256 * 256;
    FreeSurface();
    HDC screenDc = GetDC(nullptr);
    if (!screenDc) return false;
    memDc = CreateCompatibleDC(screenDc);
    ReleaseDC(nullptr, screenDc);
    if (!memDc) return false;
    BITMAPINFO bi{};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = capW;
    bi.bmiHeader.biHeight = -capH;  // top-down
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    bi.bmiHeader.biCompression = BI_RGB;
    void* rawBits = nullptr;
    dib = CreateDIBSection(memDc, &bi, DIB_RGB_COLORS, &rawBits, nullptr, 0);
    if (!dib || !rawBits) {
      FreeSurface();
      return false;
    }
    oldBmp = SelectObject(memDc, dib);
    bits = static_cast<uint32_t*>(rawBits);
    width = capW;
    height = capH;
    hasVisualCache = false;
    return true;
  }

  void FreeSurface() noexcept {
    if (memDc && oldBmp) {
      SelectObject(memDc, oldBmp);
      oldBmp = nullptr;
    }
    if (dib) {
      DeleteObject(dib);
      dib = nullptr;
    }
    if (memDc) {
      DeleteDC(memDc);
      memDc = nullptr;
    }
    bits = nullptr;
    width = 0;
    height = 0;
  }

  void PumpMessages() noexcept {
    if (!hwnd || !IsWindow(hwnd)) return;
    MSG msg{};
    for (int i = 0; i < 16 && PeekMessageW(&msg, hwnd, 0, 0, PM_REMOVE); ++i) {
      TranslateMessage(&msg);
      DispatchMessageW(&msg);
    }
  }

  void Hide() noexcept {
    hasVisualCache = false;
    lastInsertAfter = nullptr;
    lastRedrawTick = 0;
    if (visible && hwnd && IsWindow(hwnd)) {
      ShowWindow(hwnd, SW_HIDE);
      visible = false;
    }
  }

  void Destroy() noexcept {
    Hide();
    FreeSurface();
    if (hwnd && IsWindow(hwnd)) {
      DestroyWindow(hwnd);
    }
    hwnd = nullptr;
    visible = false;
    failed = false;
  }
} overlay;

struct DragState {
  DragMode mode = DragMode::None;
  HoverPart hover = HoverPart::None;
  bool lmbWasDown = false;
  bool rmbWasDown = false;
  bool escWasDown = false;
  bool enterWasDown = false;
  POINT rmbPressPos{0, 0};
  ULONGLONG rmbPressTick = 0;
  bool rmbStartedOverViewport = false;
  float grabPlaneY = 0.f;
  std::array<float, 3> grabOffsetXZ{0.f, 0.f, 0.f};  // anchorXZ - hitXZ when Move started
  std::array<float, 3> grabAxisOrigin{0.f, 0.f, 0.f};
  std::array<float, 3> grabAxisDir{0.f, 0.f, 0.f};
  std::array<float, 3> grabStartWorldPos{0.f, 0.f, 0.f};
  float grabAxisStartS = 0.f;
  float grabHeightAboveGround = 0.f;
  float curAxisDelta = 0.f;
  float lastSampledX = 0.f;
  float lastSampledZ = 0.f;
  float lastSnappedY = 0.f;
  bool hasLastSample = false;
  float grabStartAngleDeg = 0.f;
  float grabStartYawDeg = 0.f;
  float curRotDeltaDeg = 0.f;
  float moveGlowAnim = 0.f;
  float rotGlowAnim = 0.f;
  float axisGlowAnim[3]{0.f, 0.f, 0.f};
  EiemAnim::AnimSessionId targetSession{};
} drag;

// Uses ComCtl32 SetWindowSubclass / RemoveWindowSubclass so third-party overlays
// (ReShade, Steam, Discord, GeForce Experience) can subclass and unsubclass the
// game HWND in any order without breaking the WndProc chain or creating cycles.
struct GameInputInterceptor {
  static constexpr UINT_PTR kSubclassId = 0x45464647u; // "EFFG"
  HWND hookedHwnd = nullptr;
  bool hooked = false;
  // Owner channel 1: 3D Stage Gizmo (always highest priority when active)
  bool gizmoWantsHook = false;
  std::atomic<bool> wantsLmb{false};
  std::atomic<bool> draggingLmb{false};
  std::atomic<bool> lmbSwallowed{false};
  std::atomic<bool> lmbEatNextWinUp{false};
  // Owner channel 2: Generic [Interact*] pointer/key drag
  // Mouse bitmask: bit 0=LMB, bit 1=RMB, bit 2=MMB, bit 3=XMB1 (MOUSE4), bit 4=XMB2 (MOUSE5)
  bool pointerWantsHook = false;
  std::atomic<uint8_t> pointerWantMask{0};
  std::atomic<uint8_t> pointerDragMask{0};
  std::atomic<uint8_t> pointerSwallowedMask{0};
  std::atomic<uint8_t> pointerEatNextWinUpMask{0};
  // Keyboard VK 256-bit capture masks (for arbitrary key=/trigger= on [Interact*])
  std::array<std::atomic<uint32_t>, 8> pointerWantVkBits{};
  std::array<std::atomic<uint32_t>, 8> pointerDragVkBits{};
  std::array<std::atomic<uint32_t>, 8> pointerSwallowedVkBits{};
  std::array<std::atomic<uint32_t>, 8> pointerEatNextWinUpVkBits{};
  std::atomic<bool> pointerHasWantVk{false};
  std::atomic<bool> pointerDraggingAny{false};
  std::atomic<bool> pointerObserveRawDrag{false};
  std::atomic<int> rawDragDx{0};
  std::atomic<int> rawDragDy{0};
  std::atomic<int> wheelDeltaAccum{0};

  static GameInputInterceptor& Instance() noexcept {
    static GameInputInterceptor inst;
    return inst;
  }

  static bool VkBitTest(const std::array<std::atomic<uint32_t>, 8>& bits, uint32_t vk) noexcept {
    if (vk == 0u || vk >= 256u) return false;
    return (bits[vk >> 5].load(std::memory_order_relaxed) & (1u << (vk & 31u))) != 0u;
  }

  static void VkBitSet(std::array<std::atomic<uint32_t>, 8>& bits, uint32_t vk) noexcept {
    if (vk == 0u || vk >= 256u) return;
    bits[vk >> 5].fetch_or(1u << (vk & 31u), std::memory_order_relaxed);
  }

  static bool VkBitClearTest(std::array<std::atomic<uint32_t>, 8>& bits, uint32_t vk) noexcept {
    if (vk == 0u || vk >= 256u) return false;
    const uint32_t mask = 1u << (vk & 31u);
    return (bits[vk >> 5].fetch_and(~mask, std::memory_order_relaxed) & mask) != 0u;
  }

  static void VkBitClear(std::array<std::atomic<uint32_t>, 8>& bits, uint32_t vk) noexcept {
    if (vk == 0u || vk >= 256u) return;
    bits[vk >> 5].fetch_and(~(1u << (vk & 31u)), std::memory_order_relaxed);
  }

  static bool VkAnySet(const std::array<std::atomic<uint32_t>, 8>& bits) noexcept {
    uint32_t acc = 0u;
    for (size_t i = 0; i < 8; ++i) acc |= bits[i].load(std::memory_order_relaxed);
    return acc != 0u;
  }

  static uint32_t ResolveExtendedKeyVk(uint32_t vk, UINT scanCode, bool isE0) noexcept {
    if (vk == VK_SHIFT) {
      const UINT mapped = MapVirtualKeyW(scanCode, MAPVK_VSC_TO_VK_EX);
      if (mapped == VK_LSHIFT || mapped == VK_RSHIFT) return mapped;
    } else if (vk == VK_CONTROL) {
      return isE0 ? VK_RCONTROL : VK_LCONTROL;
    } else if (vk == VK_MENU) {
      return isE0 ? VK_RMENU : VK_LMENU;
    }
    return vk;
  }

  static LRESULT CALLBACK SubclassProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp,
                                       UINT_PTR subclassId, DWORD_PTR) {
    auto& self = Instance();
    if (msg == WM_NCDESTROY) {
      RemoveWindowSubclass(hwnd, SubclassProc, subclassId);
      if (self.hookedHwnd == hwnd) {
        self.hookedHwnd = nullptr;
        self.hooked = false;
        self.gizmoWantsHook = false;
        self.pointerWantsHook = false;
        self.ClearAllCapture();
      }
      return DefSubclassProc(hwnd, msg, wp, lp);
    }
    if (msg == WM_KILLFOCUS || msg == WM_CANCELMODE) {
      self.ClearAllCapture();
      return DefSubclassProc(hwnd, msg, wp, lp);
    }
    if (msg == WM_MOUSEWHEEL) {
      self.wheelDeltaAccum.fetch_add(GET_WHEEL_DELTA_WPARAM(wp), std::memory_order_relaxed);
    }

    // Channel 1: Stage Gizmo LMB capture (priority 1)
    const bool want = self.wantsLmb.load(std::memory_order_relaxed);
    const bool dragging = self.draggingLmb.load(std::memory_order_relaxed);
    const bool swallowed = self.lmbSwallowed.load(std::memory_order_relaxed);

    // Channel 2: Pointer [Interact*] mouse (bits 0..4) + keyboard VK capture (priority 2)
    const uint8_t pWant = self.pointerWantMask.load(std::memory_order_relaxed);
    const uint8_t pDrag = self.pointerDragMask.load(std::memory_order_relaxed);
    const uint8_t pSwal = self.pointerSwallowedMask.load(std::memory_order_relaxed);
    const bool pDragAny = self.pointerDraggingAny.load(std::memory_order_relaxed);
    const bool pSwalVkAny = VkAnySet(self.pointerSwallowedVkBits);
    const bool pointerDragging = (pSwal != 0u) || (pDrag != 0u) || pDragAny || pSwalVkAny;

    auto handleBtnDown = [&](uint8_t bit, bool gizmoOwns) -> bool {
      if (gizmoOwns) self.lmbEatNextWinUp.store(false, std::memory_order_relaxed);
      self.pointerEatNextWinUpMask.fetch_and(uint8_t(~bit), std::memory_order_relaxed);
      if (gizmoOwns && (want || dragging)) {
        self.lmbSwallowed.store(true, std::memory_order_relaxed);
        return true;
      }
      if ((pWant | pDrag) & bit) {
        self.pointerSwallowedMask.fetch_or(bit, std::memory_order_relaxed);
        return true;
      }
      return false;
    };
    auto handleBtnUp = [&](uint8_t bit, bool gizmoOwns) -> bool {
      bool ate = false;
      if (gizmoOwns && self.lmbSwallowed.exchange(false, std::memory_order_relaxed)) ate = true;
      if (gizmoOwns && self.lmbEatNextWinUp.exchange(false, std::memory_order_relaxed)) ate = true;
      if (self.pointerSwallowedMask.fetch_and(uint8_t(~bit), std::memory_order_relaxed) & bit) ate = true;
      if (self.pointerEatNextWinUpMask.fetch_and(uint8_t(~bit), std::memory_order_relaxed) & bit) ate = true;
      return ate;
    };
    auto handleKeyDown = [&](uint32_t vk, uint32_t vkEx) -> bool {
      VkBitClear(self.pointerEatNextWinUpVkBits, vk);
      if (vkEx != vk) VkBitClear(self.pointerEatNextWinUpVkBits, vkEx);
      const bool hitGeneric = VkBitTest(self.pointerWantVkBits, vk) ||
                              VkBitTest(self.pointerDragVkBits, vk) ||
                              VkBitTest(self.pointerSwallowedVkBits, vk);
      const bool hitEx = (vkEx != vk) && (VkBitTest(self.pointerWantVkBits, vkEx) ||
                                          VkBitTest(self.pointerDragVkBits, vkEx) ||
                                          VkBitTest(self.pointerSwallowedVkBits, vkEx));
      if (hitGeneric) VkBitSet(self.pointerSwallowedVkBits, vk);
      if (hitEx) VkBitSet(self.pointerSwallowedVkBits, vkEx);
      return hitGeneric || hitEx;
    };
    auto handleKeyUp = [&](uint32_t vk, uint32_t vkEx) -> bool {
      bool ate = false;
      if (VkBitClearTest(self.pointerSwallowedVkBits, vk)) ate = true;
      if (VkBitClearTest(self.pointerEatNextWinUpVkBits, vk)) ate = true;
      if (vkEx != vk) {
        if (VkBitClearTest(self.pointerSwallowedVkBits, vkEx)) ate = true;
        if (VkBitClearTest(self.pointerEatNextWinUpVkBits, vkEx)) ate = true;
      }
      return ate;
    };

    if (msg == WM_LBUTTONDOWN || msg == WM_LBUTTONDBLCLK) {
      if (handleBtnDown(1u, true)) return 0;
    } else if (msg == WM_LBUTTONUP) {
      if (handleBtnUp(1u, true)) return 0;
    } else if (msg == WM_RBUTTONDOWN || msg == WM_RBUTTONDBLCLK) {
      if (handleBtnDown(2u, false)) return 0;
    } else if (msg == WM_RBUTTONUP) {
      if (handleBtnUp(2u, false)) return 0;
    } else if (msg == WM_MBUTTONDOWN || msg == WM_MBUTTONDBLCLK) {
      if (handleBtnDown(4u, false)) return 0;
    } else if (msg == WM_MBUTTONUP) {
      if (handleBtnUp(4u, false)) return 0;
    } else if (msg == WM_XBUTTONDOWN || msg == WM_XBUTTONDBLCLK) {
      const WORD xb = GET_XBUTTON_WPARAM(wp);
      const uint8_t bit = (xb == XBUTTON1) ? 8u : ((xb == XBUTTON2) ? 16u : 0u);
      // Returning TRUE tells Windows we handled the XBUTTON so DefWindowProc won't fire Browser Back/Forward.
      if (bit != 0u && handleBtnDown(bit, false)) return TRUE;
    } else if (msg == WM_XBUTTONUP) {
      const WORD xb = GET_XBUTTON_WPARAM(wp);
      const uint8_t bit = (xb == XBUTTON1) ? 8u : ((xb == XBUTTON2) ? 16u : 0u);
      if (bit != 0u && handleBtnUp(bit, false)) return TRUE;
    } else if (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) {
      const uint32_t vk = static_cast<uint32_t>(wp) & 0xFFu;
      const UINT scan = (static_cast<UINT>(lp) >> 16) & 0xFFu;
      const bool isE0 = ((static_cast<UINT>(lp) >> 24) & 1u) != 0u;
      const uint32_t vkEx = ResolveExtendedKeyVk(vk, scan, isE0);
      if (handleKeyDown(vk, vkEx)) return 0;
    } else if (msg == WM_KEYUP || msg == WM_SYSKEYUP) {
      const uint32_t vk = static_cast<uint32_t>(wp) & 0xFFu;
      const UINT scan = (static_cast<UINT>(lp) >> 16) & 0xFFu;
      const bool isE0 = ((static_cast<UINT>(lp) >> 24) & 1u) != 0u;
      const uint32_t vkEx = ResolveExtendedKeyVk(vk, scan, isE0);
      if (handleKeyUp(vk, vkEx)) return 0;
    } else if (msg == WM_CHAR || msg == WM_SYSCHAR) {
      if (pSwalVkAny || pDragAny) {
        const UINT scan = (static_cast<UINT>(lp) >> 16) & 0xFFu;
        const uint32_t vk = MapVirtualKeyW(scan, MAPVK_VSC_TO_VK);
        if (vk != 0u && (VkBitTest(self.pointerSwallowedVkBits, vk) || VkBitTest(self.pointerDragVkBits, vk))) {
          return 0;
        }
      }
    } else if (msg == WM_MOUSEMOVE || msg == WM_MOUSEWHEEL || msg == WM_MOUSEHWHEEL) {
      if (swallowed || dragging || pointerDragging) {
        return 0;
      }
    } else if (msg == WM_INPUT) {
      const bool anyVkActive = self.pointerHasWantVk.load(std::memory_order_relaxed) ||
                               pDragAny || pSwalVkAny || VkAnySet(self.pointerEatNextWinUpVkBits);
      const bool pObserveRaw = self.pointerObserveRawDrag.load(std::memory_order_relaxed);
      if (want || dragging || swallowed || pWant != 0 || pDrag != 0 || pSwal != 0 || anyVkActive || pObserveRaw) {
        RAWINPUTHEADER hdr{};
        UINT hSize = sizeof(hdr);
        if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_HEADER, &hdr, &hSize, sizeof(RAWINPUTHEADER)) == sizeof(hdr)) {
          if (hdr.dwType == RIM_TYPEMOUSE) {
            RAWINPUT ri{};
            UINT rSize = sizeof(ri);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &rSize, sizeof(RAWINPUTHEADER)) != UINT(-1)) {
              const USHORT bf = ri.data.mouse.usButtonFlags;
              if (swallowed || dragging) {
                if (bf & RI_MOUSE_LEFT_BUTTON_UP) {
                  self.lmbSwallowed.store(false, std::memory_order_relaxed);
                  self.lmbEatNextWinUp.store(true, std::memory_order_relaxed);
                }
                return DefWindowProcW(hwnd, msg, wp, lp);
              }
              if (want && (bf & RI_MOUSE_LEFT_BUTTON_DOWN)) {
                self.lmbSwallowed.store(true, std::memory_order_relaxed);
                self.lmbEatNextWinUp.store(false, std::memory_order_relaxed);
                return DefWindowProcW(hwnd, msg, wp, lp);
              }
              if (pointerDragging) {
                if ((ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0) {
                  if (ri.data.mouse.lLastX != 0) self.rawDragDx.fetch_add(ri.data.mouse.lLastX, std::memory_order_relaxed);
                  if (ri.data.mouse.lLastY != 0) self.rawDragDy.fetch_add(ri.data.mouse.lLastY, std::memory_order_relaxed);
                }
                uint8_t upMask = 0;
                if (bf & RI_MOUSE_LEFT_BUTTON_UP) upMask |= 1u;
                if (bf & RI_MOUSE_RIGHT_BUTTON_UP) upMask |= 2u;
                if (bf & RI_MOUSE_MIDDLE_BUTTON_UP) upMask |= 4u;
                if (bf & RI_MOUSE_BUTTON_4_UP) upMask |= 8u;
                if (bf & RI_MOUSE_BUTTON_5_UP) upMask |= 16u;
                if (upMask != 0u) {
                  const uint8_t swalUp = upMask & pSwal;
                  if (swalUp != 0u) {
                    self.pointerSwallowedMask.fetch_and(uint8_t(~swalUp), std::memory_order_relaxed);
                    self.pointerEatNextWinUpMask.fetch_or(swalUp, std::memory_order_relaxed);
                  }
                }
                if (pDrag != 0u || pSwal != 0u) {
                  return DefWindowProcW(hwnd, msg, wp, lp);
                }
              }
              if (pObserveRaw && (ri.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0) {
                if (ri.data.mouse.lLastX != 0) self.rawDragDx.fetch_add(ri.data.mouse.lLastX, std::memory_order_relaxed);
                if (ri.data.mouse.lLastY != 0) self.rawDragDy.fetch_add(ri.data.mouse.lLastY, std::memory_order_relaxed);
              }
              uint8_t add = 0u;
              if ((pWant & 1u) && (bf & RI_MOUSE_LEFT_BUTTON_DOWN)) add |= 1u;
              if ((pWant & 2u) && (bf & RI_MOUSE_RIGHT_BUTTON_DOWN)) add |= 2u;
              if ((pWant & 4u) && (bf & RI_MOUSE_MIDDLE_BUTTON_DOWN)) add |= 4u;
              if ((pWant & 8u) && (bf & RI_MOUSE_BUTTON_4_DOWN)) add |= 8u;
              if ((pWant & 16u) && (bf & RI_MOUSE_BUTTON_5_DOWN)) add |= 16u;
              if (add != 0u) {
                self.pointerSwallowedMask.fetch_or(add, std::memory_order_relaxed);
                self.pointerEatNextWinUpMask.fetch_and(uint8_t(~add), std::memory_order_relaxed);
                return DefWindowProcW(hwnd, msg, wp, lp);
              }
            }
          } else if (hdr.dwType == RIM_TYPEKEYBOARD && anyVkActive) {
            RAWINPUT ri{};
            UINT rSize = sizeof(ri);
            if (GetRawInputData(reinterpret_cast<HRAWINPUT>(lp), RID_INPUT, &ri, &rSize, sizeof(RAWINPUTHEADER)) != UINT(-1)) {
              const uint32_t vk = ri.data.keyboard.VKey;
              if (vk >= 1u && vk < 256u) {
                const bool isBreak = (ri.data.keyboard.Flags & RI_KEY_BREAK) != 0;
                const bool isE0 = (ri.data.keyboard.Flags & RI_KEY_E0) != 0;
                const uint32_t vkEx = ResolveExtendedKeyVk(vk, ri.data.keyboard.MakeCode, isE0);
                if (!isBreak) {
                  if (handleKeyDown(vk, vkEx)) return DefWindowProcW(hwnd, msg, wp, lp);
                } else {
                  bool cleared = false;
                  if (VkBitClearTest(self.pointerSwallowedVkBits, vk)) {
                    VkBitSet(self.pointerEatNextWinUpVkBits, vk);
                    cleared = true;
                  }
                  if (vkEx != vk && VkBitClearTest(self.pointerSwallowedVkBits, vkEx)) {
                    VkBitSet(self.pointerEatNextWinUpVkBits, vkEx);
                    cleared = true;
                  }
                  if (cleared) return DefWindowProcW(hwnd, msg, wp, lp);
                }
              }
            }
          }
        }
      }
    }
    return DefSubclassProc(hwnd, msg, wp, lp);
  }

  void EnsureHookedInternal(HWND gameHwnd) noexcept {
    if (!gameHwnd || !IsWindow(gameHwnd)) return;
    if (hooked && hookedHwnd == gameHwnd) return;
    if (hooked && hookedHwnd && IsWindow(hookedHwnd)) {
      RemoveWindowSubclass(hookedHwnd, SubclassProc, kSubclassId);
    }
    hookedHwnd = nullptr;
    hooked = false;
    if (SetWindowSubclass(gameHwnd, SubclassProc, kSubclassId, 0)) {
      hookedHwnd = gameHwnd;
      hooked = true;
    }
  }

  void MaybeUnhook() noexcept {
    if (gizmoWantsHook || pointerWantsHook) return;
    if (hooked && hookedHwnd && IsWindow(hookedHwnd)) {
      RemoveWindowSubclass(hookedHwnd, SubclassProc, kSubclassId);
    }
    hookedHwnd = nullptr;
    hooked = false;
  }

  void EnsureHooked(HWND gameHwnd) noexcept {
    gizmoWantsHook = true;
    EnsureHookedInternal(gameHwnd);
  }

  void SetPointerCapture(HWND gameHwnd, bool activeHook, uint8_t wantMask, uint8_t dragMask,
                         const std::array<uint32_t, 8>* wantVkBits = nullptr,
                         const std::array<uint32_t, 8>* dragVkBits = nullptr,
                         bool draggingAny = false,
                         bool observeRawDrag = false) noexcept {
    pointerWantMask.store(activeHook ? wantMask : 0u, std::memory_order_relaxed);
    pointerDragMask.store(activeHook ? dragMask : 0u, std::memory_order_relaxed);
    bool hasWantVk = false;
    for (size_t i = 0; i < 8; ++i) {
      const uint32_t w = (activeHook && wantVkBits) ? (*wantVkBits)[i] : 0u;
      const uint32_t d = (activeHook && dragVkBits) ? (*dragVkBits)[i] : 0u;
      pointerWantVkBits[i].store(w, std::memory_order_relaxed);
      pointerDragVkBits[i].store(d, std::memory_order_relaxed);
      if ((w | d) != 0u) hasWantVk = true;
    }
    pointerHasWantVk.store(hasWantVk, std::memory_order_relaxed);
    pointerDraggingAny.store(activeHook && (draggingAny || dragMask != 0u), std::memory_order_relaxed);
    pointerObserveRawDrag.store(activeHook && observeRawDrag, std::memory_order_relaxed);
    const bool anyActiveCapture = activeHook && (wantMask != 0u || dragMask != 0u || draggingAny || hasWantVk);
    if (!anyActiveCapture) {
      pointerSwallowedMask.store(0u, std::memory_order_relaxed);
      pointerEatNextWinUpMask.store(0u, std::memory_order_relaxed);
      for (size_t i = 0; i < 8; ++i) {
        pointerSwallowedVkBits[i].store(0u, std::memory_order_relaxed);
        pointerEatNextWinUpVkBits[i].store(0u, std::memory_order_relaxed);
      }
    }
    if (!activeHook) {
      rawDragDx.store(0, std::memory_order_relaxed);
      rawDragDy.store(0, std::memory_order_relaxed);
    }
    pointerWantsHook = activeHook;
    if (activeHook) EnsureHookedInternal(gameHwnd);
    else MaybeUnhook();
  }

  void DrainRawMouseDelta(int& outDx, int& outDy) noexcept {
    outDx = rawDragDx.exchange(0, std::memory_order_relaxed);
    outDy = rawDragDy.exchange(0, std::memory_order_relaxed);
  }

  int DrainWheelDelta() noexcept {
    return wheelDeltaAccum.exchange(0, std::memory_order_relaxed);
  }

  void ClearCapture() noexcept {
    wantsLmb.store(false, std::memory_order_relaxed);
    draggingLmb.store(false, std::memory_order_relaxed);
    lmbSwallowed.store(false, std::memory_order_relaxed);
    lmbEatNextWinUp.store(false, std::memory_order_relaxed);
  }

  void ClearPointerCapture() noexcept {
    pointerWantMask.store(0u, std::memory_order_relaxed);
    pointerDragMask.store(0u, std::memory_order_relaxed);
    pointerSwallowedMask.store(0u, std::memory_order_relaxed);
    pointerEatNextWinUpMask.store(0u, std::memory_order_relaxed);
    for (size_t i = 0; i < 8; ++i) {
      pointerWantVkBits[i].store(0u, std::memory_order_relaxed);
      pointerDragVkBits[i].store(0u, std::memory_order_relaxed);
      pointerSwallowedVkBits[i].store(0u, std::memory_order_relaxed);
      pointerEatNextWinUpVkBits[i].store(0u, std::memory_order_relaxed);
    }
    pointerHasWantVk.store(false, std::memory_order_relaxed);
    pointerDraggingAny.store(false, std::memory_order_relaxed);
    pointerObserveRawDrag.store(false, std::memory_order_relaxed);
    rawDragDx.store(0, std::memory_order_relaxed);
    rawDragDy.store(0, std::memory_order_relaxed);
  }

  void ClearAllCapture() noexcept {
    ClearCapture();
    ClearPointerCapture();
  }

  void Uninstall() noexcept {
    ClearCapture();
    gizmoWantsHook = false;
    MaybeUnhook();
  }

  void UninstallAll() noexcept {
    ClearAllCapture();
    gizmoWantsHook = false;
    pointerWantsHook = false;
    MaybeUnhook();
  }
};

inline bool IsDragging() noexcept { return drag.mode != DragMode::None; }
inline bool IsHovering() noexcept { return drag.hover != HoverPart::None; }

void Hide() noexcept {
  overlay.Hide();
  drag.mode = DragMode::None;
  drag.hover = HoverPart::None;
  drag.lmbWasDown = false;
  drag.rmbWasDown = false;
  drag.rmbStartedOverViewport = false;
  drag.escWasDown = false;
  drag.enterWasDown = false;
  drag.hasLastSample = false;
  drag.targetSession = {};
  GameInputInterceptor::Instance().Uninstall();
}

void Release() noexcept {
  GameInputInterceptor::Instance().Uninstall();
  overlay.Destroy();
  drag = {};
}

bool SampleGroundY(float x, float refY, float z, const std::vector<void*>& excludedRootTransforms,
                   float& outY) noexcept {
  if (!terrainReady || !RuntimeShapes::managedAlive) return false;
  try {
    // Cast from modest height above current feet and ignore triggers so roofs, canopies,
    // invisible trigger volumes, and tall flowerbed walls cannot hijack the snap height.
    std::array<float, 3> origin{x, refY + 1.0f, z};
    std::array<float, 3> dir{0.f, -1.f, 0.f};
    float maxDist = 8.0f;
    void* hitsRaw = nullptr;
    if (api.raycastAll5) {
      int32_t mask = -5;  // Physics.DefaultRaycastLayers
      int32_t queryTrigger = 1;  // QueryTriggerInteraction.Ignore
      void* args[] = {origin.data(), dir.data(), &maxDist, &mask, &queryTrigger};
      hitsRaw = Call(api.raycastAll5, nullptr, args);
    } else if (api.raycastAll4) {
      int32_t mask = -5;
      void* args[] = {origin.data(), dir.data(), &maxDist, &mask};
      hitsRaw = Call(api.raycastAll4, nullptr, args);
    } else if (api.raycastAll3) {
      void* args[] = {origin.data(), dir.data(), &maxDist};
      hitsRaw = Call(api.raycastAll3, nullptr, args);
    }
    if (!hitsRaw) return false;
    auto hitsRef = Ref::Make(hitsRaw, false);
    size_t count = 0;
    if (!ArrayLength(hitsRef.Get(), &count) || count == 0) return false;

    bool found = false;
    float bestY = refY;
    float bestDelta = 1e30f;
    const float maxAllowedY = refY + 0.65f;
    const float minAllowedY = refY - 5.0f;
    const size_t limit = (std::min)(count, size_t(32));
    for (size_t i = 0; i < limit; ++i) {
      int32_t idx = int32_t(i);
      void* gArgs[] = {&idx};
      auto boxed = Ref::Make(Call(api.arrayGetValue, hitsRef.Get(), gArgs), false);
      if (!boxed.Get()) continue;
      void* elem = il2cpp_object_unbox(boxed.Get());
      if (!elem) continue;
      const auto normal = Scalar<std::array<float, 3>>(api.hitGetNormal, elem);
      if (!std::isfinite(normal[1]) || normal[1] < 0.60f) continue;  // Walkable surfaces only
      const auto pt = Scalar<std::array<float, 3>>(api.hitGetPoint, elem);
      if (!std::isfinite(pt[1]) || pt[1] > maxAllowedY || pt[1] < minAllowedY) continue;
      // Ignore hits belonging to any active stage actor or nearby character/entity collider;
      // ECS terrain colliders have null Transform and are accepted directly!
      if (api.hitGetTransform && FullResourceReload::api.isChild) {
        void* hitTr = nullptr;
        try { hitTr = Call(api.hitGetTransform, elem); } catch (...) {}
        if (Alive(hitTr)) {
          bool belongsToActor = false;
          for (void* rootTr : excludedRootTransforms) {
            if (!Alive(rootTr)) continue;
            if (hitTr == rootTr) { belongsToActor = true; break; }
            void* cArgs[] = {rootTr};
            if (Scalar<unsigned char>(FullResourceReload::api.isChild, hitTr, cArgs) != 0) {
              belongsToActor = true;
              break;
            }
          }
          if (belongsToActor) continue;
        }
      }
      // Choose the walkable surface CLOSEST to refY (prevents ratcheting up onto flowerbeds/tables).
      const float delta = std::abs(pt[1] - refY);
      if (!found || delta < bestDelta - 0.02f || (std::abs(delta - bestDelta) <= 0.02f && pt[1] > bestY)) {
        bestDelta = delta;
        bestY = pt[1];
        found = true;
      }
    }
    if (found) {
      outY = bestY;
      return true;
    }
  } catch (...) {}
  return false;
}

bool TryScreenPointToRay(void* cam, float unityX, float unityY,
                         std::array<float, 3>& outOrigin, std::array<float, 3>& outDir) noexcept {
  if (!rayReady || !Alive(cam)) return false;
  try {
    std::array<float, 3> sp{unityX, unityY, 0.f};
    void* args[] = {sp.data()};
    auto boxed = Ref::Make(Call(api.screenPointToRay, cam, args), false);
    if (!boxed.Get()) return false;
    void* rayPtr = il2cpp_object_unbox(boxed.Get());
    if (!rayPtr) return false;
    outOrigin = Scalar<std::array<float, 3>>(api.rayOrigin, rayPtr);
    outDir = Scalar<std::array<float, 3>>(api.rayDirection, rayPtr);
    return std::isfinite(outOrigin[0]) && std::isfinite(outOrigin[1]) && std::isfinite(outOrigin[2]) &&
           std::isfinite(outDir[0]) && std::isfinite(outDir[1]) && std::isfinite(outDir[2]);
  } catch (...) {
    return false;
  }
}

bool TryWorldToScreen(void* cam, const std::array<float, 3>& worldPos,
                      std::array<float, 3>& outScreen) noexcept {
  if (!api.worldToScreenPoint || !Alive(cam)) return false;
  try {
    std::array<float, 3> wp = worldPos;
    void* args[] = {wp.data()};
    outScreen = Scalar<std::array<float, 3>>(api.worldToScreenPoint, cam, args);
    return std::isfinite(outScreen[0]) && std::isfinite(outScreen[1]) && std::isfinite(outScreen[2]);
  } catch (...) {
    return false;
  }
}

namespace Raster {
struct RGBA { uint8_t r, g, b, a; };

inline float Smoothstep(float e0, float e1, float x) noexcept {
  const float t = std::clamp((x - e0) / (e1 - e0), 0.f, 1.f);
  return t * t * (3.f - 2.f * t);
}

inline void CompositePremul(float& r, float& g, float& b, float& a,
                            float sr, float sg, float sb, float sa) noexcept {
  if (sa <= 0.0015f) return;
  sa = std::clamp(sa, 0.f, 1.f);
  const float inv = 1.f - sa;
  r = sr * sa + r * inv;
  g = sg * sa + g * inv;
  b = sb * sa + b * inv;
  a = sa + a * inv;
}

inline uint32_t PackPremul(float r, float g, float b, float a) noexcept {
  const uint32_t oa = uint32_t(std::clamp(a, 0.f, 1.f) * 255.f + 0.5f);
  const uint32_t or_ = uint32_t(std::clamp(r, 0.f, 1.f) * 255.f + 0.5f);
  const uint32_t og = uint32_t(std::clamp(g, 0.f, 1.f) * 255.f + 0.5f);
  const uint32_t ob = uint32_t(std::clamp(b, 0.f, 1.f) * 255.f + 0.5f);
  return (oa << 24) | (or_ << 16) | (og << 8) | ob;
}

inline void BlendPixel(uint32_t* bits, int w, int h, int x, int y, RGBA c, float cov) noexcept {
  if (x < 0 || y < 0 || x >= w || y >= h || cov <= 0.002f) return;
  const float sa = (float(c.a) / 255.f) * std::clamp(cov, 0.f, 1.f);
  if (sa <= 0.002f) return;
  uint32_t& dst = bits[size_t(y) * size_t(w) + size_t(x)];
  const float da = float((dst >> 24) & 0xFFu) / 255.f;
  const float dr = float((dst >> 16) & 0xFFu) / 255.f;
  const float dg = float((dst >> 8) & 0xFFu) / 255.f;
  const float db = float(dst & 0xFFu) / 255.f;
  const float inv = 1.f - sa;
  dst = PackPremul((float(c.r) / 255.f) * sa + dr * inv,
                   (float(c.g) / 255.f) * sa + dg * inv,
                   (float(c.b) / 255.f) * sa + db * inv,
                   sa + da * inv);
}

inline float DistPointToSeg2DT(float px, float py, float ax, float ay, float bx, float by, float& outT) noexcept {
  const float dx = bx - ax, dy = by - ay;
  const float len2 = dx * dx + dy * dy;
  outT = len2 > 1e-8f ? std::clamp(((px - ax) * dx + (py - ay) * dy) / len2, 0.f, 1.f) : 0.f;
  const float cx = ax + outT * dx, cy = ay + outT * dy;
  return std::hypot(px - cx, py - cy);
}

inline float DistPointToSeg2D(float px, float py, float ax, float ay, float bx, float by) noexcept {
  float t = 0.f;
  return DistPointToSeg2DT(px, py, ax, ay, bx, by, t);
}

inline void DrawFilledTriangleAA(uint32_t* bits, int w, int h,
                                 float x0, float y0, float x1, float y1, float x2, float y2,
                                 RGBA fill, RGBA halo) noexcept {
  const int minX = (std::max)(0, int(std::floor((std::min)({x0, x1, x2}) - 3.f)));
  const int maxX = (std::min)(w - 1, int(std::ceil((std::max)({x0, x1, x2}) + 3.f)));
  const int minY = (std::max)(0, int(std::floor((std::min)({y0, y1, y2}) - 3.f)));
  const int maxY = (std::min)(h - 1, int(std::ceil((std::max)({y0, y1, y2}) + 3.f)));
  const float area = (x1 - x0) * (y2 - y0) - (y1 - y0) * (x2 - x0);
  if (std::abs(area) < 1e-3f) return;
  const float sign = area > 0.f ? 1.f : -1.f;
  auto edgeDist = [&](float px, float py, float ax, float ay, float bx, float by) noexcept {
    const float ex = bx - ax, ey = by - ay;
    const float len = std::hypot(ex, ey);
    return len > 1e-5f ? (((px - ax) * ey - (py - ay) * ex) * sign / len) : 1e5f;
  };
  for (int y = minY; y <= maxY; ++y) {
    const float py = float(y) + 0.5f;
    for (int x = minX; x <= maxX; ++x) {
      const float px = float(x) + 0.5f;
      const float sd = (std::max)({edgeDist(px, py, x0, y0, x1, y1),
                                   edgeDist(px, py, x1, y1, x2, y2),
                                   edgeDist(px, py, x2, y2, x0, y0)});
      if (sd > 2.8f) continue;
      if (halo.a > 0 && sd > -0.6f) {
        const float hCov = Smoothstep(2.6f, 0.0f, sd);
        BlendPixel(bits, w, h, x, y, halo, hCov);
      }
      const float fCov = Smoothstep(0.75f, -0.55f, sd);
      if (fCov > 0.002f) BlendPixel(bits, w, h, x, y, fill, fCov);
    }
  }
}

inline void DrawSegmentAA(uint32_t* bits, int w, int h, float x0, float y0, float x1, float y1,
                          float radius, RGBA c, int clipW = -1) noexcept {
  const int effW = clipW > 0 ? (std::min)(clipW, w) : w;
  const float pad = radius + 1.5f;
  const int minX = (std::max)(0, int(std::floor((std::min)(x0, x1) - pad)));
  const int maxX = (std::min)(effW - 1, int(std::ceil((std::max)(x0, x1) + pad)));
  const int minY = (std::max)(0, int(std::floor((std::min)(y0, y1) - pad)));
  const int maxY = (std::min)(h - 1, int(std::ceil((std::max)(y0, y1) + pad)));
  if (minX > maxX || minY > maxY) return;

  const float dx = x1 - x0;
  const float dy = y1 - y0;
  const float len2 = dx * dx + dy * dy;
  const float rCut = radius + 1.1f;
  const float rCut2 = rCut * rCut;
  if (len2 < 1e-6f) {
    for (int y = minY; y <= maxY; ++y) {
      const float ey = (float(y) + 0.5f) - y0;
      for (int x = minX; x <= maxX; ++x) {
        const float ex = (float(x) + 0.5f) - x0;
        const float d2 = ex * ex + ey * ey;
        if (d2 < rCut2) {
          BlendPixel(bits, w, h, x, y, c, std::clamp(radius + 0.7f - std::sqrt(d2), 0.f, 1.f));
        }
      }
    }
    return;
  }

  // O(L * radius) major-axis band scan (vs O(W * H) AABB scan): cuts diagonal full-viewport line cost by >1000x!
  const float invLen2 = 1.f / len2;
  if (std::abs(dx) >= std::abs(dy)) {
    const float invDx = 1.f / dx;
    const float slope = dy * invDx;
    const float yHalf = pad * std::sqrt(1.f + slope * slope) + 0.6f;
    for (int x = minX; x <= maxX; ++x) {
      const float px = float(x) + 0.5f;
      const float tApprox = std::clamp((px - x0) * invDx, 0.f, 1.f);
      const float yc = y0 + dy * tApprox;
      const int yLo = (std::max)(minY, int(std::floor(yc - yHalf)));
      const int yHi = (std::min)(maxY, int(std::ceil(yc + yHalf)));
      for (int y = yLo; y <= yHi; ++y) {
        const float py = float(y) + 0.5f;
        const float t = std::clamp(((px - x0) * dx + (py - y0) * dy) * invLen2, 0.f, 1.f);
        const float ex = px - (x0 + t * dx);
        const float ey = py - (y0 + t * dy);
        const float d2 = ex * ex + ey * ey;
        if (d2 < rCut2) {
          BlendPixel(bits, w, h, x, y, c, std::clamp(radius + 0.7f - std::sqrt(d2), 0.f, 1.f));
        }
      }
    }
  } else {
    const float invDy = 1.f / dy;
    const float invSlope = dx * invDy;
    const float xHalf = pad * std::sqrt(1.f + invSlope * invSlope) + 0.6f;
    for (int y = minY; y <= maxY; ++y) {
      const float py = float(y) + 0.5f;
      const float tApprox = std::clamp((py - y0) * invDy, 0.f, 1.f);
      const float xc = x0 + dx * tApprox;
      const int xLo = (std::max)(minX, int(std::floor(xc - xHalf)));
      const int xHi = (std::min)(maxX, int(std::ceil(xc + xHalf)));
      for (int x = xLo; x <= xHi; ++x) {
        const float px = float(x) + 0.5f;
        const float t = std::clamp(((px - x0) * dx + (py - y0) * dy) * invLen2, 0.f, 1.f);
        const float ex = px - (x0 + t * dx);
        const float ey = py - (y0 + t * dy);
        const float d2 = ex * ex + ey * ey;
        if (d2 < rCut2) {
          BlendPixel(bits, w, h, x, y, c, std::clamp(radius + 0.7f - std::sqrt(d2), 0.f, 1.f));
        }
      }
    }
  }
}

inline void DrawRoundedRectAA(uint32_t* bits, int w, int h,
                              float x0, float y0, float x1, float y1, float rad,
                              RGBA fill, RGBA border, float borderPx) noexcept {
  const float cx = 0.5f * (x0 + x1), cy = 0.5f * (y0 + y1);
  const float hx = (std::max)(0.f, 0.5f * (x1 - x0) - rad);
  const float hy = (std::max)(0.f, 0.5f * (y1 - y0) - rad);
  const int minX = (std::max)(0, int(std::floor(x0 - 3.f)));
  const int maxX = (std::min)(w - 1, int(std::ceil(x1 + 3.f)));
  const int minY = (std::max)(0, int(std::floor(y0 - 3.f)));
  const int maxY = (std::min)(h - 1, int(std::ceil(y1 + 3.f)));
  for (int y = minY; y <= maxY; ++y) {
    const float py = float(y) + 0.5f;
    for (int x = minX; x <= maxX; ++x) {
      const float px = float(x) + 0.5f;
      const float qx = std::abs(px - cx) - hx;
      const float qy = std::abs(py - cy) - hy;
      const float sd = std::hypot((std::max)(qx, 0.f), (std::max)(qy, 0.f)) +
                       (std::min)((std::max)(qx, qy), 0.f) - rad;
      if (sd > 2.5f) continue;
      if (sd > -1.0f && sd < 2.5f) {
        const float sh = Smoothstep(2.5f, 0.f, sd) * 0.35f;
        BlendPixel(bits, w, h, x, y, RGBA{6, 9, 14, 255}, sh);
      }
      const float fillCov = Smoothstep(0.6f, -0.6f, sd);
      if (fillCov > 0.002f) BlendPixel(bits, w, h, x, y, fill, fillCov);
      if (borderPx > 0.f) {
        const float bd = std::abs(sd + borderPx * 0.5f) - borderPx * 0.5f;
        const float bCov = Smoothstep(0.7f, -0.4f, bd);
        if (bCov > 0.002f) BlendPixel(bits, w, h, x, y, border, bCov);
      }
    }
  }
}

// Crisp minimalist vector stroke glyphs for live yaw readout badge (0-9, +, -, °).
inline void DrawTinyGlyph(uint32_t* bits, int w, int h, char ch, float x, float y,
                          float gw, float gh, float stroke, RGBA col) noexcept {
  auto seg = [&](float ax, float ay, float bx, float by) {
    DrawSegmentAA(bits, w, h, x + ax * gw, y + ay * gh, x + bx * gw, y + by * gh, stroke, col);
  };
  switch (ch) {
    case '0': seg(0.15f,0,0.85f,0); seg(0.85f,0,0.85f,1); seg(0.85f,1,0.15f,1); seg(0.15f,1,0.15f,0); break;
    case '1': seg(0.32f,0.18f,0.55f,0); seg(0.55f,0,0.55f,1); seg(0.25f,1,0.85f,1); break;
    case '2': seg(0.15f,0.15f,0.85f,0.0f); seg(0.85f,0.0f,0.85f,0.45f); seg(0.85f,0.45f,0.15f,0.52f); seg(0.15f,0.52f,0.15f,1); seg(0.15f,1,0.85f,1); break;
    case '3': seg(0.15f,0,0.85f,0); seg(0.85f,0,0.85f,1); seg(0.25f,0.5f,0.85f,0.5f); seg(0.15f,1,0.85f,1); break;
    case '4': seg(0.15f,0,0.15f,0.55f); seg(0.15f,0.55f,0.88f,0.55f); seg(0.72f,0,0.72f,1); break;
    case '5': seg(0.85f,0,0.15f,0); seg(0.15f,0,0.15f,0.48f); seg(0.15f,0.48f,0.85f,0.48f); seg(0.85f,0.48f,0.85f,1); seg(0.85f,1,0.15f,1); break;
    case '6': seg(0.82f,0,0.15f,0); seg(0.15f,0,0.15f,1); seg(0.15f,1,0.85f,1); seg(0.85f,1,0.85f,0.5f); seg(0.85f,0.5f,0.15f,0.5f); break;
    case '7': seg(0.15f,0,0.85f,0); seg(0.85f,0,0.38f,1); break;
    case '8': seg(0.15f,0,0.85f,0); seg(0.85f,0,0.85f,1); seg(0.85f,1,0.15f,1); seg(0.15f,1,0.15f,0); seg(0.15f,0.5f,0.85f,0.5f); break;
    case '9': seg(0.15f,1,0.85f,1); seg(0.85f,1,0.85f,0); seg(0.85f,0,0.15f,0); seg(0.15f,0,0.15f,0.5f); seg(0.15f,0.5f,0.85f,0.5f); break;
    case '+': seg(0.5f,0.22f,0.5f,0.78f); seg(0.16f,0.5f,0.84f,0.5f); break;
    case '-': seg(0.16f,0.5f,0.84f,0.5f); break;
    case '.': seg(0.45f,0.88f,0.55f,0.96f); break;
    case 'd': seg(0.25f,0.06f,0.65f,0.06f); seg(0.65f,0.06f,0.65f,0.36f); seg(0.65f,0.36f,0.25f,0.36f); seg(0.25f,0.36f,0.25f,0.06f); break;
    case 'X': seg(0.14f,0.06f,0.86f,0.94f); seg(0.86f,0.06f,0.14f,0.94f); break;
    case 'Y': seg(0.14f,0.06f,0.50f,0.50f); seg(0.86f,0.06f,0.50f,0.50f); seg(0.50f,0.50f,0.50f,0.94f); break;
    case 'Z': seg(0.14f,0.06f,0.86f,0.06f); seg(0.86f,0.06f,0.14f,0.94f); seg(0.14f,0.94f,0.86f,0.94f); break;
    case 'm': seg(0.08f,0.94f,0.08f,0.36f); seg(0.08f,0.36f,0.50f,0.36f); seg(0.50f,0.36f,0.50f,0.94f); seg(0.50f,0.36f,0.92f,0.36f); seg(0.92f,0.36f,0.92f,0.94f); break;
    case ' ': break;
    default: break;
  }
}

struct Homography3x3 {
  float m[9]{};    // ground square [0,1]^2 -> screen (x*w, y*w, w)
  float inv[9]{};  // screen (px, py, 1) -> ground square (q0*w, q1*w, w)
  float halfExtent = 0.65f;
  float centerSign = 1.f;
  bool valid = false;

  bool Build(float s, float x0, float y0, float x1, float y1, float x2, float y2, float x3, float y3) noexcept {
    halfExtent = s;
    const float dx1 = x1 - x2, dx2 = x3 - x2;
    const float sx = x0 - x1 + x2 - x3;
    const float dy1 = y1 - y2, dy2 = y3 - y2;
    const float sy = y0 - y1 + y2 - y3;
    const float det = dx1 * dy2 - dx2 * dy1;
    if (std::abs(det) < 1e-4f) return false;
    const float g = (sx * dy2 - sy * dx2) / det;
    const float h = (dx1 * sy - dy1 * sx) / det;
    const float a = x1 - x0 + g * x1;
    const float b = x3 - x0 + h * x3;
    const float c = x0;
    const float d = y1 - y0 + g * y1;
    const float e = y3 - y0 + h * y3;
    const float f = y0;
    m[0] = a; m[1] = b; m[2] = c;
    m[3] = d; m[4] = e; m[5] = f;
    m[6] = g; m[7] = h; m[8] = 1.f;

    // Adjugate inverse (exact projective inverse up to non-zero scale).
    const float i0 = e * 1.f - f * h;
    const float i1 = c * h - b * 1.f;
    const float i2 = b * f - c * e;
    const float i3 = f * g - d * 1.f;
    const float i4 = a * 1.f - c * g;
    const float i5 = c * d - a * f;
    const float i6 = d * h - e * g;
    const float i7 = b * g - a * h;
    const float i8 = a * e - b * d;
    const float fullDet = a * i0 + b * i3 + c * i6;
    if (!std::isfinite(fullDet) || std::abs(fullDet) < 1e-6f) return false;
    const float invDet = 1.f / fullDet;
    inv[0] = i0 * invDet; inv[1] = i1 * invDet; inv[2] = i2 * invDet;
    inv[3] = i3 * invDet; inv[4] = i4 * invDet; inv[5] = i5 * invDet;
    inv[6] = i6 * invDet; inv[7] = i7 * invDet; inv[8] = i8 * invDet;
    float cx = 0.f, cy = 0.f;
    if (!Forward(0.f, 0.f, cx, cy)) return false;
    const float cw = inv[6] * cx + inv[7] * cy + inv[8];
    if (!std::isfinite(cw) || std::abs(cw) < 1e-6f) return false;
    centerSign = cw >= 0.f ? 1.f : -1.f;
    valid = true;
    return true;
  }

  bool Forward(float u, float v, float& outX, float& outY) const noexcept {
    const float q0 = (u + halfExtent) / (2.f * halfExtent);
    const float q1 = (v + halfExtent) / (2.f * halfExtent);
    const float w = m[6] * q0 + m[7] * q1 + m[8];
    if (!std::isfinite(w) || w <= 1e-4f) return false;
    outX = (m[0] * q0 + m[1] * q1 + m[2]) / w;
    outY = (m[3] * q0 + m[4] * q1 + m[5]) / w;
    return std::isfinite(outX) && std::isfinite(outY);
  }

  bool UnprojectWithJacobian(float px, float py, float& u, float& v,
                             float& dudx, float& dudy, float& dvdx, float& dvdy) const noexcept {
    const float w = inv[6] * px + inv[7] * py + inv[8];
    if (w * centerSign <= 1e-5f) return false;
    const float iw = 1.f / w;
    const float q0 = (inv[0] * px + inv[1] * py + inv[2]) * iw;
    const float q1 = (inv[3] * px + inv[4] * py + inv[5]) * iw;
    const float sc = 2.f * halfExtent;
    u = (2.f * q0 - 1.f) * halfExtent;
    v = (2.f * q1 - 1.f) * halfExtent;
    dudx = sc * (inv[0] - q0 * inv[6]) * iw;
    dudy = sc * (inv[1] - q0 * inv[7]) * iw;
    dvdx = sc * (inv[3] - q1 * inv[6]) * iw;
    dvdy = sc * (inv[4] - q1 * inv[7]) * iw;
    return true;
  }
};
}  // namespace Raster

// Shared camera-distance-adaptive 3D axis length + near-plane-safe projection so both
// UpdateVisual() and UpdateInteraction() stay 1:1 aligned and compact even at 25cm camera close-up!
inline float ComputeEffectiveAxisLen(float ringRadius, float originDepth) noexcept {
  const float baseLen = std::clamp(ringRadius * 0.74f, 0.68f, 1.38f);
  if (originDepth > 0.f && originDepth < 2.6f) {
    return std::clamp(originDepth * 0.24f, 0.14f, baseLen);
  }
  return baseLen;
}

inline bool ProjectAxisTipUnity(void* cam, const std::array<float, 3>& originW,
                                const std::array<float, 3>& dirW, float axisLen,
                                float origUx, float origUy, float maxScreenPx,
                                std::array<float, 3>& outTipUnity) noexcept {
  for (float frac : {1.0f, 0.5f, 0.25f}) {
    std::array<float, 3> sp{};
    const float len = axisLen * frac;
    if (!TryWorldToScreen(cam,
                          {originW[0] + dirW[0] * len,
                           originW[1] + dirW[1] * len,
                           originW[2] + dirW[2] * len},
                          sp) ||
        sp[2] <= 0.22f) {
      continue;
    }
    const float vx = sp[0] - origUx;
    const float vy = sp[1] - origUy;
    const float segLen = std::hypot(vx, vy);
    if (!std::isfinite(segLen) || segLen < 1e-3f) return false;
    const float targetLen =
        (frac < 0.99f) ? (std::min)(maxScreenPx, segLen / frac) : (std::min)(maxScreenPx, segLen);
    const float s = targetLen / segLen;
    outTipUnity = {origUx + vx * s, origUy + vy * s, sp[2]};
    return true;
  }
  return false;
}

void UpdateVisual(void* cam, const std::array<float, 3>& centerPos, const std::array<float, 4>& stageRot,
                  float radius, HoverPart hover, DragMode mode, bool focused,
                  float rotDeltaDeg = 0.f, float totalYawDeg = 0.f,
                  bool showAxes3d = true, float axisDelta = 0.f, bool pendingPlacement = false) noexcept {
  if (!visualReady || !focused || !Alive(cam) ||
      RuntimeControls::panel.modsHidden.load(std::memory_order_relaxed) ||
      RuntimeControls::panel.stopping.load(std::memory_order_relaxed)) {
    overlay.Hide();
    return;
  }
  HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
  if (!gameHwnd || !IsWindow(gameHwnd) || IsIconic(gameHwnd) || !IsWindowVisible(gameHwnd)) {
    overlay.Hide();
    return;
  }
  RECT clientRect{};
  if (!GetClientRect(gameHwnd, &clientRect)) { overlay.Hide(); return; }
  const int cw = clientRect.right - clientRect.left;
  const int ch = clientRect.bottom - clientRect.top;
  if (cw <= 16 || ch <= 16) { overlay.Hide(); return; }
  POINT clientOrigin{0, 0};
  if (!ClientToScreen(gameHwnd, &clientOrigin)) { overlay.Hide(); return; }

  int pw = cw, ph = ch;
  try {
    if (api.getPixelWidth && api.getPixelHeight) {
      const int camW = Scalar<int>(api.getPixelWidth, cam);
      const int camH = Scalar<int>(api.getPixelHeight, cam);
      if (camW > 0 && camH > 0) { pw = camW; ph = camH; }
    }
  } catch (...) {}

  struct Pt2 { float x = 0.f, y = 0.f, z = 0.f; bool ok = false; };
  auto project = [&](const std::array<float, 3>& wp) -> Pt2 {
    std::array<float, 3> sp{};
    if (!TryWorldToScreen(cam, wp, sp) || sp[2] <= 0.22f) return {};
    const float sx = (sp[0] / float(pw)) * float(cw);
    const float sy = (1.0f - sp[1] / float(ph)) * float(ch);
    if (!std::isfinite(sx) || !std::isfinite(sy)) return {};
    return {sx, sy, sp[2], true};
  };

  auto fwd = EiemContactIk::QuatRotate(stageRot, {0.f, 0.f, 1.f});
  fwd[1] = 0.f;
  const float fl = std::sqrt(fwd[0] * fwd[0] + fwd[2] * fwd[2]);
  if (fl > 1e-4f) { fwd[0] /= fl; fwd[2] /= fl; }
  else { fwd = {0.f, 0.f, 1.f}; }
  const std::array<float, 3> right{fwd[2], 0.f, -fwd[0]};

  const float yLift = centerPos[1] + 0.03f;
  auto ptAt = [&](float uNorm, float vNorm) -> std::array<float, 3> {
    const float fd = uNorm * radius;
    const float rd = vNorm * radius;
    return {centerPos[0] + fwd[0] * fd + right[0] * rd, yLift,
            centerPos[2] + fwd[2] * fd + right[2] * rd};
  };

  // Build exact 3x3 ground-plane projective homography using only 4 WorldToScreenPoint calls!
  Raster::Homography3x3 H;
  for (float s : {0.65f, 0.35f, 0.18f}) {
    const Pt2 p0 = project(ptAt(-s, -s));
    const Pt2 p1 = project(ptAt(+s, -s));
    const Pt2 p2 = project(ptAt(+s, +s));
    const Pt2 p3 = project(ptAt(-s, +s));
    if (p0.ok && p1.ok && p2.ok && p3.ok &&
        H.Build(s, p0.x, p0.y, p1.x, p1.y, p2.x, p2.y, p3.x, p3.y)) {
      break;
    }
  }
  if (!H.valid) {
    overlay.Hide();
    return;
  }

  // Smooth hover/active glow transitions with exact convergence snap so static frames hit dirty-skip!
  const float wantRot = (mode == DragMode::Rotate) ? 1.f : ((mode == DragMode::None && hover == HoverPart::Ring) ? 0.85f : 0.f);
  const float wantMove = (mode == DragMode::Move) ? 1.f : ((mode == DragMode::None && hover == HoverPart::Move) ? 0.85f : 0.f);
  const float wantAxis[3] = {
      (mode == DragMode::AxisX) ? 1.f : ((mode == DragMode::None && hover == HoverPart::AxisX) ? 0.85f : 0.f),
      (mode == DragMode::AxisY) ? 1.f : ((mode == DragMode::None && hover == HoverPart::AxisY) ? 0.85f : 0.f),
      (mode == DragMode::AxisZ) ? 1.f : ((mode == DragMode::None && hover == HoverPart::AxisZ) ? 0.85f : 0.f),
  };
  drag.rotGlowAnim = std::abs(wantRot - drag.rotGlowAnim) < 1e-3f ? wantRot : (drag.rotGlowAnim + (wantRot - drag.rotGlowAnim) * 0.28f);
  drag.moveGlowAnim = std::abs(wantMove - drag.moveGlowAnim) < 1e-3f ? wantMove : (drag.moveGlowAnim + (wantMove - drag.moveGlowAnim) * 0.28f);
  for (int i = 0; i < 3; ++i) {
    drag.axisGlowAnim[i] = std::abs(wantAxis[i] - drag.axisGlowAnim[i]) < 1e-3f
                               ? wantAxis[i]
                               : (drag.axisGlowAnim[i] + (wantAxis[i] - drag.axisGlowAnim[i]) * 0.28f);
  }
  const float rotHi = drag.rotGlowAnim;
  const float moveHi = drag.moveGlowAnim;

  // Project 3D X (right), Y (world up), Z (forward) translation axes anchored at stage center,
  // adapting length smoothly when zoomed in so arrows stay crisp/bounded instead of exploding off-screen!
  const std::array<float, 3> axisOriginW{centerPos[0], centerPos[1] + 0.04f, centerPos[2]};
  const std::array<float, 3> axisDirsW[3] = {right, {0.f, 1.f, 0.f}, fwd};
  Pt2 axisOriginS{};
  Pt2 axisTipS[3]{};
  if (showAxes3d) {
    std::array<float, 3> origU{};
    if (TryWorldToScreen(cam, axisOriginW, origU) && origU[2] > 0.22f &&
        std::isfinite(origU[0]) && std::isfinite(origU[1])) {
      axisOriginS = {(origU[0] / float(pw)) * float(cw), (1.0f - origU[1] / float(ph)) * float(ch), origU[2], true};
      const float axisLen = ComputeEffectiveAxisLen(radius, origU[2]);
      const float maxAxisPx = std::clamp(float(ph) * 0.18f, 140.f, 240.f);
      for (int i = 0; i < 3; ++i) {
        std::array<float, 3> tipU{};
        if (ProjectAxisTipUnity(cam, axisOriginW, axisDirsW[i], axisLen, origU[0], origU[1], maxAxisPx, tipU)) {
          axisTipS[i] = {(tipU[0] / float(pw)) * float(cw), (1.0f - tipU[1] / float(ph)) * float(ch), tipU[2], true};
        }
      }
    }
  }

  // Compute tight screen bounding box from 32 CPU-projected points on outer halo radius + 3D axis tips,
  // tracking the ground ring sub-rect separately so the SDF loop skips empty sky above the green Y axis!
  static constexpr float kTwoPi = 6.2831853071795864769f;
  static constexpr float kPi = 3.14159265358979323846f;
  const float outerBoundR = 1.32f;
  float minX = 1e9f, minY = 1e9f, maxX = -1e9f, maxY = -1e9f;
  float ringMinX = 1e9f, ringMinY = 1e9f, ringMaxX = -1e9f, ringMaxY = -1e9f;
  int validPts = 0;
  auto growPt = [&](float sx, float sy) {
    if (!std::isfinite(sx) || !std::isfinite(sy)) return;
    minX = (std::min)(minX, sx);
    minY = (std::min)(minY, sy);
    maxX = (std::max)(maxX, sx);
    maxY = (std::max)(maxY, sy);
    ++validPts;
  };
  auto growRingPt = [&](float sx, float sy) {
    if (!std::isfinite(sx) || !std::isfinite(sy)) return;
    const float csx = std::clamp(sx, -float(cw), float(cw) * 2.f);
    const float csy = std::clamp(sy, -float(ch), float(ch) * 2.f);
    ringMinX = (std::min)(ringMinX, csx);
    ringMinY = (std::min)(ringMinY, csy);
    ringMaxX = (std::max)(ringMaxX, csx);
    ringMaxY = (std::max)(ringMaxY, csy);
    growPt(csx, csy);
  };
  for (int i = 0; i < 32; ++i) {
    const float a = (float(i) / 32.f) * kTwoPi;
    float sx = 0.f, sy = 0.f;
    if (H.Forward(std::cos(a) * outerBoundR, std::sin(a) * outerBoundR, sx, sy)) growRingPt(sx, sy);
  }
  float centerSx = 0.f, centerSy = 0.f;
  const bool centerOk = H.Forward(0.f, 0.f, centerSx, centerSy);
  if (centerOk) growRingPt(centerSx, centerSy);
  if (showAxes3d && axisOriginS.ok) {
    growPt(axisOriginS.x, axisOriginS.y);
    for (int i = 0; i < 3; ++i) {
      if (axisTipS[i].ok) {
        growPt(axisTipS[i].x - 24.f, axisTipS[i].y - 24.f);
        growPt(axisTipS[i].x + 24.f, axisTipS[i].y + 24.f);
      }
    }
  }
  const bool isAxisDrag = (mode == DragMode::AxisX || mode == DragMode::AxisY || mode == DragMode::AxisZ);
  float badgeSx = centerSx, badgeSy = centerSy - 34.f;
  if (isAxisDrag && showAxes3d) {
    const int ai = mode == DragMode::AxisX ? 0 : (mode == DragMode::AxisY ? 1 : 2);
    if (axisTipS[ai].ok) {
      badgeSx = axisTipS[ai].x;
      badgeSy = axisTipS[ai].y - 26.f;
    }
  }
  if ((mode == DragMode::Rotate || isAxisDrag) && centerOk) {
    growPt(badgeSx - 56.f, badgeSy - 18.f);
    growPt(badgeSx + 56.f, badgeSy + 18.f);
  }

  if (validPts < 4 || maxX < 0.f || maxY < 0.f || minX > float(cw) || minY > float(ch)) {
    overlay.Hide();
    return;
  }

  constexpr int kPad = 16;
  const int boxL = std::clamp(int(std::floor(std::clamp(minX, float(-kPad), float(cw)))) - kPad, 0, cw - 1);
  const int boxT = std::clamp(int(std::floor(std::clamp(minY, float(-kPad), float(ch)))) - kPad, 0, ch - 1);
  const int boxR = std::clamp(int(std::ceil(std::clamp(maxX, 0.f, float(cw + kPad)))) + kPad, boxL + 1, cw);
  const int boxB = std::clamp(int(std::ceil(std::clamp(maxY, 0.f, float(ch + kPad)))) + kPad, boxT + 1, ch);
  const int bw = boxR - boxL;
  const int bh = boxB - boxT;
  if (bw <= 2 || bh <= 2 || bw > 4096 || bh > 4096) {
    overlay.Hide();
    return;
  }

  if (!overlay.EnsureWindow() || !overlay.EnsureSurface(bw, bh)) return;
  overlay.PumpMessages();

  const int dstX = clientOrigin.x + boxL;
  const int dstY = clientOrigin.y + boxT;
  int degIntCur = int(std::lround(totalYawDeg));
  if (degIntCur == -180) degIntCur = 180;
  float curAxisTips[8]{
      showAxes3d && axisOriginS.ok ? axisOriginS.x : 0.f,
      showAxes3d && axisOriginS.ok ? axisOriginS.y : 0.f,
      showAxes3d && axisTipS[0].ok ? axisTipS[0].x : 0.f,
      showAxes3d && axisTipS[0].ok ? axisTipS[0].y : 0.f,
      showAxes3d && axisTipS[1].ok ? axisTipS[1].x : 0.f,
      showAxes3d && axisTipS[1].ok ? axisTipS[1].y : 0.f,
      showAxes3d && axisTipS[2].ok ? axisTipS[2].x : 0.f,
      showAxes3d && axisTipS[2].ok ? axisTipS[2].y : 0.f,
  };
  if (overlay.visible && overlay.hasVisualCache &&
      overlay.lastDstX == dstX && overlay.lastDstY == dstY &&
      overlay.lastBw == bw && overlay.lastBh == bh &&
      overlay.lastMode == mode &&
      overlay.lastShowAxes3d == showAxes3d &&
      overlay.lastPendingPlacement == pendingPlacement &&
      std::abs(overlay.lastRotHi - rotHi) < 1e-4f &&
      std::abs(overlay.lastMoveHi - moveHi) < 1e-4f &&
      std::abs(overlay.lastAxisHi[0] - drag.axisGlowAnim[0]) < 1e-4f &&
      std::abs(overlay.lastAxisHi[1] - drag.axisGlowAnim[1]) < 1e-4f &&
      std::abs(overlay.lastAxisHi[2] - drag.axisGlowAnim[2]) < 1e-4f &&
      (!isAxisDrag || std::abs(overlay.lastAxisDelta - axisDelta) < 0.005f) &&
      (mode != DragMode::Rotate || (std::abs(overlay.lastRotDelta - rotDeltaDeg) < 0.05f && overlay.lastYawInt == degIntCur))) {
    bool sameH = true;
    for (int i = 0; i < 9; ++i) {
      if (std::abs(overlay.lastInv[i] - H.inv[i]) > 1e-6f) { sameH = false; break; }
    }
    if (sameH && showAxes3d) {
      for (int i = 0; i < 8; ++i) {
        if (std::abs(overlay.lastAxisTips[i] - curAxisTips[i]) > 0.25f) { sameH = false; break; }
      }
    }
    if (sameH) return;
  }
  // Rate-limit DWM UpdateLayeredWindow redraws adaptively by overlay area so close-up zooming never stalls FPS.
  const ULONGLONG nowTick = GetTickCount64();
  const int64_t boxArea = int64_t(bw) * int64_t(bh);
  const ULONGLONG minRedrawMs = (mode != DragMode::None)
                                    ? (boxArea > 900000 ? 24ULL : 14ULL)
                                    : (boxArea > 900000 ? 48ULL : (boxArea > 350000 ? 34ULL : 28ULL));
  if (overlay.visible && overlay.hasVisualCache && overlay.lastMode == mode &&
      overlay.lastPendingPlacement == pendingPlacement && (nowTick - overlay.lastRedrawTick) < minRedrawMs) {
    return;
  }
  overlay.lastRedrawTick = nowTick;
  overlay.lastDstX = dstX;
  overlay.lastDstY = dstY;
  overlay.lastBw = bw;
  overlay.lastBh = bh;
  for (int i = 0; i < 9; ++i) overlay.lastInv[i] = H.inv[i];
  for (int i = 0; i < 3; ++i) overlay.lastAxisHi[i] = drag.axisGlowAnim[i];
  for (int i = 0; i < 8; ++i) overlay.lastAxisTips[i] = curAxisTips[i];
  overlay.lastRotHi = rotHi;
  overlay.lastMoveHi = moveHi;
  overlay.lastRotDelta = rotDeltaDeg;
  overlay.lastAxisDelta = axisDelta;
  overlay.lastYawInt = degIntCur;
  overlay.lastMode = mode;
  overlay.lastShowAxes3d = showAxes3d;
  overlay.lastPendingPlacement = pendingPlacement;
  overlay.hasVisualCache = true;
  const int stride = overlay.width;

  // Endfield Industrial-Tactical Palette (Frost-White + Cool Titanium + Signature Tactical Gold #FFE034).
  const float goldR = 1.00f, goldG = 0.878f, goldB = 0.204f;      // #FFE034 Endfield Tactical Yellow-Gold
  const float frostR = 0.955f, frostG = 0.968f, frostB = 0.988f;  // #F4F7FC Crisp Frost White
  const float ringR = frostR + (goldR - frostR) * rotHi;
  const float ringG = frostG + (goldG - frostG) * rotHi;
  const float ringB = frostB + (goldB - frostB) * rotHi;
  const float moveR = frostR + (goldR - frostR) * (moveHi * 0.42f);
  const float moveG = frostG + (goldG - frostG) * (moveHi * 0.42f);
  const float moveB = frostB + (goldB - frostB) * (moveHi * 0.42f);

  const float mainLineHalfPx = 0.95f + 0.45f * rotHi;
  const float gripRadius = 1.062f + 0.020f * rotHi;
  const float rotSweepRad = std::clamp(rotDeltaDeg, -360.f, 360.f) * (kPi / 180.f);
  const bool showSweep = (mode == DragMode::Rotate) && std::abs(rotSweepRad) > 0.015f;
  const float startAngRad = -rotSweepRad;  // start heading relative to current forward (+u = 0 rad)

  auto wrapPi = [](float a) noexcept {
    while (a > kPi) a -= kTwoPi;
    while (a < -kPi) a += kTwoPi;
    return a;
  };
  const float startCos = std::cos(startAngRad);
  const float startSin = std::sin(startAngRad);

  // Clear active surface rows via fast SIMD memset, then rasterize ground SDF ONLY inside ring's tight sub-rect!
  for (int y = 0; y < bh; ++y) {
    std::memset(overlay.bits + size_t(y) * size_t(stride), 0, size_t(bw) * sizeof(uint32_t));
  }
  const int ringX0 = std::clamp(int(std::floor(ringMinX)) - 10 - boxL, 0, bw);
  const int ringY0 = std::clamp(int(std::floor(ringMinY)) - 10 - boxT, 0, bh);
  const int ringX1 = std::clamp(int(std::ceil(ringMaxX)) + 10 - boxL, ringX0, bw);
  const int ringY1 = std::clamp(int(std::ceil(ringMaxY)) + 10 - boxT, ringY0, bh);

  const float hInv0 = H.inv[0], hInv1 = H.inv[1], hInv2 = H.inv[2];
  const float hInv3 = H.inv[3], hInv4 = H.inv[4], hInv5 = H.inv[5];
  const float hInv6 = H.inv[6], hInv7 = H.inv[7], hInv8 = H.inv[8];
  const float hHalf = H.halfExtent;
  const float hSc = 2.f * hHalf;
  const float hSign = H.centerSign;
  const float discGlassBase = 0.055f + 0.045f * moveHi;
  const float discWashScale = 0.065f + 0.12f * moveHi + 0.09f * rotHi;
  const float wR = frostR + (goldR - frostR) * (0.65f * rotHi + 0.25f * moveHi);
  const float wG = frostG + (goldG - frostG) * (0.65f * rotHi + 0.25f * moveHi);
  const float wB = frostB + (goldB - frostB) * (0.65f * rotHi + 0.25f * moveHi);

  // Single-pass analytic SDF ground-decal shader with incremental scanline homography, deferred Jacobian,
  // and adaptive close-up block stepping (4x-16x faster when camera zooms inside the ground ring, while
  // keeping 3D XYZ arrows/labels/readout pill at 100% crisp 1x1 native resolution!).
  const int64_t ringArea = int64_t(ringX1 - ringX0) * int64_t(ringY1 - ringY0);
  const int sdfStep = ringArea > 1400000 ? 4 : (ringArea > 650000 ? 3 : (ringArea > 220000 ? 2 : 1));
  const float stepF = float(sdfStep);
  const float halfStepF = 0.5f * stepF;
  const float dNum0 = hInv0 * stepF;
  const float dNum1 = hInv3 * stepF;
  const float dDen = hInv6 * stepF;
  for (int y = ringY0; y < ringY1; y += sdfStep) {
    const float py = float(boxT + y) + halfStepF;
    const float pxStart = float(boxL + ringX0) + halfStepF;
    float num0 = hInv0 * pxStart + hInv1 * py + hInv2;
    float num1 = hInv3 * pxStart + hInv4 * py + hInv5;
    float den = hInv6 * pxStart + hInv7 * py + hInv8;
    uint32_t* row = overlay.bits + size_t(y) * size_t(stride);
    const int yBlockEnd = (std::min)(y + sdfStep, ringY1);
    for (int x = ringX0; x < ringX1; x += sdfStep, num0 += dNum0, num1 += dNum1, den += dDen) {
      if (den * hSign <= 1e-5f) continue;
      const float iw = 1.f / den;
      const float q0 = num0 * iw;
      const float q1 = num1 * iw;
      const float u = hSc * q0 - hHalf;
      const float v = hSc * q1 - hHalf;
      const float r2 = u * u + v * v;
      if (r2 > 1.78f) continue;
      const float r = std::sqrt(r2);

      auto writeCell = [&](uint32_t packed) noexcept {
        if (packed == 0u) return;
        if (sdfStep == 1) {
          row[x] = packed;
        } else {
          const int xBlockEnd = (std::min)(x + sdfStep, ringX1);
          for (int by = y; by < yBlockEnd; ++by) {
            uint32_t* brow = overlay.bits + size_t(by) * size_t(stride);
            for (int bx = x; bx < xBlockEnd; ++bx) brow[bx] = packed;
          }
        }
      };

      // Fast interior disc path: between move core (0.44) and inner hairline (0.81) with no sweep,
      // only the smooth floor disc + rim wash contribute (zero Jacobian / atan2 / extra sqrt!).
      if (!showSweep && r >= 0.44f && r <= 0.81f) {
        float cr = 0.f, cg = 0.f, cb = 0.f, ca = 0.f;
        const float edgeShade = Raster::Smoothstep(0.35f, 0.99f, r);
        Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.05f, 0.08f, discGlassBase + 0.095f * edgeShade);
        if (r > 0.68f) {
          const float rimWash = Raster::Smoothstep(0.68f, 0.995f, r);
          Raster::CompositePremul(cr, cg, cb, ca, wR, wG, wB, rimWash * discWashScale);
        }
        writeCell(ca > 0.002f ? Raster::PackPremul(cr, cg, cb, ca) : 0u);
        continue;
      }

      // Exact perspective Jacobian computed ONLY for pixels near strokes/ticks/core/sweep.
      const float dudx = hSc * (hInv0 - q0 * hInv6) * iw;
      const float dudy = hSc * (hInv1 - q0 * hInv7) * iw;
      const float dvdx = hSc * (hInv3 - q1 * hInv6) * iw;
      const float dvdy = hSc * (hInv4 - q1 * hInv7) * iw;
      const float invR = r > 1e-5f ? (1.f / r) : 0.f;
      const float ur = u * invR, vr = v * invR;
      const float drdx = ur * dudx + vr * dvdx;
      const float drdy = ur * dudy + vr * dvdy;
      const float drPerPx = (std::max)(std::sqrt(drdx * drdx + drdy * drdy), 1e-5f);
      const float uvPerPx = (std::max)(0.5f * (std::sqrt(dudx * dudx + dudy * dudy) + std::sqrt(dvdx * dvdx + dvdy * dvdy)), 1e-5f);

      float cr = 0.f, cg = 0.f, cb = 0.f, ca = 0.f;

      // 1. Subtle ground-projected dark-glass floor disc + Fresnel inner rim wash (replaces crude black stroke!).
      if (r < 1.03f) {
        const float discMask = Raster::Smoothstep(1.005f, 0.975f, r);
        const float edgeShade = Raster::Smoothstep(0.35f, 0.99f, r);
        const float darkGlassAlpha = discMask * (discGlassBase + 0.095f * edgeShade);
        Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.05f, 0.08f, darkGlassAlpha);

        if (r > 0.68f) {
          const float rimWash = discMask * Raster::Smoothstep(0.68f, 0.995f, r);
          Raster::CompositePremul(cr, cg, cb, ca, wR, wG, wB, rimWash * discWashScale);
        }
      }

      // Compute atan2 lazily ONLY for pixels in the outer ring/tick/grip band or during active rotation sweep!
      const bool needAng = showSweep || (r > 0.82f && r < 1.15f);
      const float ang = needAng ? std::atan2(v, u) : 0.f;
      const float absAng = std::abs(ang);

      // 2. Live Rotation Angle Sweep Wedge + Dashed Start-Angle Spoke (active during Rotate drag!).
      if (showSweep && r > 0.16f && r < 0.99f) {
        const float rel = wrapPi(ang);
        bool inSector = false;
        float tProg = 0.f;
        if (rotSweepRad > 0.f) {
          // Swept from startAngRad (-rotSweepRad) -> 0
          float delta = -rel;
          if (delta < 0.f) delta += kTwoPi;
          if (delta <= rotSweepRad) {
            inSector = true;
            tProg = 1.f - delta / rotSweepRad;
          }
        } else {
          const float span = -rotSweepRad;
          float delta = rel;
          if (delta < 0.f) delta += kTwoPi;
          if (delta <= span) {
            inSector = true;
            tProg = 1.f - delta / span;
          }
        }
        if (inSector) {
          const float radialFade = Raster::Smoothstep(0.16f, 0.34f, r) * Raster::Smoothstep(0.995f, 0.94f, r);
          const float wedgeAlpha = radialFade * (0.05f + 0.20f * tProg * tProg);
          Raster::CompositePremul(cr, cg, cb, ca, goldR, goldG, goldB, wedgeAlpha);
        }
        // Subtle dashed reference spoke showing original heading before rotation.
        const float projStart = u * startCos + v * startSin;
        if (projStart > 0.20f && projStart < 0.97f) {
          const float perpPx = std::abs(-u * startSin + v * startCos) / uvPerPx;
          if (perpPx < 2.2f) {
            const float dash = std::fmod(projStart * 16.f, 1.f);
            if (dash < 0.52f) {
              const float spokeCov = Raster::Smoothstep(1.2f, 0.2f, perpPx);
              Raster::CompositePremul(cr, cg, cb, ca, frostR, frostG, frostB, spokeCov * 0.55f);
            }
          }
        }
      }

      // 3. Secondary Inner Precision Hairline Track (r = 0.875) with crisp front notch gap.
      if (r > 0.82f && r < 0.93f && absAng > 0.14f) {
        const float dInnerPx = std::abs(r - 0.875f) / drPerPx;
        if (dInnerPx < 2.2f) {
          const float innerCov = Raster::Smoothstep(0.95f, 0.0f, dInnerPx);
          const float gapFade = Raster::Smoothstep(0.14f, 0.20f, absAng);
          Raster::CompositePremul(cr, cg, cb, ca, ringR, ringG, ringB,
                                  innerCov * gapFade * (0.28f + 0.22f * rotHi + 0.12f * moveHi));
        }
      }

      // 4. Compass Precision Degree Ticks (36 crisp bezel ticks every 10 deg; longer cardinal ticks at 30/90 deg).
      if (r > 0.885f && r < 0.985f && absAng > 0.12f) {
        constexpr float kTickStep = kTwoPi / 36.f;  // 10 degrees
        const float tickIdx = std::round(ang / kTickStep);
        const float tickAng = tickIdx * kTickStep;
        const int idxInt = ((int(tickIdx) % 36) + 36) % 36;
        const bool isCardinal = (idxInt % 9 == 0);
        const bool isMajor = (idxInt % 3 == 0);
        const float tickInner = isCardinal ? 0.892f : (isMajor ? 0.916f : 0.938f);
        const float tickOuter = 0.976f;
        if (r >= tickInner - drPerPx && r <= tickOuter + drPerPx) {
          const float arcPx = std::abs(wrapPi(ang - tickAng)) * r / uvPerPx;
          const float halfW = isCardinal ? 0.95f : (isMajor ? 0.65f : 0.45f);
          if (arcPx < halfW + 1.1f) {
            const float radCov = Raster::Smoothstep(tickInner - drPerPx, tickInner + drPerPx * 0.5f, r) *
                                 Raster::Smoothstep(tickOuter + drPerPx, tickOuter - drPerPx * 0.5f, r);
            const float angCov = Raster::Smoothstep(halfW + 0.9f, halfW - 0.15f, arcPx);
            const float alpha = radCov * angCov * (isCardinal ? 0.72f : (isMajor ? 0.46f : 0.26f));
            const float tR = isCardinal ? (frostR + (goldR - frostR) * rotHi) : frostR;
            const float tG = isCardinal ? (frostG + (goldG - frostG) * rotHi) : frostG;
            const float tB = isCardinal ? (frostB + (goldB - frostB) * rotHi) : frostB;
            Raster::CompositePremul(cr, cg, cb, ca, tR, tG, tB, alpha);
          }
        }
      }

      // 5. Primary Precision Yaw Ring (r = 1.0) with soft grounding shadow + luminous bloom + razor hairline!
      {
        const float dRingPx = std::abs(r - 1.0f) / drPerPx;
        if (dRingPx < 8.0f) {
          // Subtle feathered grounding shadow (replaces heavy ugly black outline).
          const float shCov = Raster::Smoothstep(5.5f, 0.8f, dRingPx);
          Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.04f, 0.07f, shCov * 0.28f);
          // Soft luminous outer bloom.
          const float glowCov = Raster::Smoothstep(5.8f + 2.0f * rotHi, 0.6f, dRingPx);
          Raster::CompositePremul(cr, cg, cb, ca, ringR, ringG, ringB,
                                  glowCov * glowCov * (0.20f + 0.28f * rotHi));
          // Crisp primary ring core.
          const float coreCov = Raster::Smoothstep(mainLineHalfPx + 0.85f, mainLineHalfPx - 0.15f, dRingPx);
          Raster::CompositePremul(cr, cg, cb, ca, ringR, ringG, ringB,
                                  coreCov * (0.86f + 0.14f * rotHi));
        }
      }

      // 6. Curved Side Rotation Grip Arcs (left & right rim brackets at +-90 deg, expanding smoothly on Rotate hover).
      if (r > 1.01f && r < 1.15f) {
        const float sideAng = std::abs(absAng - 0.5f * kPi);
        const float gripSpan = 0.29f + 0.06f * rotHi;  // ~17-20 deg half-arc
        if (sideAng < gripSpan + 0.06f) {
          const float dGripPx = std::abs(r - gripRadius) / drPerPx;
          const float endCapPx = (sideAng - gripSpan) * r / uvPerPx;
          const float sdGripPx = endCapPx > 0.f ? std::hypot(dGripPx, endCapPx) : dGripPx;
          if (sdGripPx < 6.0f) {
            const float gHalfW = 1.15f + 0.65f * rotHi;
            const float shCov = Raster::Smoothstep(4.2f, 0.8f, sdGripPx);
            Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.04f, 0.07f, shCov * 0.26f);
            const float glowCov = Raster::Smoothstep(5.2f, 0.5f, sdGripPx);
            Raster::CompositePremul(cr, cg, cb, ca, goldR, goldG, goldB,
                                    glowCov * glowCov * (0.14f + 0.36f * rotHi));
            const float coreCov = Raster::Smoothstep(gHalfW + 0.8f, gHalfW - 0.15f, sdGripPx);
            const float gR = frostR + (goldR - frostR) * (0.35f + 0.65f * rotHi);
            const float gG = frostG + (goldG - frostG) * (0.35f + 0.65f * rotHi);
            const float gB = frostB + (goldB - frostB) * (0.35f + 0.65f * rotHi);
            Raster::CompositePremul(cr, cg, cb, ca, gR, gG, gB, coreCov * (0.72f + 0.28f * rotHi));
          }
        }
      }

      // 7. Endfield Signature Forward Tactical Chevron (+u side just outside ring: razor-sharp split arrow!).
      if (u > 0.94f && u < 1.32f && std::abs(v) < 0.24f) {
        const float av = std::abs(v);
        // Clean geometric arrowhead polygon: tip (1.24, 0), wing (1.065, 0.145), inner notch (1.125, 0).
        const float outerLine = (u - 1.24f) * 0.638f + av * 0.770f;
        const float backCut = (1.125f - u) * 0.924f - av * 0.382f;
        const float sdChevUv = (std::max)(outerLine, backCut);
        const float sdChevPx = sdChevUv / uvPerPx;
        if (sdChevPx < 6.0f) {
          const float shCov = Raster::Smoothstep(4.5f, 0.2f, sdChevPx);
          Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.04f, 0.07f, shCov * 0.34f);
          const float glowCov = Raster::Smoothstep(5.5f, -0.5f, sdChevPx);
          Raster::CompositePremul(cr, cg, cb, ca, goldR, goldG, goldB,
                                  glowCov * glowCov * (0.28f + 0.25f * rotHi));
          const float fillCov = Raster::Smoothstep(0.75f, -0.55f, sdChevPx);
          Raster::CompositePremul(cr, cg, cb, ca, goldR, goldG, goldB, fillCov * 0.96f);
        }
      }

      // 8. Minimalist Move Core: delicate open precision center ring + 4 sleek floating V-chevrons!
      if (r < 0.44f) {
        // Center hollow precision reticle ring (r = 0.088) + tiny center pip (r = 0.024).
        const float cRingR = 0.088f + 0.012f * moveHi;
        const float dCenterRingPx = std::abs(r - cRingR) / drPerPx;
        if (dCenterRingPx < 3.6f) {
          const float sh = Raster::Smoothstep(3.2f, 0.6f, dCenterRingPx);
          Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.04f, 0.07f, sh * 0.22f);
          const float cov = Raster::Smoothstep(1.35f + 0.3f * moveHi, 0.3f, dCenterRingPx);
          Raster::CompositePremul(cr, cg, cb, ca, moveR, moveG, moveB, cov * (0.62f + 0.34f * moveHi));
        }
        const float pipPx = (r - 0.024f) / drPerPx;
        if (pipPx < 2.2f) {
          const float cov = Raster::Smoothstep(0.8f, -0.4f, pipPx);
          const float pR = frostR + (goldR - frostR) * (0.55f + 0.45f * moveHi);
          const float pG = frostG + (goldG - frostG) * (0.55f + 0.45f * moveHi);
          const float pB = frostB + (goldB - frostB) * (0.55f + 0.45f * moveHi);
          Raster::CompositePremul(cr, cg, cb, ca, pR, pG, pB, cov * (0.85f + 0.15f * moveHi));
        }

        // 4-way minimal floating V-chevrons (aligned along +-u and +-v, expanding gently on Move hover!).
        if (r > 0.17f && r < 0.41f) {
          const float au = std::abs(u), av = std::abs(v);
          const float maj = (std::max)(au, av);
          const float min_ = (std::min)(au, av);
          const float tipAt = 0.325f + 0.025f * moveHi;
          const float wingAt = tipAt - 0.078f;
          const float wingHalf = 0.082f;
          const float segDistPx = Raster::DistPointToSeg2D(maj, min_, tipAt, 0.f, wingAt, wingHalf) / uvPerPx;
          if (segDistPx < 4.0f) {
            const float sh = Raster::Smoothstep(3.5f, 0.6f, segDistPx);
            Raster::CompositePremul(cr, cg, cb, ca, 0.03f, 0.04f, 0.07f, sh * 0.24f);
            const float strokeW = 1.05f + 0.45f * moveHi;
            const float cov = Raster::Smoothstep(strokeW + 0.8f, strokeW - 0.2f, segDistPx);
            Raster::CompositePremul(cr, cg, cb, ca, moveR, moveG, moveB, cov * (0.56f + 0.40f * moveHi));
          }
        }
      }

      writeCell(ca > 0.002f ? Raster::PackPremul(cr, cg, cb, ca) : 0u);
    }
  }

  // 8b. Depth-sorted 3D X (Red), Y (Green), Z (Blue) Translation Axes with arrowheads & crisp tip labels.
  if (showAxes3d && axisOriginS.ok) {
    int order[3] = {0, 1, 2};
    std::sort(order, order + 3, [&](int a, int b) {
      const float za = axisTipS[a].ok ? axisTipS[a].z : 1e9f;
      const float zb = axisTipS[b].ok ? axisTipS[b].z : 1e9f;
      return za > zb;  // back-to-front painter's order
    });
    const Raster::RGBA baseCols[3] = {
        {255, 78, 94, 245},   // X Red
        {62, 224, 122, 245},  // Y Green
        {76, 168, 255, 245},  // Z Blue
    };
    const char axisChars[3] = {'X', 'Y', 'Z'};
    const float ox = axisOriginS.x - float(boxL);
    const float oy = axisOriginS.y - float(boxT);
    for (int idx = 0; idx < 3; ++idx) {
      const int ai = order[idx];
      if (!axisTipS[ai].ok) continue;
      const float tx = axisTipS[ai].x - float(boxL);
      const float ty = axisTipS[ai].y - float(boxT);
      const float vx = tx - ox, vy = ty - oy;
      const float segLen = std::hypot(vx, vy);
      if (segLen < 10.f) continue;
      const float ux = vx / segLen, uy = vy / segLen;
      const float px = -uy, py = ux;
      const float hi = drag.axisGlowAnim[ai];
      const bool activeThis =
          (ai == 0 && mode == DragMode::AxisX) || (ai == 1 && mode == DragMode::AxisY) || (ai == 2 && mode == DragMode::AxisZ);
      const bool dimOther = isAxisDrag && !activeThis;
      const float alphaMul = dimOther ? 0.32f : 1.0f;
      const auto lerpCh = [&](uint8_t c) -> uint8_t {
        return uint8_t(std::clamp(float(c) + (255.f - float(c)) * (hi * 0.42f), 0.f, 255.f));
      };
      const Raster::RGBA col{lerpCh(baseCols[ai].r), lerpCh(baseCols[ai].g), lerpCh(baseCols[ai].b),
                             uint8_t(float(baseCols[ai].a) * alphaMul)};
      const Raster::RGBA halo{10, 13, 19, uint8_t(165.f * alphaMul)};
      const float headLen = 13.5f + 2.5f * hi;
      const float headHalfW = 5.4f + 1.1f * hi;
      const float shaftStart = (std::min)(10.f, segLen * 0.25f);
      const float sx0 = ox + ux * shaftStart, sy0 = oy + uy * shaftStart;
      const float baseX = tx - ux * headLen, baseY = ty - uy * headLen;
      if (segLen > headLen + shaftStart) {
        Raster::DrawSegmentAA(overlay.bits, stride, bh, sx0, sy0, baseX, baseY, 3.1f + 0.8f * hi, halo, bw);
        if (hi > 0.05f) {
          Raster::DrawSegmentAA(overlay.bits, stride, bh, sx0, sy0, baseX, baseY, 4.4f + 1.2f * hi,
                                Raster::RGBA{col.r, col.g, col.b, uint8_t(70.f * hi * alphaMul)}, bw);
        }
        Raster::DrawSegmentAA(overlay.bits, stride, bh, sx0, sy0, baseX, baseY, 1.55f + 0.55f * hi, col, bw);
      }
      const float w0x = baseX + px * headHalfW, w0y = baseY + py * headHalfW;
      const float w1x = baseX - px * headHalfW, w1y = baseY - py * headHalfW;
      Raster::DrawFilledTriangleAA(overlay.bits, stride, bh, tx, ty, w0x, w0y, w1x, w1y, col, halo);
      // Crisp axis letter slightly past tip.
      const float gw = 6.5f, gh = 9.5f;
      const float lx = tx + ux * 11.f - gw * 0.5f;
      const float ly = ty + uy * 11.f - gh * 0.5f;
      Raster::DrawTinyGlyph(overlay.bits, stride, bh, axisChars[ai], lx + 0.8f, ly + 0.8f, gw, gh, 1.55f, halo);
      Raster::DrawTinyGlyph(overlay.bits, stride, bh, axisChars[ai], lx, ly, gw, gh, 0.95f, col);
    }
  }

  // 9. Sleek Tactical Readout Pill Badge during active Rotate or 3D Axis drag (e.g. "+45°", "Y +0.42m").
  if ((mode == DragMode::Rotate || isAxisDrag) && centerOk) {
    char buf[24]{};
    Raster::RGBA accent{255, 224, 52, 245};
    Raster::RGBA border{255, 224, 52, 165};
    if (mode == DragMode::Rotate) {
      int degInt = int(std::lround(totalYawDeg));
      if (degInt == -180) degInt = 180;
      std::snprintf(buf, sizeof(buf), "%+dd", degInt);
    } else {
      const char axisCh = mode == DragMode::AxisX ? 'X' : (mode == DragMode::AxisY ? 'Y' : 'Z');
      std::snprintf(buf, sizeof(buf), "%c %+.2fm", axisCh, axisDelta);
      if (mode == DragMode::AxisX) { accent = {255, 92, 108, 250}; border = {255, 92, 108, 175}; }
      else if (mode == DragMode::AxisY) { accent = {72, 232, 134, 250}; border = {72, 232, 134, 175}; }
      else { accent = {92, 178, 255, 250}; border = {92, 178, 255, 175}; }
    }
    const size_t nChars = std::strlen(buf);
    const float gw = 7.5f, gh = 11.5f, gap = 2.5f;
    const float textW = float(nChars) * gw + float(nChars > 0 ? nChars - 1 : 0) * gap;
    const float padX = 11.f, padY = 6.f;
    const float pillW = textW + padX * 2.f + 4.f;
    const float pillH = gh + padY * 2.f;
    if (float(bw) >= pillW + 8.f && float(bh) >= pillH + 8.f) {
      const float px0 = std::clamp((badgeSx - float(boxL)) - pillW * 0.5f, 4.f, float(bw) - pillW - 4.f);
      const float py0 = std::clamp((badgeSy - float(boxT)) - pillH * 0.5f, 4.f, float(bh) - pillH - 4.f);
      Raster::DrawRoundedRectAA(overlay.bits, stride, bh, px0, py0, px0 + pillW, py0 + pillH, 5.f,
                                Raster::RGBA{14, 17, 23, 224}, border, 1.1f);
      Raster::DrawSegmentAA(overlay.bits, stride, bh, px0 + 4.5f, py0 + 5.f, px0 + 4.5f, py0 + pillH - 5.f,
                            1.5f, accent);
      float gx = px0 + padX + 3.f;
      const float gy = py0 + padY;
      for (size_t i = 0; i < nChars; ++i) {
        const bool isAccentChar = (buf[i] == 'd' || buf[i] == 'X' || buf[i] == 'Y' || buf[i] == 'Z' || buf[i] == 'm');
        Raster::DrawTinyGlyph(overlay.bits, stride, bh, buf[i], gx, gy, gw, gh, 0.95f,
                              isAccentChar ? accent : Raster::RGBA{248, 250, 255, 250});
        gx += gw + gap;
      }
    }
  }

  POINT dstPos{clientOrigin.x + boxL, clientOrigin.y + boxT};
  SIZE dstSize{bw, bh};
  POINT srcPos{0, 0};
  BLENDFUNCTION bf{};
  bf.BlendOp = AC_SRC_OVER;
  bf.BlendFlags = 0;
  bf.SourceConstantAlpha = 255;
  bf.AlphaFormat = AC_SRC_ALPHA;
  UpdateLayeredWindow(overlay.hwnd, nullptr, &dstPos, &dstSize, overlay.memDc, &srcPos, 0, &bf, ULW_ALPHA);

  HWND panelHwnd = RuntimeControls::panel.window.load(std::memory_order_relaxed);
  HWND insertAfter = (panelHwnd && IsWindowVisible(panelHwnd)) ? panelHwnd : HWND_TOPMOST;
  if (!overlay.visible || overlay.lastInsertAfter != insertAfter) {
    SetWindowPos(overlay.hwnd, insertAfter, dstPos.x, dstPos.y, bw, bh,
                 SWP_NOACTIVATE | SWP_SHOWWINDOW);
    overlay.lastInsertAfter = insertAfter;
  }
  overlay.visible = true;
}

bool GetCursorInUnityScreen(void* cam, float& outUnityX, float& outUnityY, bool& outOverGameViewport) noexcept {
  outOverGameViewport = false;
  HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
  if (!gameHwnd || !IsWindow(gameHwnd)) return false;
  POINT pt{};
  if (!GetCursorPos(&pt)) return false;

  // Never intercept mouse when cursor hovers over our EFF control panel window!
  HWND panelHwnd = RuntimeControls::panel.window.load(std::memory_order_relaxed);
  if (panelHwnd && IsWindowVisible(panelHwnd)) {
    RECT pr{};
    if (GetWindowRect(panelHwnd, &pr) && PtInRect(&pr, pt)) return false;
  }
  // Ignore cursor when another external app window covers the game at this point.
  HWND hitWin = WindowFromPoint(pt);
  if (hitWin) {
    HWND hitRoot = GetAncestor(hitWin, GA_ROOT);
    if (hitRoot != gameHwnd && (!overlay.hwnd || hitRoot != overlay.hwnd)) return false;
  }

  POINT clientPt = pt;
  if (!ScreenToClient(gameHwnd, &clientPt)) return false;
  RECT cr{};
  if (!GetClientRect(gameHwnd, &cr)) return false;
  const int cw = cr.right - cr.left;
  const int ch = cr.bottom - cr.top;
  if (cw <= 0 || ch <= 0) return false;
  if (clientPt.x < 0 || clientPt.y < 0 || clientPt.x >= cw || clientPt.y >= ch) return false;

  int pw = cw, ph = ch;
  try {
    if (api.getPixelWidth && api.getPixelHeight && Alive(cam)) {
      const int camW = Scalar<int>(api.getPixelWidth, cam);
      const int camH = Scalar<int>(api.getPixelHeight, cam);
      if (camW > 0 && camH > 0) { pw = camW; ph = camH; }
    }
  } catch (...) {}

  outUnityX = (float(clientPt.x) / float(cw)) * float(pw);
  outUnityY = (1.0f - float(clientPt.y) / float(ch)) * float(ph);
  outOverGameViewport = true;
  return true;
}

// Handles direct mouse drag + 3D X/Y/Z axes + yaw ring rotation + stable terrain-adaptive snapping.
// Returns true if transform changed; sets outRequestExit=true on quick RMB click, Enter, or Esc.
bool UpdateInteraction(EiemAnim::AnimSessionId targetSession,
                       const std::array<float, 3>& baseAnchorPos,
                       const std::array<float, 4>& baseAnchorRot,
                       const std::array<float, 3>& effPos,
                       const std::array<float, 4>& effRot,
                       float ringRadius,
                       bool followLive,
                       bool groundSnap,
                       bool focused,
                       const std::vector<std::array<float, 3>>& actorWorldPositions,
                       const std::vector<void*>& excludedRootTransforms,
                       EiemControlPanel::StageGroupTransform& ioTf,
                       bool& outRequestExit,
                       bool showAxes3d = true,
                       bool pendingPlacement = false) noexcept {
  outRequestExit = false;
  if (drag.targetSession != targetSession) {
    drag.mode = DragMode::None;
    drag.hover = HoverPart::None;
    drag.hasLastSample = false;
    drag.curAxisDelta = 0.f;
    drag.targetSession = targetSession;
  }

  bool changed = false;
  HWND gameHwnd = RuntimeControls::panel.gameWindow.load(std::memory_order_relaxed);
  const bool gameForeground = focused && (!gameHwnd || GetForegroundWindow() == gameHwnd);
  const bool notEditing = !RuntimeControls::panel.editingText.load(std::memory_order_relaxed);
  const bool lmbDown = focused && (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;
  const bool rmbDown = focused && (GetAsyncKeyState(VK_RBUTTON) & 0x8000) != 0;
  const bool escDown = gameForeground && notEditing && (GetAsyncKeyState(VK_ESCAPE) & 0x8000) != 0;
  const bool enterDown = gameForeground && notEditing && (GetAsyncKeyState(VK_RETURN) & 0x8000) != 0;
  const bool lmbPressed = lmbDown && !drag.lmbWasDown;
  const bool rmbPressed = rmbDown && !drag.rmbWasDown;
  const bool rmbReleased = !rmbDown && drag.rmbWasDown;
  const bool escPressed = escDown && !drag.escWasDown;
  const bool enterPressed = enterDown && !drag.enterWasDown;
  drag.lmbWasDown = lmbDown;
  drag.rmbWasDown = rmbDown;
  drag.escWasDown = escDown;
  drag.enterWasDown = enterDown;

  if (!lmbDown) {
    drag.mode = DragMode::None;
    drag.hasLastSample = false;
    drag.curAxisDelta = 0.f;
    GameInputInterceptor::Instance().draggingLmb.store(false, std::memory_order_relaxed);
    GameInputInterceptor::Instance().lmbSwallowed.store(false, std::memory_order_relaxed);
  }
  if (focused) {
    GameInputInterceptor::Instance().EnsureHooked(gameHwnd);
  } else {
    GameInputInterceptor::Instance().ClearCapture();
  }

  if (escPressed || (pendingPlacement && enterPressed)) {
    drag.mode = DragMode::None;
    outRequestExit = true;
    Hide();
    return false;
  }

  void* cam = nullptr;
  if (api.getMainCamera) {
    try { cam = Call(api.getMainCamera, nullptr); } catch (...) {}
  }

  float ux = 0.f, uy = 0.f;
  bool overViewport = false;
  const bool cursorValid = focused && Alive(cam) &&
                           !RuntimeControls::panel.editingText.load(std::memory_order_relaxed) &&
                           GetCursorInUnityScreen(cam, ux, uy, overViewport);

  if (rmbPressed) {
    GetCursorPos(&drag.rmbPressPos);
    drag.rmbPressTick = GetTickCount64();
    drag.rmbStartedOverViewport = cursorValid && overViewport;
  }
  if (rmbReleased && drag.rmbStartedOverViewport && drag.mode == DragMode::None) {
    POINT upPos{};
    GetCursorPos(&upPos);
    const int movePx = (std::max)(std::abs(upPos.x - drag.rmbPressPos.x), std::abs(upPos.y - drag.rmbPressPos.y));
    const ULONGLONG holdMs = GetTickCount64() - drag.rmbPressTick;
    drag.rmbStartedOverViewport = false;
    // Only exit on a short stationary RMB click; dragging RMB continues to orbit the game camera!
    if (movePx < 6 && holdMs < 280) {
      outRequestExit = true;
      Hide();
      return false;
    }
  }

  // Stage-local horizontal forward/right + world Y basis for 3D axes.
  auto stageFwd = EiemContactIk::QuatRotate(effRot, {0.f, 0.f, 1.f});
  stageFwd[1] = 0.f;
  const float sfl = std::sqrt(stageFwd[0] * stageFwd[0] + stageFwd[2] * stageFwd[2]);
  if (sfl > 1e-4f) { stageFwd[0] /= sfl; stageFwd[2] /= sfl; }
  else { stageFwd = {0.f, 0.f, 1.f}; }
  const std::array<float, 3> stageRight{stageFwd[2], 0.f, -stageFwd[0]};
  const std::array<float, 3> axisDirs[3] = {stageRight, {0.f, 1.f, 0.f}, stageFwd};
  const std::array<float, 3> axisOriginW{effPos[0], effPos[1] + 0.04f, effPos[2]};

  if (cursorValid) {
    std::array<float, 3> rayOrigin{}, rayDir{};
    const bool hasRay = TryScreenPointToRay(cam, ux, uy, rayOrigin, rayDir);

    auto intersectPlaneY = [&](float planeY, std::array<float, 3>& outHit) -> bool {
      if (!hasRay || std::abs(rayDir[1]) < 0.03f) return false;
      const float t = (planeY - rayOrigin[1]) / rayDir[1];
      if (!std::isfinite(t) || t < 0.1f || t > 120.f) return false;
      outHit = {rayOrigin[0] + rayDir[0] * t, planeY, rayOrigin[2] + rayDir[2] * t};
      return true;
    };

    auto closestAxisS = [&](const std::array<float, 3>& a0, const std::array<float, 3>& ad, float& outS) -> bool {
      if (!hasRay) return false;
      const float wx = a0[0] - rayOrigin[0], wy = a0[1] - rayOrigin[1], wz = a0[2] - rayOrigin[2];
      const float b = ad[0] * rayDir[0] + ad[1] * rayDir[1] + ad[2] * rayDir[2];
      const float denom = 1.f - b * b;
      if (denom < 1e-3f) return false;
      const float d = ad[0] * wx + ad[1] * wy + ad[2] * wz;
      const float e = rayDir[0] * wx + rayDir[1] * wy + rayDir[2] * wz;
      const float s = (b * e - d) / denom;
      if (!std::isfinite(s) || std::abs(s) > 100.f) return false;
      outS = s;
      return true;
    };

    auto applyWorldPos = [&](float wantX, float wantY, float wantZ) {
      std::array<float, 3> worldDelta{wantX - baseAnchorPos[0], wantY - baseAnchorPos[1],
                                      wantZ - baseAnchorPos[2]};
      if (followLive) {
        const auto localH =
            EiemContactIk::QuatRotate(EiemContactIk::QuatConj(baseAnchorRot),
                                      {worldDelta[0], 0.f, worldDelta[2]});
        worldDelta[0] = localH[0];
        worldDelta[2] = localH[2];
      }
      const float ndx = std::clamp(worldDelta[0], -50.f, 50.f);
      const float ndy = std::clamp(worldDelta[1], -10.f, 20.f);
      const float ndz = std::clamp(worldDelta[2], -50.f, 50.f);
      if (std::abs(ndx - ioTf.dx) > 1e-4f || std::abs(ndy - ioTf.dy) > 1e-4f ||
          std::abs(ndz - ioTf.dz) > 1e-4f) {
        ioTf.dx = ndx;
        ioTf.dy = ndy;
        ioTf.dz = ndz;
        changed = true;
      }
    };

    if (drag.mode == DragMode::None) {
      drag.hover = HoverPart::None;
      // Priority 1: 3D X / Y / Z translation axes in screen space (clean single-axis precision!).
      if (showAxes3d && api.worldToScreenPoint) {
        std::array<float, 3> origScr{};
        if (TryWorldToScreen(cam, axisOriginW, origScr) && origScr[2] > 0.22f) {
          int camPh = 1080;
          try {
            if (api.getPixelHeight) {
              const int h = Scalar<int>(api.getPixelHeight, cam);
              if (h > 0) camPh = h;
            }
          } catch (...) {}
          const float effAxisLen = ComputeEffectiveAxisLen(ringRadius, origScr[2]);
          const float maxAxisPx = std::clamp(float(camPh) * 0.18f, 140.f, 240.f);
          float bestDist = 14.5f;
          float bestDepth = 1e9f;
          int bestAxis = -1;
          for (int i = 0; i < 3; ++i) {
            std::array<float, 3> tipScr{};
            if (!ProjectAxisTipUnity(cam, axisOriginW, axisDirs[i], effAxisLen, origScr[0], origScr[1], maxAxisPx,
                                     tipScr))
              continue;
            const float segLen = std::hypot(tipScr[0] - origScr[0], tipScr[1] - origScr[1]);
            if (segLen < 14.f) continue;  // foreshortened head-on axis
            float segT = 0.f;
            const float dist = Raster::DistPointToSeg2DT(ux, uy, origScr[0], origScr[1], tipScr[0], tipScr[1], segT);
            if (segT >= 0.14f && (dist < bestDist - 1.5f || (std::abs(dist - bestDist) <= 1.5f && tipScr[2] < bestDepth))) {
              bestDist = dist;
              bestDepth = tipScr[2];
              bestAxis = i;
            }
          }
          if (bestAxis == 0) drag.hover = HoverPart::AxisX;
          else if (bestAxis == 1) drag.hover = HoverPart::AxisY;
          else if (bestAxis == 2) drag.hover = HoverPart::AxisZ;
        }
      }
      // Priority 2: Ground Yaw Ring + Center Ground-Snap Move Disc.
      if (drag.hover == HoverPart::None) {
        std::array<float, 3> hit{};
        if (intersectPlaneY(effPos[1], hit)) {
          const float dx = hit[0] - effPos[0];
          const float dz = hit[2] - effPos[2];
          const float dist = std::sqrt(dx * dx + dz * dz);
          const float ringBand = (std::max)(0.24f, ringRadius * 0.22f);
          if (std::abs(dist - ringRadius) <= ringBand) {
            drag.hover = HoverPart::Ring;
          } else if (dist < ringRadius - ringBand) {
            drag.hover = HoverPart::Move;
          }
        }
      }
      // Priority 3: Direct pick on any dancer's torso/body in screen space (Photo-Mode ground drag!).
      if (drag.hover == HoverPart::None && api.worldToScreenPoint) {
        for (const auto& ap : actorWorldPositions) {
          std::array<float, 3> footScr{}, headScr{};
          if (TryWorldToScreen(cam, ap, footScr) &&
              TryWorldToScreen(cam, {ap[0], ap[1] + 1.55f, ap[2]}, headScr) &&
              footScr[2] > 0.1f && headScr[2] > 0.1f) {
            const float minY = (std::min)(footScr[1], headScr[1]) - 18.f;
            const float maxY = (std::max)(footScr[1], headScr[1]) + 18.f;
            const float halfW = std::clamp(std::abs(headScr[1] - footScr[1]) * 0.30f, 24.f, 110.f);
            const float cx = 0.5f * (footScr[0] + headScr[0]);
            if (uy >= minY && uy <= maxY && std::abs(ux - cx) <= halfW) {
              drag.hover = HoverPart::Move;
              break;
            }
          }
        }
      }

      if (lmbPressed && drag.hover != HoverPart::None) {
        if (drag.hover == HoverPart::AxisX || drag.hover == HoverPart::AxisY || drag.hover == HoverPart::AxisZ) {
          const int ai = drag.hover == HoverPart::AxisX ? 0 : (drag.hover == HoverPart::AxisY ? 1 : 2);
          float startS = 0.f;
          if (closestAxisS(axisOriginW, axisDirs[ai], startS)) {
            drag.mode = ai == 0 ? DragMode::AxisX : (ai == 1 ? DragMode::AxisY : DragMode::AxisZ);
            drag.grabAxisOrigin = axisOriginW;
            drag.grabAxisDir = axisDirs[ai];
            drag.grabStartWorldPos = effPos;
            drag.grabAxisStartS = startS;
            drag.curAxisDelta = 0.f;
            drag.lastSampledX = effPos[0];
            drag.lastSampledZ = effPos[2];
            drag.lastSnappedY = effPos[1];
            drag.hasLastSample = true;
            drag.grabHeightAboveGround = 0.f;
            if (groundSnap && ai != 1) {
              float groundAtStart = effPos[1];
              if (SampleGroundY(effPos[0], effPos[1], effPos[2], excludedRootTransforms, groundAtStart)) {
                const float elev = effPos[1] - groundAtStart;
                drag.grabHeightAboveGround = (std::abs(elev) <= 0.08f) ? 0.f : elev;
              }
            }
          }
        } else {
          std::array<float, 3> grabHit{};
          if (intersectPlaneY(effPos[1], grabHit)) {
            // Keep grabPlaneY strictly fixed throughout this Move drag so terrain height changes
            // never shift the slanted camera ray-plane intersection (zero curb/flowerbed teleporting!).
            drag.grabPlaneY = effPos[1];
            if (drag.hover == HoverPart::Ring) {
              drag.mode = DragMode::Rotate;
              drag.grabStartAngleDeg =
                  std::atan2(grabHit[0] - effPos[0], grabHit[2] - effPos[2]) * (180.f / 3.14159265358979323846f);
              drag.grabStartYawDeg = ioTf.yawDeg;
              drag.curRotDeltaDeg = 0.f;
            } else {
              drag.mode = DragMode::Move;
              drag.grabOffsetXZ = {effPos[0] - grabHit[0], 0.f, effPos[2] - grabHit[2]};
              drag.lastSampledX = effPos[0];
              drag.lastSampledZ = effPos[2];
              drag.lastSnappedY = effPos[1];
              drag.hasLastSample = true;
            }
          }
        }
      }
    } else if (lmbDown) {
      if (drag.mode == DragMode::AxisX || drag.mode == DragMode::AxisY || drag.mode == DragMode::AxisZ) {
        float curS = drag.grabAxisStartS;
        if (closestAxisS(drag.grabAxisOrigin, drag.grabAxisDir, curS)) {
          const float deltaS = curS - drag.grabAxisStartS;
          drag.curAxisDelta = deltaS;
          if (drag.mode == DragMode::AxisY) {
            // Pure vertical 3D lift/lower — never fought by terrain ground snap!
            applyWorldPos(drag.grabStartWorldPos[0], drag.grabStartWorldPos[1] + deltaS, drag.grabStartWorldPos[2]);
          } else {
            const float wantX = drag.grabStartWorldPos[0] + drag.grabAxisDir[0] * deltaS;
            const float wantZ = drag.grabStartWorldPos[2] + drag.grabAxisDir[2] * deltaS;
            float wantY = drag.hasLastSample ? drag.lastSnappedY : drag.grabStartWorldPos[1];
            if (groundSnap) {
              const float movedXZ = drag.hasLastSample
                                        ? std::hypot(wantX - drag.lastSampledX, wantZ - drag.lastSampledZ)
                                        : 1.0f;
              if (movedXZ >= 0.015f) {
                float snappedGround = wantY - drag.grabHeightAboveGround;
                if (SampleGroundY(wantX, snappedGround, wantZ, excludedRootTransforms, snappedGround)) {
                  const float targetY = snappedGround + drag.grabHeightAboveGround;
                  if (!drag.hasLastSample || std::abs(targetY - drag.lastSnappedY) >= 0.015f) {
                    wantY = targetY;
                    drag.lastSnappedY = targetY;
                  }
                }
                drag.lastSampledX = wantX;
                drag.lastSampledZ = wantZ;
                drag.hasLastSample = true;
              }
            }
            applyWorldPos(wantX, wantY, wantZ);
          }
        }
      } else {
        std::array<float, 3> hit{};
        if (intersectPlaneY(drag.grabPlaneY, hit)) {
          if (drag.mode == DragMode::Rotate) {
            const float curAngle =
                std::atan2(hit[0] - effPos[0], hit[2] - effPos[2]) * (180.f / 3.14159265358979323846f);
            float rawDelta = curAngle - drag.grabStartAngleDeg;
            rawDelta = std::fmod(rawDelta, 360.f);
            if (rawDelta > 180.f) rawDelta -= 360.f;
            if (rawDelta < -180.f) rawDelta += 360.f;
            drag.curRotDeltaDeg = rawDelta;
            float nextYaw = drag.grabStartYawDeg + rawDelta;
            nextYaw = std::fmod(nextYaw, 360.f);
            if (nextYaw > 180.f) nextYaw -= 360.f;
            if (nextYaw < -180.f) nextYaw += 360.f;
            if (std::abs(nextYaw - ioTf.yawDeg) > 0.05f) {
              ioTf.yawDeg = nextYaw;
              changed = true;
            }
          } else if (drag.mode == DragMode::Move) {
            const float wantX = hit[0] + drag.grabOffsetXZ[0];
            const float wantZ = hit[2] + drag.grabOffsetXZ[2];
            float wantY = drag.hasLastSample ? drag.lastSnappedY : effPos[1];
            if (groundSnap) {
              const float movedXZ = drag.hasLastSample
                                        ? std::hypot(wantX - drag.lastSampledX, wantZ - drag.lastSampledZ)
                                        : 1.0f;
              if (movedXZ >= 0.015f) {
                float snappedY = wantY;
                if (SampleGroundY(wantX, wantY, wantZ, excludedRootTransforms, snappedY)) {
                  if (!drag.hasLastSample || std::abs(snappedY - drag.lastSnappedY) >= 0.015f) {
                    wantY = snappedY;
                    drag.lastSnappedY = snappedY;
                  }
                }
                drag.lastSampledX = wantX;
                drag.lastSampledZ = wantZ;
                drag.hasLastSample = true;
              }
            }
            applyWorldPos(wantX, wantY, wantZ);
          }
        }
      }
    }
  } else {
    if (drag.mode == DragMode::None) drag.hover = HoverPart::None;
  }

  auto& interceptor = GameInputInterceptor::Instance();
  interceptor.wantsLmb.store(focused && cursorValid && drag.hover != HoverPart::None, std::memory_order_relaxed);
  interceptor.draggingLmb.store(focused && drag.mode != DragMode::None, std::memory_order_relaxed);

  // Always render the 3D projected ground yaw ring + 3D X/Y/Z axes + move reticle + facing chevron!
  std::array<float, 3> drawPos = effPos;
  std::array<float, 4> drawRot = effRot;
  if (changed) {
    const std::array<float, 3> d{ioTf.dx, ioTf.dy, ioTf.dz};
    if (followLive) {
      drawPos = EiemContactIk::Add(baseAnchorPos, EiemContactIk::QuatRotate(baseAnchorRot, d));
    } else {
      drawPos = EiemContactIk::Add(baseAnchorPos, d);
    }
    drawRot = EiemContactIk::QuatMul(baseAnchorRot, EiemContactIk::YawQuat(ioTf.yawDeg));
  }
  UpdateVisual(cam, drawPos, drawRot, ringRadius, drag.hover, drag.mode, focused,
               drag.mode == DragMode::Rotate ? drag.curRotDeltaDeg : 0.f, ioTf.yawDeg,
               showAxes3d, drag.curAxisDelta, pendingPlacement);
  return changed;
}

void Install(void** assemblies, size_t count) noexcept {
  try {
    Api next;
    if (auto cam = FindClass("UnityEngine", "Camera", assemblies, count)) {
      next.getMainCamera = Exact(cam, "get_main", {}, "UnityEngine.Camera", true);
      next.getAllCameras = Exact(cam, "get_allCameras", {}, "UnityEngine.Camera[]", true);
      next.getCullingMask = Exact(cam, "get_cullingMask", {}, "System.Int32", false);
      next.getTargetTexture = Exact(cam, "get_targetTexture", {}, "UnityEngine.RenderTexture", false);
      next.getPixelWidth = Exact(cam, "get_pixelWidth", {}, "System.Int32", false);
      next.getPixelHeight = Exact(cam, "get_pixelHeight", {}, "System.Int32", false);
      next.screenPointToRay = Exact(cam, "ScreenPointToRay", {"UnityEngine.Vector3"}, "UnityEngine.Ray", false);
      next.worldToScreenPoint = Exact(cam, "WorldToScreenPoint", {"UnityEngine.Vector3"}, "UnityEngine.Vector3", false);
    }
    // Optional UGUI presentation proof. An unverified render texture is not on-screen.
    next.rawImageClass=FindClass("UnityEngine.UI","RawImage",assemblies,count);
    if(next.rawImageClass){
      auto graphic=FindClass("UnityEngine.UI","Graphic",assemblies,count);
      auto canvas=FindClass("UnityEngine","CanvasRenderer",assemblies,count);
      next.findImages=Exact(FindClass("UnityEngine","Object",assemblies,count),"FindObjectsOfType",{"System.Type"},"UnityEngine.Object[]",true);
      next.imageTexture=Exact(next.rawImageClass,"get_texture",{},"UnityEngine.Texture",false);
      next.graphicDepth=Exact(graphic,"get_depth",{},"System.Int32",false);
      next.canvasRenderer=Exact(graphic,"get_canvasRenderer",{},"UnityEngine.CanvasRenderer",false);
      next.canvasCull=Exact(canvas,"get_cull",{},"System.Boolean",false);
      next.canvasAlpha=Exact(canvas,"GetInheritedAlpha",{},"System.Single",false);
    }
    if (auto ray = FindClass("UnityEngine", "Ray", assemblies, count)) {
      next.rayOrigin = Exact(ray, "get_origin", {}, "UnityEngine.Vector3", false);
      next.rayDirection = Exact(ray, "get_direction", {}, "UnityEngine.Vector3", false);
    }
    if (auto phys = FindClass("UnityEngine", "Physics", assemblies, count)) {
      next.raycastAll5 = Exact(phys, "RaycastAll",
                               {"UnityEngine.Vector3", "UnityEngine.Vector3", "System.Single", "System.Int32",
                                "UnityEngine.QueryTriggerInteraction"},
                               "UnityEngine.RaycastHit[]", true);
      next.raycastAll4 = Exact(phys, "RaycastAll",
                               {"UnityEngine.Vector3", "UnityEngine.Vector3", "System.Single", "System.Int32"},
                               "UnityEngine.RaycastHit[]", true);
      next.raycastAll3 = Exact(phys, "RaycastAll", {"UnityEngine.Vector3", "UnityEngine.Vector3", "System.Single"},
                               "UnityEngine.RaycastHit[]", true);
    }
    if (auto arr = FindClass("System", "Array", assemblies, count)) {
      next.arrayGetValue = Exact(arr, "GetValue", {"System.Int32"}, "System.Object", false);
    }
    if (auto hit = FindClass("UnityEngine", "RaycastHit", assemblies, count)) {
      next.hitGetPoint = Exact(hit, "get_point", {}, "UnityEngine.Vector3", false);
      next.hitGetNormal = Exact(hit, "get_normal", {}, "UnityEngine.Vector3", false);
      next.hitGetTransform = Exact(hit, "get_transform", {}, "UnityEngine.Transform", false);
    }
    if (auto es = FindClass("UnityEngine.EventSystems", "EventSystem", assemblies, count)) {
      next.eventSystemCurrent = Exact(es, "get_current", {}, "UnityEngine.EventSystems.EventSystem", true);
      next.isPointerOverGameObject = Exact(es, "IsPointerOverGameObject", {}, "System.Boolean", false);
    }

    api = std::move(next);
    rayReady = api.getMainCamera && api.screenPointToRay && api.rayOrigin && api.rayDirection && il2cpp_object_unbox;
    terrainReady = (api.raycastAll5 || api.raycastAll4 || api.raycastAll3) && api.arrayGetValue &&
                   api.hitGetPoint && api.hitGetNormal && il2cpp_object_unbox;
    visualReady = api.getMainCamera && api.worldToScreenPoint;
    Log("[STAGE-GIZMO-READY] ray=%d terrainSnap=%d ignoreTriggers=%d overlay3d=%d",
        int(rayReady), int(terrainReady), int(api.raycastAll5 != nullptr), int(visualReady));
  } catch (const std::exception& err) {
    Log("[STAGE-GIZMO-GAP] install=%s", err.what());
  }
}

}  // namespace RuntimeStageGizmo
} // namespace Entry
