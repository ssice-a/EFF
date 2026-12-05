#pragma once
#include "eiem_keys.h"
#include <GameInput.h>
#include <Xinput.h>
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
inline thread_local WheelFrame wheelFrame;
inline bool Down(UINT code) {
  if(!code) return false;
  if(code<=0xfe) {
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
