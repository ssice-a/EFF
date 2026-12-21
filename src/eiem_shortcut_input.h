#pragma once
#include "eiem_keys.h"
#include <GameInput.h>
#include <Xinput.h>
#include <intrin.h>
#include <wrl/client.h>
#include <array>
#include <atomic>
#include <bitset>
#include <limits>
#include <mutex>
#include <vector>

namespace EiemShortcutInput {
using namespace EiemInputCode;
using Microsoft::WRL::ComPtr;
enum Feature : unsigned { MouseWheel=1, PadButtons=2, RawControls=4, EnterKeys=8 };
inline unsigned FeatureFor(UINT code) {
  if(Wheel(code)) return MouseWheel;
  if(Pad(code)) return PadButtons;
  if(RawController(code)) return RawControls;
  return code==NumpadEnter||code==MainEnter ? EnterKeys : 0;
}
inline constexpr UINT ExtendedWords=(HatFirst+4*HatCount-WheelFirst+31)/32;
using Buttons=std::bitset<ExtendedWords*32>;

inline bool AxisDown(double magnitude,bool wasDown) {
  return magnitude>=(wasDown?.45:.60);
}
inline unsigned HatDirections(GameInputSwitchPosition position) {
  constexpr unsigned masks[]={0,1,3,2,6,4,12,8,9};
  const auto index=static_cast<unsigned>(position);
  return index<std::size(masks)?masks[index]:0;
}
inline void SetAxis(Buttons& state,UINT code,double magnitude) {
  const auto bit=code-WheelFirst;
  state[bit]=AxisDown(magnitude,state[bit]);
}
inline void SetPadAxes(Buttons& state,double lt,double rt,double lx,double ly,double rx,double ry) {
  const double magnitudes[]={lt,rt,ly,-ly,-lx,lx,ry,-ry,-rx,rx};
  for(UINT i=0;i<std::size(magnitudes);++i) SetAxis(state,PadFirst+14+i,magnitudes[i]);
}

inline std::atomic_uint requested{0};
inline std::atomic_uint modFeatures{0};
inline std::array<std::atomic_uint,ExtendedWords> published{};
inline std::array<std::atomic_uint,4> wheelSequence{};
inline std::array<std::atomic_uint,8> latchedVkPress{};
inline std::array<std::atomic_uint,8> liveVkDown{};
inline std::array<std::atomic_uint,8> watchedVkMask{};
inline std::atomic<bool> watchedVkMaskActive{false};
inline std::atomic<bool> liveVkValid{false};
inline void AddWatchedVk(std::array<uint32_t,8>& mask,UINT vk) noexcept {
  if(vk>=1&&vk<=0xfe) mask[vk/32]|=(1u<<(vk%32));
}
inline void WatchVk(UINT vk) noexcept {
  if(vk>=1&&vk<=0xfe) {
    const uint32_t bit=1u<<(vk%32);
    if((watchedVkMask[vk/32].load(std::memory_order_relaxed)&bit)==0)
      watchedVkMask[vk/32].fetch_or(bit,std::memory_order_relaxed);
  }
}
inline void SetWatchedVkMask(std::array<uint32_t,8> mask) noexcept {
  // Always keep modifiers, mouse buttons, default global hotkeys, and Stage FreeMove/Gizmo keys watched.
  static constexpr UINT kAlwaysWatched[]={
    VK_LBUTTON,VK_RBUTTON,VK_MBUTTON,VK_XBUTTON1,VK_XBUTTON2,
    VK_CONTROL,VK_LCONTROL,VK_RCONTROL,VK_SHIFT,VK_LSHIFT,VK_RSHIFT,
    VK_MENU,VK_LMENU,VK_RMENU,VK_LWIN,VK_RWIN,
    VK_INSERT,VK_F10,VK_F11,VK_ESCAPE,VK_RETURN,
    VK_UP,VK_DOWN,VK_LEFT,VK_RIGHT,'I','J','K','L','U','O',
    VK_ADD,VK_SUBTRACT,VK_OEM_4,VK_OEM_6,VK_NUMPAD7,VK_NUMPAD9
  };
  for(UINT vk:kAlwaysWatched) AddWatchedVk(mask,vk);
  mask[0]&=~1u;
  mask[7]&=~0x80000000u;
  for(size_t w=0;w<8;++w) watchedVkMask[w].store(mask[w],std::memory_order_relaxed);
  watchedVkMaskActive.store(true,std::memory_order_release);
}
inline std::array<std::atomic<uint8_t>,256> latchedVkMods{};
inline std::array<std::atomic<int64_t>,256> latchedVkQpc{};
inline int64_t NowQpc() noexcept {
  LARGE_INTEGER li{};
  QueryPerformanceCounter(&li);
  return int64_t(li.QuadPart);
}
struct WheelFrame {
  std::array<unsigned,4> seen{};
  unsigned directions=0;
  void Capture(bool focused) {
    directions=0;
    for(unsigned i=0;i<seen.size();++i) {
      const auto next=wheelSequence[i].load(std::memory_order_relaxed);
      if(focused&&next!=seen[i]) directions|=1u<<i;
      seen[i]=next;
    }
  }
};
struct VkFrame {
  std::array<uint32_t,8> pressed{};
  std::array<uint8_t,256> mods{};
  std::array<int64_t,256> qpc{};
  std::array<int64_t,256> lastReleaseQpc{};
  bool prevPanelBlocked=false;
  void Capture(bool focused,bool panelBlocked=false) {
    const bool allowLatch=focused&&!panelBlocked&&!prevPanelBlocked;
    prevPanelBlocked=panelBlocked;
    for(size_t w=0;w<pressed.size();++w) {
      if(latchedVkPress[w].load(std::memory_order_relaxed)==0) {
        pressed[w]=0u;
        continue;
      }
      const uint32_t bits=latchedVkPress[w].exchange(0,std::memory_order_acq_rel);
      pressed[w]=allowLatch?bits:0u;
      if(allowLatch&&bits) {
        for(unsigned b=0;b<32;++b) {
          if(bits&(1u<<b)) {
            const size_t vk=w*32+b;
            if(vk<mods.size()) {
              mods[vk]=latchedVkMods[vk].load(std::memory_order_relaxed);
              qpc[vk]=latchedVkQpc[vk].load(std::memory_order_relaxed);
            }
          }
        }
      }
    }
  }
  void NotePhysical(UINT vk,bool physical,bool previous) noexcept {
    if(vk<1||vk>0xfe) return;
    if(previous&&!physical) lastReleaseQpc[vk]=NowQpc();
  }
  bool LatchedChord(const EiemKeyChord& key,bool exactMods=true) const noexcept {
    if(key.vk<1||key.vk>0xfe) return false;
    if((pressed[key.vk/32]&(1u<<(key.vk%32)))==0) return false;
    if(qpc[key.vk]<=lastReleaseQpc[key.vk]) return false;
    const uint8_t m=mods[key.vk];
    return exactMods ? (m==key.modifiers) : (!key.modifiers||(m&key.modifiers)==key.modifiers);
  }
};
inline thread_local WheelFrame wheelFrame;
inline thread_local VkFrame vkFrame;
inline bool Down(UINT code) {
  if(!code) return false;
  if(code<=0xfe) {
    if(liveVkValid.load(std::memory_order_acquire)) {
      const bool watched=!watchedVkMaskActive.load(std::memory_order_relaxed)||
                         ((watchedVkMask[code/32].load(std::memory_order_relaxed)&(1u<<(code%32)))!=0);
      if(watched) return (liveVkDown[code/32].load(std::memory_order_relaxed)&(1u<<(code%32)))!=0;
    }
    if((code==VK_LBUTTON||code==VK_RBUTTON)&&GetSystemMetrics(SM_SWAPBUTTON)) {
      if(code==VK_LBUTTON) return (GetAsyncKeyState(VK_RBUTTON)&0x8000)!=0;
      if(code==VK_RBUTTON) return (GetAsyncKeyState(VK_LBUTTON)&0x8000)!=0;
    }
    return (GetAsyncKeyState(code)&0x8000)!=0;
  }
  const auto feature=FeatureFor(code);
  if(!feature) return false;
  if(!(requested.load(std::memory_order_relaxed)&feature))
    requested.fetch_or(feature,std::memory_order_relaxed);
  const auto bit=code-WheelFirst;
  if(feature==MouseWheel) return (wheelFrame.directions&(1u<<bit))!=0;
  return (published[bit/32].load(std::memory_order_relaxed)&(1u<<(bit%32)))!=0;
}

inline UINT Modifiers(const EiemKeyChord& key) {
  UINT modifiers=0;
  if(Down(VK_CONTROL)) modifiers|=MOD_CONTROL;
  if(Down(VK_SHIFT)) modifiers|=MOD_SHIFT;
  if(Down(VK_MENU)) modifiers|=MOD_ALT;
  if(Down(VK_LWIN)||Down(VK_RWIN)) modifiers|=MOD_WIN;
  // The primary key itself must not introduce an extra modifier.
  if(key.vk==VK_CONTROL||key.vk==VK_LCONTROL||key.vk==VK_RCONTROL) {
    if(key.vk==VK_CONTROL||!Down(key.vk==VK_LCONTROL?VK_RCONTROL:VK_LCONTROL)) modifiers&=~MOD_CONTROL;
  }
  if(key.vk==VK_SHIFT||key.vk==VK_LSHIFT||key.vk==VK_RSHIFT) {
    if(key.vk==VK_SHIFT||!Down(key.vk==VK_LSHIFT?VK_RSHIFT:VK_LSHIFT)) modifiers&=~MOD_SHIFT;
  }
  if(key.vk==VK_MENU||key.vk==VK_LMENU||key.vk==VK_RMENU) {
    if(key.vk==VK_MENU||!Down(key.vk==VK_LMENU?VK_RMENU:VK_LMENU)) modifiers&=~MOD_ALT;
  }
  if((key.vk==VK_LWIN||key.vk==VK_RWIN)&&!Down(key.vk==VK_LWIN?VK_RWIN:VK_LWIN)) modifiers&=~MOD_WIN;
  return modifiers;
}

class Sampler {
  struct Device {
    ComPtr<IGameInputDevice> handle;
    GameInputKind kinds;
    Buttons buttons{};
    GameInputSystemButtons systemButtons=GameInputSystemButtonNone;
    int64_t wheelX=0,wheelY=0;
    bool primed=false;
    ComPtr<IGameInputReading> lastMouse;
  };
  using XInputRead=DWORD(WINAPI*)(DWORD,XINPUT_STATE*);
  HMODULE gameInputModule=nullptr,xinputModule=nullptr;
  XInputRead xinputRead=nullptr;
  ComPtr<IGameInput> input;
  GameInputCallbackToken deviceCallback=0,systemCallback=0;
  bool initialized=false;
  bool systemButtonsRegistered=false;
  std::mutex mutex;
  std::vector<Device> devices;
  struct XInputSlot { Buttons buttons; ULONGLONG retry=0; };
  std::array<XInputSlot,XUSER_MAX_COUNT> xinputSlots{};
  std::array<uint32_t,8> prevVkDown{};
  bool wasFocused=false;
  bool padAvailable=false, polling=false;

