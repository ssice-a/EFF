// TU4: Zero-IL2CPP Control Panel UI (Win32 + D3D11 + ImGui + Lua + WIC/BC7).
// Sole translation unit compiling ImGui, Lua, D3D11 and WIC headers!
// Archived into bin/eff_core.lib for standalone unit tests and linked into eff.dll.
#define _CRT_SECURE_NO_WARNINGS
#define NOMINMAX
#define EIEM_IMPL_UI_PANEL 1

#include "eiem_shortcut_input.h"
#include "eiem_gui_state.h"
#include "eiem_gui_image_decode.h"
#include "eiem_gui_images.h"
#include "eiem_lua_sandbox.h"
#include "eiem_lua_mod_api.h"
#include "eiem_lua_ui.h"
#include "eiem_control_panel.h"
#include "eiem_control_panel_win32.h"
#include "eiem_control_panel_thread.h"

namespace EiemControlPanel {
DWORD WINAPI RunWindowThread(void* store) {
  return Window::Run(store);
}
}  // namespace EiemControlPanel