  static void CALLBACK OnDevice(GameInputCallbackToken,void* context,IGameInputDevice* device,
                                uint64_t,GameInputDeviceStatus current,GameInputDeviceStatus) noexcept {
    auto& self=*static_cast<Sampler*>(context);
    try {
      std::lock_guard<std::mutex> lock(self.mutex);
      auto& devices=self.devices;
      auto found=std::find_if(devices.begin(),devices.end(),[&](const Device& row){return row.handle.Get()==device;});
      if((current&GameInputDeviceConnected) && found==devices.end()) {
        if(const auto info=device->GetDeviceInfo())
          devices.push_back({ComPtr<IGameInputDevice>(device),info->supportedInput});
      }
      else if(!(current&GameInputDeviceConnected) && found!=devices.end()) devices.erase(found);
    } catch(...) {}
  }
  static void CALLBACK OnSystemButton(GameInputCallbackToken,void* context,IGameInputDevice* device,
                                      uint64_t,GameInputSystemButtons current,GameInputSystemButtons) noexcept {
    auto& self=*static_cast<Sampler*>(context);
    std::lock_guard<std::mutex> lock(self.mutex);
    for(auto& row:self.devices) if(row.handle.Get()==device) {row.systemButtons=current;break;}
  }
  void Initialize() {
    initialized=true;
    xinputModule=LoadLibraryExW(L"xinput1_4.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(!xinputModule) xinputModule=LoadLibraryExW(L"xinput9_1_0.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(xinputModule) xinputRead=reinterpret_cast<XInputRead>(GetProcAddress(xinputModule,"XInputGetState"));
    gameInputModule=LoadLibraryExW(L"gameinput.dll",nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if(gameInputModule) {
      const auto create=reinterpret_cast<decltype(&GameInputCreate)>(GetProcAddress(gameInputModule,"GameInputCreate"));
      if(create&&SUCCEEDED(create(input.GetAddressOf()))) {
        const auto kinds=GameInputKindMouse|GameInputKindKeyboard|GameInputKindGamepad|GameInputKindController;
        if(SUCCEEDED(input->RegisterDeviceCallback(nullptr,kinds,GameInputDeviceConnected,
                     GameInputBlockingEnumeration,this,OnDevice,&deviceCallback))) return;
        input.Reset();
      }
    }
  }
  static void PadReading(Device& device,const GameInputGamepadState& pad) {
    constexpr GameInputGamepadButtons buttons[]={GameInputGamepadA,GameInputGamepadB,GameInputGamepadX,
      GameInputGamepadY,GameInputGamepadLeftShoulder,GameInputGamepadRightShoulder,GameInputGamepadView,
      GameInputGamepadMenu,GameInputGamepadLeftThumbstick,GameInputGamepadRightThumbstick,
      GameInputGamepadDPadUp,GameInputGamepadDPadDown,GameInputGamepadDPadLeft,GameInputGamepadDPadRight};
    for(UINT i=0;i<std::size(buttons);++i) device.buttons[PadFirst-WheelFirst+i]=(pad.buttons&buttons[i])!=0;
    SetPadAxes(device.buttons,pad.leftTrigger,pad.rightTrigger,pad.leftThumbstickX,pad.leftThumbstickY,
               pad.rightThumbstickX,pad.rightThumbstickY);
  }
  static void RawReading(Device& device,IGameInputReading& reading) {
    std::array<bool,ButtonCount> buttons{};
    std::array<float,AxisCount> axes{};
    std::array<GameInputSwitchPosition,HatCount> hats{};
    const auto buttonCount=reading.GetControllerButtonState(UINT(buttons.size()),buttons.data());
    const auto axisCount=reading.GetControllerAxisState(UINT(axes.size()),axes.data());
    const auto hatCount=reading.GetControllerSwitchState(UINT(hats.size()),hats.data());
    for(UINT i=0;i<buttonCount && i<buttons.size();++i)
      device.buttons[ButtonFirst-WheelFirst+i]=buttons[i];
    for(UINT i=0;i<axisCount && i<axes.size();++i) {
      const double value=2.0*axes[i]-1.0;
      SetAxis(device.buttons,AxisFirst+2*i,-value);
      SetAxis(device.buttons,AxisFirst+2*i+1,value);
    }
    for(UINT i=0;i<hatCount && i<hats.size();++i) {
      const auto directions=HatDirections(hats[i]);
      for(UINT j=0;j<4;++j) device.buttons[HatFirst-WheelFirst+4*i+j]=(directions&(1u<<j))!=0;
    }
  }
  static void ReadWheel(Device& device,const ComPtr<IGameInputReading>& reading,bool focused) {
    GameInputMouseState mouse{};
    if(!reading->GetMouseState(&mouse)) {device.primed=false;return;}
    if(focused&&device.primed) {
      if(mouse.wheelY!=device.wheelY) wheelSequence[mouse.wheelY>device.wheelY?0:1].fetch_add(1,std::memory_order_relaxed);
      if(mouse.wheelX!=device.wheelX) wheelSequence[mouse.wheelX<device.wheelX?2:3].fetch_add(1,std::memory_order_relaxed);
    }
    device.wheelX=mouse.wheelX;device.wheelY=mouse.wheelY;device.primed=focused;
  }
  void ReadDevices(unsigned features,bool focused,Buttons& result) {
    // Device callbacks only update this list; Unity and Ins consume the published snapshot.
    std::lock_guard<std::mutex> lock(mutex);
    for(auto& device:devices) {
      if((features&MouseWheel)&&(device.kinds&GameInputKindMouse)) {
        ComPtr<IGameInputReading> reading;
        if(SUCCEEDED(input->GetCurrentReading(GameInputKindMouse,device.handle.Get(),reading.GetAddressOf()))) {
          if(focused&&device.primed&&device.lastMouse) {
            // Preserve direction changes between polls while bounding mouse-motion reads.
            for(unsigned i=0;i<128&&device.lastMouse->GetSequenceNumber(GameInputKindMouse)!=
                                      reading->GetSequenceNumber(GameInputKindMouse);++i) {
              ComPtr<IGameInputReading> next;
              if(FAILED(input->GetNextReading(device.lastMouse.Get(),GameInputKindMouse,
                                              device.handle.Get(),next.GetAddressOf()))) break;
              if(next->GetSequenceNumber(GameInputKindMouse)>reading->GetSequenceNumber(GameInputKindMouse)) break;
              ReadWheel(device,next,true);
              device.lastMouse=std::move(next);
            }
          }
          ReadWheel(device,reading,focused);
          device.lastMouse=std::move(reading);
        }else {device.primed=false;device.lastMouse.Reset();}
      }
      if((features&EnterKeys)&&(device.kinds&GameInputKindKeyboard)) {
        ComPtr<IGameInputReading> reading;
        if(SUCCEEDED(input->GetCurrentReading(GameInputKindKeyboard,device.handle.Get(),reading.GetAddressOf()))) {
          std::array<GameInputKeyState,256> keys{};
          const auto count=reading->GetKeyState(UINT(keys.size()),keys.data());
          for(UINT i=0;i<count&&i<keys.size();++i) if(keys[i].virtualKey==VK_RETURN) {
            const bool extended=(keys[i].scanCode&0xe000)==0xe000 || (keys[i].scanCode&0x100)!=0;
            result[(extended?NumpadEnter:MainEnter)-WheelFirst]=true;
          }
        }
      }
      if((features&PadButtons)&&(device.kinds&GameInputKindGamepad)) {
        ComPtr<IGameInputReading> reading;
        GameInputGamepadState pad{};
        if(SUCCEEDED(input->GetCurrentReading(GameInputKindGamepad,device.handle.Get(),reading.GetAddressOf())) &&
           reading->GetGamepadState(&pad)) {
          padAvailable=true;
          PadReading(device,pad);
          device.buttons[PadGuide-WheelFirst]=(device.systemButtons&GameInputSystemButtonGuide)!=0;
          device.buttons[PadShare-WheelFirst]=(device.systemButtons&GameInputSystemButtonShare)!=0;
        }
        else for(UINT code=PadFirst;code<PadEnd;++code) device.buttons.reset(code-WheelFirst);
      }
      if((features&RawControls)&&(device.kinds&GameInputKindController)) {
        ComPtr<IGameInputReading> reading;
        if(SUCCEEDED(input->GetCurrentReading(GameInputKindController,device.handle.Get(),reading.GetAddressOf()))) RawReading(device,*reading.Get());
        else for(UINT code=ButtonFirst;code<HatFirst+4*HatCount;++code) device.buttons.reset(code-WheelFirst);
      }
      result|=device.buttons;
    }
  }
  void ReadXInput(Buttons& result) {
    if(!xinputRead) return;
    const auto now=GetTickCount64();
    constexpr WORD masks[]={XINPUT_GAMEPAD_A,XINPUT_GAMEPAD_B,XINPUT_GAMEPAD_X,XINPUT_GAMEPAD_Y,
      XINPUT_GAMEPAD_LEFT_SHOULDER,XINPUT_GAMEPAD_RIGHT_SHOULDER,XINPUT_GAMEPAD_BACK,XINPUT_GAMEPAD_START,
      XINPUT_GAMEPAD_LEFT_THUMB,XINPUT_GAMEPAD_RIGHT_THUMB,XINPUT_GAMEPAD_DPAD_UP,XINPUT_GAMEPAD_DPAD_DOWN,
      XINPUT_GAMEPAD_DPAD_LEFT,XINPUT_GAMEPAD_DPAD_RIGHT};
    for(DWORD i=0;i<xinputSlots.size();++i) {
      auto& slot=xinputSlots[i];
      if(now<slot.retry) continue;
      XINPUT_STATE state{};
      if(xinputRead(i,&state)!=ERROR_SUCCESS) {
        slot.buttons.reset();
        slot.retry=now+1000;
        continue;
      }
      const auto& pad=state.Gamepad;
      for(UINT j=0;j<std::size(masks);++j) slot.buttons[PadFirst-WheelFirst+j]=(pad.wButtons&masks[j])!=0;
      SetPadAxes(slot.buttons,pad.bLeftTrigger/255.0,pad.bRightTrigger/255.0,pad.sThumbLX/32768.0,
                 pad.sThumbLY/32768.0,pad.sThumbRX/32768.0,pad.sThumbRY/32768.0);
      result|=slot.buttons;
    }
  }
public:
  ~Sampler() {
    if(input&&systemCallback) input->UnregisterCallback(systemCallback,(std::numeric_limits<uint64_t>::max)());
    if(input&&deviceCallback) input->UnregisterCallback(deviceCallback,(std::numeric_limits<uint64_t>::max)());
    devices.clear();
    input.Reset();
    if(gameInputModule) FreeLibrary(gameInputModule);
    if(xinputModule) FreeLibrary(xinputModule);
  }
  void Poll(bool focused,unsigned configured) {
    // High-frequency Win32 VK edge latching: captures brief keypress taps occurring
    // between Unity frames (e.g. during scene/shader load hitches) without double-firing.
    // Skip all 254 VK syscalls when unfocused, and seed prevVkDown without latching on focus gain!
    {
      if(!focused) {
        if(wasFocused) {
          for(auto& word:latchedVkPress) word.store(0,std::memory_order_relaxed);
          for(auto& word:liveVkDown) word.store(0,std::memory_order_relaxed);
          liveVkValid.store(false,std::memory_order_release);
          wasFocused=false;
        }
      } else {
        const bool justFocused=!wasFocused;
        wasFocused=true;
        const int64_t pollQpc=NowQpc();
        const bool swapMouse=GetSystemMetrics(SM_SWAPBUTTON)!=0;
        auto vkDown=[&](UINT code)->bool{
          if(swapMouse&&(code==VK_LBUTTON||code==VK_RBUTTON))
            return (GetAsyncKeyState(code==VK_LBUTTON?VK_RBUTTON:VK_LBUTTON)&0x8000)!=0;
          return (GetAsyncKeyState(int(code))&0x8000)!=0;
        };
        const bool lctrl=vkDown(VK_LCONTROL),rctrl=vkDown(VK_RCONTROL),ctrl=lctrl||rctrl||vkDown(VK_CONTROL);
        const bool lshift=vkDown(VK_LSHIFT),rshift=vkDown(VK_RSHIFT),shift=lshift||rshift||vkDown(VK_SHIFT);
        const bool lalt=vkDown(VK_LMENU),ralt=vkDown(VK_RMENU),alt=lalt||ralt||vkDown(VK_MENU);
        const bool lwin=vkDown(VK_LWIN),rwin=vkDown(VK_RWIN),win=lwin||rwin;
        uint8_t baseMods=0;
        if(ctrl) baseMods|=MOD_CONTROL;
        if(shift) baseMods|=MOD_SHIFT;
        if(alt) baseMods|=MOD_ALT;
        if(win) baseMods|=MOD_WIN;
        const bool useMask=watchedVkMaskActive.load(std::memory_order_acquire);
        for(size_t w=0;w<8;++w) {
          uint32_t wordMask=useMask?watchedVkMask[w].load(std::memory_order_relaxed):0xFFFFFFFFu;
          if(w==0) wordMask&=~1u;
          if(w==7) wordMask&=~0x80000000u;
          prevVkDown[w]&=wordMask;
          while(wordMask) {
            unsigned long b=0;
            _BitScanForward(&b,wordMask);
            wordMask&=(wordMask-1u);
            const UINT vk=UINT(w*32+b);
            const bool nowDown=vkDown(vk);
            const uint32_t bit=1u<<b;
            const bool wasDown=(prevVkDown[w]&bit)!=0;
            if(nowDown) prevVkDown[w]|=bit; else prevVkDown[w]&=~bit;
            if(!justFocused&&nowDown&&!wasDown) {
              uint8_t effMods=baseMods;
              if(vk==VK_CONTROL||(vk==VK_LCONTROL&&!rctrl)||(vk==VK_RCONTROL&&!lctrl)) effMods&=~MOD_CONTROL;
              if(vk==VK_SHIFT||(vk==VK_LSHIFT&&!rshift)||(vk==VK_RSHIFT&&!lshift)) effMods&=~MOD_SHIFT;
              if(vk==VK_MENU||(vk==VK_LMENU&&!ralt)||(vk==VK_RMENU&&!lalt)) effMods&=~MOD_ALT;
              if((vk==VK_LWIN&&!rwin)||(vk==VK_RWIN&&!lwin)) effMods&=~MOD_WIN;
              latchedVkMods[vk].store(effMods,std::memory_order_relaxed);
              latchedVkQpc[vk].store(pollQpc,std::memory_order_relaxed);
              latchedVkPress[w].fetch_or(bit,std::memory_order_release);
            }
          }
        }
        for(size_t w=0;w<8;++w) liveVkDown[w].store(prevVkDown[w],std::memory_order_relaxed);
        liveVkValid.store(true,std::memory_order_release);
      }
    }
    const auto features=configured|requested.exchange(0,std::memory_order_relaxed);
    if(!features&&!polling) return;
    polling=features!=0;
    if(!(features&MouseWheel)) {
      std::lock_guard<std::mutex> lock(mutex);
      for(auto& device:devices) {device.primed=false;device.lastMouse.Reset();}
    }
    if(!initialized) Initialize();
    if(input&&(features&PadButtons)&&!systemCallback&&!systemButtonsRegistered) {
      systemButtonsRegistered=true;
      const auto status=input->RegisterSystemButtonCallback(nullptr,GameInputSystemButtonGuide|GameInputSystemButtonShare,
                                                             this,OnSystemButton,&systemCallback);
      if(FAILED(status)) systemCallback=0;
    }
    Buttons state;
    padAvailable=false;
    if(input&&features) ReadDevices(features,focused,state);
    if((features&PadButtons)&&(!input||!padAvailable)) ReadXInput(state);
    for(UINT i=0;i<published.size();++i) {
      unsigned bits=0;
      for(UINT j=0;j<32;++j) if(state[32*i+j]) bits|=1u<<j;
      published[i].store(bits,std::memory_order_relaxed);
    }
    wheelFrame.Capture(focused);
  }
};
}
