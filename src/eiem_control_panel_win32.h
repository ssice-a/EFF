#pragma once
#include "eiem_control_panel.h"
#include "eiem_gui_images.h"
#include "../deps/imgui/imgui.h"
#include "../deps/imgui/imgui_impl_win32.h"
#include "../deps/imgui/imgui_impl_dx11.h"
#include <d3d11.h>
#include <dwmapi.h>
#include <wrl/client.h>
#include <limits>
#include <set>
#include <sstream>
#include <fstream>
#if defined(EIEM_STATIC_RUNTIME)
#pragma comment(lib,"bin/imgui-static/eiem_imgui.lib")
#pragma comment(lib,"bin/imgui-static/eiem_lua.lib")
#else
#pragma comment(lib,"bin/imgui/eiem_imgui.lib")
#pragma comment(lib,"bin/imgui/eiem_lua.lib")
#endif
#pragma comment(lib,"d3d11.lib")
#pragma comment(lib,"dwmapi.lib")
#pragma comment(lib,"gdi32.lib")
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND,UINT,WPARAM,LPARAM);

// Only the UI thread owns ImGui and its offscreen D3D device. GDI paints the
// window without advertising a second game swap chain to process-wide hooks.
namespace EiemControlPanel {
class Window {
  template<class T> using Ptr=Microsoft::WRL::ComPtr<T>;
  Store& store;HWND hwnd=nullptr;bool shown=false,win32Ready=false,rendererReady=false;
  ImGuiContext* gui=nullptr;
  D3D_DRIVER_TYPE graphicsDriver=D3D_DRIVER_TYPE_WARP;
  Ptr<ID3D11Device> device;
  Ptr<ID3D11DeviceContext> context;
  Ptr<ID3D11Texture2D> surface,readback;
  Ptr<ID3D11RenderTargetView> target;
  UINT surfaceWidth=0,surfaceHeight=0;
  std::vector<uint32_t> pixels;
  BITMAPINFO bitmap{};
  bool paintFailed=false;
  bool drewIns=false,authorOnly=false;
  std::shared_ptr<const Snapshot> view;
  std::shared_ptr<const PlaybackUpdate> playbackUpdate;
  const Snapshot::Playback& Playback(const std::string& id) const {
    return PlaybackFor(*view,playbackUpdate.get(),id);
  }
  const Snapshot::StageClocks& GroupClocks() const {
    return playbackUpdate&&playbackUpdate->groups?*playbackUpdate->groups:view->stageGroupClocks;
  }
  std::weak_ptr<const std::vector<EiemDirectory::Package>> shapeVisibilityGraph;
  std::map<std::string,std::set<std::string>> shapeVisibility;
  const std::set<std::string>* hiddenShapes=nullptr;
  EiemGuiImages customImages;
  EiemGuiState customState;
  struct CustomPanel {
    EiemLuaUi script;
    uint64_t session;
    ULONGLONG queueNoticeUntil=0;
    CustomPanel(const std::string& id,EiemGuiState& state,uint64_t serial):script(id,&state,serial),session(serial){}
  };
  std::map<std::string,CustomPanel> custom;
  // An empty error denotes the panel limit, whose message follows the UI language.
  std::map<std::string,std::string> customErrors;
  ULONGLONG insQueueNoticeUntil=0;
  bool pendingTooltip=false;
  bool TooltipHovered(ImGuiHoveredFlags flags=0){
    const bool show=ImGui::IsItemHovered(flags|ImGuiHoveredFlags_DelayNormal);
    pendingTooltip|=!show&&ImGui::IsItemHovered(flags);
    return show;
  }
  UINT width=604,height=640;
  std::exception_ptr pendingError;
  bool layoutsDrawn=false,regionApplied=false;
  bool english=false,showSettings=false;
  float fontSize=17.f,appliedFontSize=0.f;
  int savedAudioMixMode=1;
  double savedAudioMaxDist=20.0;
  bool savedStandInCloth=true;
  bool hasSavedAudioMixMode=false,hasSavedAudioMaxDist=false,hasSavedStandInCloth=false;
  std::string savedCharacter,selectedTab="appearance";
  std::string parameterPackage;
  std::string selectedActionPackage,selectedActionItem;
  const EiemCharacterMods::Group* activeActionsGroup=nullptr;
  std::map<EiemCharacterMods::Category,std::string> lastGroupByCategory;
  char scopeFilter[128]{};
  char modFilter[128]{};
  char appearanceFilter[128]{};
  char parameterFilter[128]{};
  char actionSelectorFilter[96]{};
  char stageTimelineFilter[96]{};
  bool onlyLiveCharacters=false;
  int effectsFilterMode=0;
  bool effectsIncludeBundled=false;
  bool effectsIncludeBundledExplicit=false;
  bool restoreCharacter=false,restoreTab=false;
  ULONGLONG nextCharacterRestoreAt=0;
  UINT insWidth=604,insHeight=640;
  ULONGLONG saveLayoutAt=0;
  std::vector<RECT> appliedRegion;
  const char* Localized(const char* chinese,const char* translated) const {
    return english?translated:chinese;
  }
  void UpdateWindowTitle(){
    SetWindowTextW(hwnd,english?L"EFF Mod Controls":L"EFF Mod 控制");
  }
  const char* QueueFullMessage() const {
    return Localized(u8"操作队列已满，本次操作未提交。请稍后重试。","The command queue is full. Please try again.");
  }
  void RegisterInsSettings(){
    ImGuiSettingsHandler handler;
    handler.TypeName="EFF";
    handler.TypeHash=ImHashStr(handler.TypeName);
    handler.UserData=this;
    handler.ReadOpenFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,const char* name)->void*{
      return strcmp(name,"Ins")==0?settings->UserData:nullptr;
    };
    handler.ReadLineFn=[](ImGuiContext*,ImGuiSettingsHandler*,void* entry,const char* line){
      auto& panel=*static_cast<Window*>(entry);
      unsigned w=0,h=0;
      if(sscanf(line,"Size=%u,%u",&w,&h)==2&&w>=420&&h>=320&&w<=32767&&h<=32767){
        panel.insWidth=std::min(w,UINT(std::max(420,GetSystemMetrics(SM_CXMAXTRACK))));
        panel.insHeight=std::min(h,UINT(std::max(320,GetSystemMetrics(SM_CYMAXTRACK))));
      }
      if(strcmp(line,"Language=en")==0)panel.english=true;
      if(strcmp(line,"Language=zh-CN")==0)panel.english=false;
      if(strncmp(line,"CharacterHex=",13)==0){
        std::string hex=line+13,decoded;
        if(hex.size()<=8192&&hex.size()%2==0){
          auto digit=[](char c)->int {if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;return -1;};
          bool valid=true;
          for(size_t i=0;i<hex.size();i+=2){int high=digit(hex[i]),low=digit(hex[i+1]);if(high<0||low<0){valid=false;break;}decoded.push_back(char(high*16+low));}
          if(valid){panel.savedCharacter=std::move(decoded);panel.restoreCharacter=true;}
        }
      }
      if(strncmp(line,"Tab=",4)==0){
        const std::string tab=line+4;
        if(tab=="appearance"||tab=="animation"||tab=="keys"||tab=="parameters"||tab=="author"){
          panel.selectedTab=tab=="author"?"parameters":tab;panel.restoreTab=true;
        }
      }
      if(strcmp(line,"Settings=1")==0)panel.showSettings=true;
      if(strcmp(line,"Settings=0")==0)panel.showSettings=false;
      int mixMode=1;
      if(sscanf(line,"StageAudioMixMode=%d",&mixMode)==1&&mixMode>=0&&mixMode<=2){
        panel.savedAudioMixMode=mixMode;panel.hasSavedAudioMixMode=true;
      }
      double maxDist=20.0;
      if(sscanf(line,"StageAudioMaxDist=%lf",&maxDist)==1&&std::isfinite(maxDist)&&maxDist>=5.0&&maxDist<=60.0){
        panel.savedAudioMaxDist=maxDist;panel.hasSavedAudioMaxDist=true;
      }
      int standInCloth=1;
      if(sscanf(line,"StageStandInCloth=%d",&standInCloth)==1&&(standInCloth==0||standInCloth==1)){
        panel.savedStandInCloth=(standInCloth!=0);panel.hasSavedStandInCloth=true;
      }
      float parsedFont=17.f;
      if(sscanf(line,"FontSize=%f",&parsedFont)==1&&std::isfinite(parsedFont)&&parsedFont>=12.f&&parsedFont<=28.f){
        panel.fontSize=std::round(parsedFont*2.f)*0.5f;
      }
    };
    handler.WriteAllFn=[](ImGuiContext*,ImGuiSettingsHandler* settings,ImGuiTextBuffer* output){
      const auto& panel=*static_cast<Window*>(settings->UserData);
      std::string hex;
      constexpr char digits[]="0123456789abcdef";
      for(unsigned char c:panel.savedCharacter){hex.push_back(digits[c>>4]);hex.push_back(digits[c&15]);}
      output->appendf("[EFF][Ins]\nSize=%u,%u\nLanguage=%s\nCharacterHex=%s\nTab=%s\nSettings=%d\nFontSize=%.1f\n",
                      panel.insWidth,panel.insHeight,panel.english?"en":"zh-CN",hex.c_str(),
                      panel.selectedTab.c_str(),int(panel.showSettings),panel.fontSize);
      if(panel.hasSavedAudioMixMode)output->appendf("StageAudioMixMode=%d\n",panel.savedAudioMixMode);
      if(panel.hasSavedAudioMaxDist)output->appendf("StageAudioMaxDist=%.2f\n",panel.savedAudioMaxDist);
      if(panel.hasSavedStandInCloth)output->appendf("StageStandInCloth=%d\n",int(panel.savedStandInCloth));
      output->append("\n");
    };
    ImGui::AddSettingsHandler(&handler);
  }
  void LoadGuiSettings(){
    if(store.guiSettingsPath.empty())return;
    std::ifstream input(store.guiSettingsPath,std::ios::binary|std::ios::ate);
    if(!input)return;
    const auto size=input.tellg();
    if(size<0||size>std::streamoff(1024*1024)){
      store.Report("stage=gui-settings-load reason=invalid-file");return;
    }
    std::string data(static_cast<size_t>(size),'\0');input.seekg(0);
    if(!data.empty()&&!input.read(data.data(),static_cast<std::streamsize>(size))){
      store.Report("stage=gui-settings-load reason=read-failed");return;
    }
    ImGui::LoadIniSettingsFromMemory(data.data(),data.size());
    customState.RememberLoadedWindowSettings();
    if(hasSavedAudioMixMode)store.Submit({0,0,Action::AudioMixMode,{},"init",double(savedAudioMixMode)});
    if(hasSavedAudioMaxDist)store.Submit({0,0,Action::AudioMaxDist,{},"init",savedAudioMaxDist});
    if(hasSavedStandInCloth)store.Submit({0,0,Action::StageStandInClothToggle,{},"init",savedStandInCloth?1.0:0.0});
    store.Report("stage=gui-settings-loaded bytes="+std::to_string(data.size()));
  }
  void SaveGuiSettings(){
    if(!gui||store.guiSettingsPath.empty())return;
    ImGui::GetIO().WantSaveIniSettings=false;
    saveLayoutAt=0;
    std::filesystem::path temporary;
    try{
      temporary=store.guiSettingsPath;
      temporary+=L".tmp-"+std::to_wstring(GetCurrentProcessId());
      size_t size=0;const char* data=ImGui::SaveIniSettingsToMemory(&size);
      {
        std::ofstream output(temporary,std::ios::binary|std::ios::trunc);
        output.write(data,static_cast<std::streamsize>(size));output.flush();
        if(!output)throw std::runtime_error("temporary settings write failed");
      }
      if(!MoveFileExW(temporary.c_str(),store.guiSettingsPath.c_str(),MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH))
        throw std::runtime_error("settings replace failed win32="+std::to_string(GetLastError()));
    }catch(const std::exception& error){
      std::error_code ignored;
      if(!temporary.empty())std::filesystem::remove(temporary,ignored);
      store.Report(std::string("stage=gui-settings-save reason=")+error.what());
    }
  }
  void SetAuthorOnly(bool value){
    if(authorOnly==value)return;
    if(IsZoomed(hwnd))ShowWindow(hwnd,SW_RESTORE);
    authorOnly=value;
    const auto exStyle=DWORD(GetWindowLongPtrW(hwnd,GWL_EXSTYLE));
    const DWORD visible=DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE))&WS_VISIBLE;
    const DWORD style=visible|(authorOnly?WS_POPUP:insStyle);
    SetWindowLongPtrW(hwnd,GWL_STYLE,style);
    RECT outer{0,0,LONG(insWidth),LONG(insHeight)};
    AdjustWindowRectExForDpi(&outer,style,FALSE,exStyle,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,HWND_TOPMOST,0,0,outer.right-outer.left,outer.bottom-outer.top,
      SWP_NOMOVE|SWP_NOACTIVATE|SWP_FRAMECHANGED);
    if(!authorOnly)SetWindowRgn(hwnd,nullptr,TRUE);
    regionApplied=false;
  }
  void ApplyAuthorRegion(){
    if(!authorOnly||!gui)return;
    auto rects=customState.ActiveCustomRects();
    auto* notice=ImGui::FindWindowByName("##EFF command queue");
    if(notice&&notice->Active&&!notice->Hidden)rects.push_back(EiemGuiState::ClippedRect(*notice));
    if(regionApplied&&rects.size()==appliedRegion.size()&&std::equal(rects.begin(),rects.end(),appliedRegion.begin(),
       [](const RECT& a,const RECT& b){return EqualRect(&a,&b)!=FALSE;}))return;
    HRGN combined=CreateRectRgn(0,0,0,0);
    if(!combined)return;
    for(const auto& rect:rects){
      HRGN part=CreateRectRgn(rect.left,rect.top,rect.right,rect.bottom);
      if(!part)continue;
      CombineRgn(combined,combined,part,RGN_OR);DeleteObject(part);
    }
    if(SetWindowRgn(hwnd,combined,TRUE)){appliedRegion=std::move(rects);regionApplied=true;}
    else DeleteObject(combined);
  }
  void Check(HRESULT result,const char* stage) {
#ifdef EIEM_PANEL_TEST
    if(store.graphicsFailure){auto injected=store.graphicsFailure(stage);if(FAILED(injected))result=injected;}
#endif
    if(SUCCEEDED(result))return;
    std::ostringstream message;message<<"stage="<<stage<<" hr=0x"<<std::hex<<uint32_t(result);
    if(device)message<<" removed=0x"<<uint32_t(device->GetDeviceRemovedReason());
    throw std::runtime_error(message.str());
  }
  static constexpr UINT_PTR resizeTimer=1;
  static constexpr DWORD insStyle=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_THICKFRAME|WS_MAXIMIZEBOX;
  std::string holdPackage,holdName;
#ifdef EIEM_PANEL_TEST
  std::map<std::tuple<Action,std::string,std::string>,RECT> testItems;
  std::vector<std::tuple<int,int,bool>> testMouse;
  float testScrollMax=0;
  bool testCaptureBackground=false;
  UINT testBackgroundX=0,testBackgroundY=0,testBackgroundAlpha=0;
#endif
  void Item(Action action,const std::string& package,const std::string& name={}) {
#ifdef EIEM_PANEL_TEST
    auto a=ImGui::GetItemRectMin(),b=ImGui::GetItemRectMax();
    testItems[{action,package,name}]={LONG(a.x),LONG(a.y),LONG(b.x),LONG(b.y)};
#else
    (void)action;(void)package;(void)name;
#endif
  }
  void StopHold() {
    if(!holdName.empty())Send(Action::Hold,holdPackage,holdName,0);
    holdPackage.clear();holdName.clear();
  }
  bool Send(Action action,const std::string& package,const std::string& name={},double value=0) {
    if(!view)return false;
    if(store.Submit({view->revision,view->scope,action,package,name,value}))return true;
    QueueFull(insQueueNoticeUntil,"insMod=",package);
    return false;
  }
  void QueueFull(ULONGLONG& noticeUntil,const char* source,const std::string& package) {
    const auto now=GetTickCount64();
    if(now>=noticeUntil)store.Report(std::string(source)+package+" reason=command-queue-full");
    noticeUntil=now+4000;
  }
  void DrawQueueNotice(bool ins) {
    const auto now=GetTickCount64();
    if(!(ins&&now<insQueueNoticeUntil)&&std::none_of(custom.begin(),custom.end(),[&](const auto& row){
      return now<row.second.queueNoticeUntil;
    }))return;
    ImGui::SetNextWindowPos({float(width)/2,12},ImGuiCond_Always,{.5f,0});
    if(ImGui::Begin("##EFF command queue",nullptr,ImGuiWindowFlags_NoDecoration|ImGuiWindowFlags_NoInputs|
        ImGuiWindowFlags_NoSavedSettings|ImGuiWindowFlags_NoFocusOnAppearing|ImGuiWindowFlags_AlwaysAutoResize)){
      ImGui::BringWindowToDisplayFront(ImGui::GetCurrentWindow());
      ImGui::PushTextWrapPos(std::max(180.f,float(width)-48.f));
      ImGui::TextUnformatted(QueueFullMessage());
      ImGui::PopTextWrapPos();
    }
    ImGui::End();
  }
  void ApplyFontSize(float px){
    const float clamped=std::clamp(std::round(px*2.f)*0.5f,12.f,28.f);
    fontSize=clamped;
    if(!gui)return;
    auto& style=ImGui::GetStyle();
    const float s=clamped/17.f;
    style.FontSizeBase=clamped;
    style.WindowPadding={std::round(18.f*s),std::round(18.f*s)};
    style.ItemSpacing={std::round(10.f*s),std::round(10.f*s)};
    style.FramePadding={std::round(9.f*s),std::round(6.f*s)};
    style.ScrollbarSize=std::max(10.f,std::round(14.f*s));
    appliedFontSize=clamped;
  }
  void WrappedTooltip(const char* text) const {
    if(!text||!*text)return;
    ImGui::BeginTooltip();
    ImGui::PushTextWrapPos(std::clamp(float(width)*0.72f,220.f,440.f));
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::EndTooltip();
  }
  static void TextDisabledWrapped(const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::TextWrapped("%s",text);
    ImGui::PopStyleColor();
  }
  static void TextColoredWrapped(const ImVec4& color,const char* text){
    ImGui::PushStyleColor(ImGuiCol_Text,color);
    ImGui::TextWrapped("%s",text);
    ImGui::PopStyleColor();
  }
  static float CalcButtonWidth(const char* label,bool smallBtn=false){
    const auto& style=ImGui::GetStyle();
    const float padX=smallBtn?style.FramePadding.x:style.FramePadding.x;
    return ImGui::CalcTextSize(label,nullptr,true).x+2.f*padX+2.f;
  }
  static float CalcCheckboxWidth(const char* label){
    const auto& style=ImGui::GetStyle();
    return ImGui::GetFrameHeight()+style.ItemInnerSpacing.x+ImGui::CalcTextSize(label,nullptr,true).x+4.f;
  }
  static float CalcRadioWidth(const char* label){
    return CalcCheckboxWidth(label);
  }
  static bool FlowSameLine(float nextWidth){
    const float spacing=ImGui::GetStyle().ItemSpacing.x;
    const float rightEdge=ImGui::GetCursorScreenPos().x+ImGui::GetContentRegionAvail().x;
    if(ImGui::GetItemRectMax().x+spacing+nextWidth<=rightEdge){
      ImGui::SameLine();
      return true;
    }
    return false;
  }
  static bool CheckboxWrapped(const char* id,const char* label,bool* value){
    const float avail=ImGui::GetContentRegionAvail().x;
    if(CalcCheckboxWidth(label)<=avail){
      std::string full=std::string(label)+"##"+id;
      return ImGui::Checkbox(full.c_str(),value);
    }
    ImGui::BeginGroup();
    std::string boxId=std::string("##cb_")+id;
    bool changed=ImGui::Checkbox(boxId.c_str(),value);
    ImGui::SameLine(0.f,ImGui::GetStyle().ItemInnerSpacing.x);
    ImGui::BeginGroup();
    ImGui::TextWrapped("%s",label);
    ImGui::EndGroup();
    if(ImGui::IsItemClicked()){*value=!*value;changed=true;}
    ImGui::EndGroup();
    return changed;
  }
  int GripSize() const {return MulDiv(20,int(GetDpiForWindow(hwnd)),96);}
  static LRESULT CALLBACK Procedure(HWND hwnd,UINT msg,WPARAM wp,LPARAM lp) {
    auto* self=reinterpret_cast<Window*>(GetWindowLongPtrW(hwnd,GWLP_USERDATA));
    if(msg==WM_NCCREATE){self=static_cast<Window*>(reinterpret_cast<CREATESTRUCTW*>(lp)->lpCreateParams);self->hwnd=hwnd;SetWindowLongPtrW(hwnd,GWLP_USERDATA,reinterpret_cast<LONG_PTR>(self));}
    if(!self)return DefWindowProcW(hwnd,msg,wp,lp);
    if(msg==WM_GETMINMAXINFO){
      RECT minimum{0,0,420,320};
      AdjustWindowRectExForDpi(&minimum,DWORD(GetWindowLongPtrW(hwnd,GWL_STYLE)),FALSE,DWORD(GetWindowLongPtrW(hwnd,GWL_EXSTYLE)),GetDpiForWindow(hwnd));
      auto info=reinterpret_cast<MINMAXINFO*>(lp);info->ptMinTrackSize={minimum.right-minimum.left,minimum.bottom-minimum.top};return 0;
    }
    if(msg==WM_NCHITTEST&&!self->authorOnly){
      auto hit=DefWindowProcW(hwnd,msg,wp,lp);if(hit!=HTCLIENT||IsZoomed(hwnd))return hit;
      POINT p{static_cast<short>(LOWORD(lp)),static_cast<short>(HIWORD(lp))};ScreenToClient(hwnd,&p);RECT client{};GetClientRect(hwnd,&client);
      if(p.x>=client.right-self->GripSize()&&p.y>=client.bottom-self->GripSize())return HTBOTTOMRIGHT;
      return hit;
    }
    // The native move/resize loop owns message dispatch until the drag ends.
    // Keep rendering here on the UI thread, including swap-chain resizing.
    if(msg==WM_ENTERSIZEMOVE){self->StopHold();SetTimer(hwnd,resizeTimer,16,nullptr);return 0;}
    if(msg==WM_EXITSIZEMOVE){KillTimer(hwnd,resizeTimer);return 0;}
    if(msg==WM_TIMER&&wp==resizeTimer){
      try{if(self->rendererReady)self->Tick();}catch(...){self->pendingError=std::current_exception();KillTimer(hwnd,resizeTimer);}
      return 0;
    }
    if(msg==WM_DESTROY)KillTimer(hwnd,resizeTimer);
    if(self->gui){ImGui::SetCurrentContext(self->gui);if(ImGui_ImplWin32_WndProcHandler(hwnd,msg,wp,lp))return 1;}
    if(msg==WM_CLOSE){self->store.Close();self->StopHold();self->Visible(false);return 0;}
    if(msg==WM_SIZE&&wp!=SIZE_MINIMIZED){
      self->width=LOWORD(lp);self->height=HIWORD(lp);
      if(!self->authorOnly&&wp==SIZE_RESTORED&&self->width>=420&&self->height>=320&&
         (self->insWidth!=self->width||self->insHeight!=self->height)){
        self->insWidth=self->width;self->insHeight=self->height;
        self->saveLayoutAt=GetTickCount64()+500;
      }
      return 0;
    }
    if(msg==WM_ERASEBKGND)return 1;
    if(msg==WM_PAINT){self->Paint();return 0;}
    return DefWindowProcW(hwnd,msg,wp,lp);
  }
  static const char* DriverName(D3D_DRIVER_TYPE driver){return driver==D3D_DRIVER_TYPE_WARP?"warp":"hardware";}
  static D3D_DRIVER_TYPE OtherDriver(D3D_DRIVER_TYPE driver){
    return driver==D3D_DRIVER_TYPE_WARP?D3D_DRIVER_TYPE_HARDWARE:D3D_DRIVER_TYPE_WARP;
  }
  void Graphics(D3D_DRIVER_TYPE driver) {
    store.Report(std::string("stage=device-create backend=gdi driver=")+DriverName(driver));
    Check(D3D11CreateDevice(nullptr,driver,nullptr,D3D11_CREATE_DEVICE_BGRA_SUPPORT,nullptr,0,D3D11_SDK_VERSION,&device,nullptr,&context),"device-create");
  }
  void ReleaseGraphics() {
    custom.clear();
    customImages.Clear();
    if(gui)ImGui::SetCurrentContext(gui);
    if(rendererReady){ImGui_ImplDX11_Shutdown();rendererReady=false;}
    if(context){context->ClearState();}
    target.Reset();readback.Reset();surface.Reset();context.Reset();device.Reset();
  }
  void RenderTarget() {
    if(target&&surfaceWidth==width&&surfaceHeight==height)return;
    D3D11_TEXTURE2D_DESC desc{};
    desc.Width=width;desc.Height=height;desc.MipLevels=1;desc.ArraySize=1;
    desc.Format=DXGI_FORMAT_B8G8R8A8_UNORM;desc.SampleDesc.Count=1;
    desc.BindFlags=D3D11_BIND_RENDER_TARGET;
    Ptr<ID3D11Texture2D> nextSurface,nextReadback;
    Ptr<ID3D11RenderTargetView> nextTarget;
    Check(device->CreateTexture2D(&desc,nullptr,&nextSurface),"offscreen-texture");
    Check(device->CreateRenderTargetView(nextSurface.Get(),nullptr,&nextTarget),"render-target");
    desc.Usage=D3D11_USAGE_STAGING;desc.BindFlags=0;desc.CPUAccessFlags=D3D11_CPU_ACCESS_READ;
    Check(device->CreateTexture2D(&desc,nullptr,&nextReadback),"readback-texture");
    pixels.resize(size_t(width)*height);
    bitmap={};bitmap.bmiHeader.biSize=sizeof(BITMAPINFOHEADER);
    bitmap.bmiHeader.biWidth=LONG(width);bitmap.bmiHeader.biHeight=-LONG(height);
    bitmap.bmiHeader.biPlanes=1;bitmap.bmiHeader.biBitCount=32;bitmap.bmiHeader.biCompression=BI_RGB;
    target=std::move(nextTarget);surface=std::move(nextSurface);readback=std::move(nextReadback);
    surfaceWidth=width;surfaceHeight=height;
  }
  void ReadFrame(){
    context->OMSetRenderTargets(0,nullptr,nullptr);
    context->CopyResource(readback.Get(),surface.Get());
    D3D11_MAPPED_SUBRESOURCE mapped{};
    const auto result=context->Map(readback.Get(),0,D3D11_MAP_READ,0,&mapped);
    struct Unmap {
      ID3D11DeviceContext* context;
      ID3D11Texture2D* texture;
      ~Unmap(){if(texture)context->Unmap(texture,0);}
    } unmap{context.Get(),SUCCEEDED(result)?readback.Get():nullptr};
    Check(result,"frame-readback");
    const auto stride=size_t(surfaceWidth)*sizeof(uint32_t);
    if(!mapped.pData||mapped.RowPitch<stride)throw std::runtime_error("stage=frame-readback reason=invalid-row-pitch");
    const auto* source=static_cast<const unsigned char*>(mapped.pData);
    for(UINT y=0;y<surfaceHeight;++y)
      std::memcpy(pixels.data()+size_t(y)*surfaceWidth,source+size_t(y)*mapped.RowPitch,stride);
  }
  void Paint(){
    PAINTSTRUCT paint{};
    const auto dc=BeginPaint(hwnd,&paint);
    if(dc&&!pixels.empty()){
      const auto rows=StretchDIBits(dc,0,0,int(surfaceWidth),int(surfaceHeight),0,0,int(surfaceWidth),int(surfaceHeight),
        pixels.data(),&bitmap,DIB_RGB_COLORS,SRCCOPY);
      paintFailed=rows==int(GDI_ERROR);
    }
    EndPaint(hwnd,&paint);
  }
  static std::string Label(const EiemDirectory::Package& p){return ModLabel(p);}
  static bool EffectToggle(const EiemDirectory::Package& p,const std::string& variable){
    return std::any_of(p.effects.begin(),p.effects.end(),[&](const auto& row){return row.second.variable==variable;});
  }
  bool SliderWithNumber(const char* label,double& value,double low,double high,
                        const char* format,Action action,const std::string& package,const std::string& name){
    ImGui::TextWrapped("%s",label);
    // ImGui asserts outside this range. The numeric input still supports the
    // author's full domain and uses the usual runtime validation.
    constexpr double sliderLimit=std::numeric_limits<double>::max()/2.0;
    const bool canSlide=low>=-sliderLimit&&high<=sliderLimit;
    float inputWidth=-1.f;
    bool changed=false;
    if(canSlide){
      const float width=ImGui::GetContentRegionAvail().x;
      const float numberWidth=ImGui::CalcTextSize("-0.000000").x+2*ImGui::GetStyle().FramePadding.x;
      const float spacing=ImGui::GetStyle().ItemSpacing.x;
      const bool inlineNumber=width>=2*numberWidth+spacing;
      ImGui::SetNextItemWidth(inlineNumber?width-numberWidth-spacing:-1.f);
      changed=ImGui::SliderScalar("##slider",ImGuiDataType_Double,&value,&low,&high,format,ImGuiSliderFlags_NoInput);
      Item(action,package,name);
      if(inlineNumber){ImGui::SameLine();inputWidth=numberWidth;}
    }
    ImGui::SetNextItemWidth(inputWidth);
    const bool typed=ImGui::InputDouble("##number",&value,0,0,"%.9g");
    Item(action,package,name+"##number");
    if(ImGui::IsItemHovered())ImGui::SetTooltip("%s",Localized(u8"直接输入数值","Enter a value"));
    return typed||changed;
  }
  void Parameter(const EiemDirectory::Package& p,const EiemControlProgram::Parameter& d,const std::string& type,const std::string& label){
    double actual=Playback(p.id).effective.at(d.variable);
    double value=d.computed?actual:view->values.at(p.id).at(d.variable);
    ImGui::BeginDisabled(bool(d.computed));bool changed=false;
    if(type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean)){bool b=value!=0;changed=CheckboxWrapped(d.variable.c_str(),label.c_str(),&b);value=b?1:0;}
    else if(type=="number"){ImGui::TextWrapped("%s",label.c_str());ImGui::SetNextItemWidth(-1);changed=ImGui::InputDouble("##value",&value,0,0,"%.6g");}
    else changed=SliderWithNumber(label.c_str(),value,d.softMin,d.softMax,"%.4g",Action::Value,p.id,d.variable);
    if(d.type==EiemControlProgram::Type::Integer)value=std::round(value);
    if(changed)Send(Action::Value,p.id,d.variable,value);
    if(type=="number"||type=="checkbox"||(type.empty()&&d.type==EiemControlProgram::Type::Boolean))Item(Action::Value,p.id,d.variable);
    ImGui::EndDisabled();
    if(ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
      ImGui::BeginTooltip();
      ImGui::PushTextWrapPos(std::clamp(float(width)*0.72f,220.f,440.f));
      ImGui::TextUnformatted(d.variable.c_str());
      ImGui::Text(Localized(u8"设定值: %.6g","Set value: %.6g"),view->values.at(p.id).at(d.variable));
      ImGui::Text(Localized(u8"生效值: %.6g","Effective value: %.6g"),actual);
      if(d.computed)ImGui::TextUnformatted(Localized(u8"由表达式计算（只读）","Computed from an expression (read-only)"));
      else {
        const auto& animation=Playback(p.id).clips;
        for(const auto& clip:p.shapeAnimations)
          if(clip.second.tracks.count(d.variable)&&animation.at(clip.first).playing)
            ImGui::Text(Localized(u8"动画驱动: %s","Animated by: %s"),clip.first.c_str());
      }
      if(!d.description.empty())ImGui::TextWrapped("%s",d.description.c_str());
      ImGui::PopTextWrapPos();
      ImGui::EndTooltip();
    }
    if(d.computed||actual!=view->values.at(p.id).at(d.variable)){
      char effBuf[160];
      std::snprintf(effBuf,sizeof(effBuf),Localized(u8"生效值: %.6g%s","Effective value: %.6g%s"),actual,
        d.computed?Localized(u8"（表达式）"," (expression)"):Localized(u8"（动画）"," (animation)"));
      TextDisabledWrapped(effBuf);
    }
  }
  int StageRuntimeMode(const EiemDirectory::Package& p,const std::string& stageId) const {
    if(auto it=view->stageMode.find(p.id);it!=view->stageMode.end())
      return it->second==1?1:0;
    if(p.program&&!stageId.empty()){
      if(auto st=p.program->stages.find(stageId);st!=p.program->stages.end())
        return st->second.mode==EiemControlProgram::Program::Stage::Mode::Free?1:0;
    }
    return 0;
  }
  bool StageAllowsTransform(const EiemDirectory::Package& p,const std::string& stageId) const {
    const bool isReplace=(StageRuntimeMode(p,stageId)==0);
    if(p.program&&!stageId.empty()){
      if(auto st=p.program->stages.find(stageId);st!=p.program->stages.end())
        return st->second.EffectiveAllowTransform(isReplace);
    }
    return !isReplace;
  }
  void DrawGroupReplaceStatus(const EiemDirectory::Package& p,const std::string& stageId,
                              const std::string& vStageKey,bool playing){
    if(StageRuntimeMode(p,stageId)!=0)return;
    auto waitIt=view->stageWaitingForLead.find({p.id,vStageKey});
    if(waitIt!=view->stageWaitingForLead.end()&&waitIt->second){
      TextColoredWrapped(ImVec4(1.0f,0.78f,0.30f,1.0f),Localized(
          u8"等待主角色入场：当前场景未找到所选主角色，请切换为带 [在场] 标记的角色，或切换至自由模式。",
          "Waiting for lead character: selected main actor is not in the current scene; pick a [Live] actor or switch to Free Mode."));
    }else if(playing&&waitIt!=view->stageWaitingForLead.end()){
      TextColoredWrapped(ImVec4(0.45f,0.92f,0.58f,1.0f),Localized(
          u8"已命中在场主角色（原位替换播放中）",
          "Live lead matched (in-place replace active)"));
    }
  }
  void DrawStageModeSelector(const EiemDirectory::Package& p,const std::string& stageId){
    const int mode=StageRuntimeMode(p,stageId);
    ImGui::PushID(("stage_mode_"+stageId).c_str());
    const char* repLbl=Localized(u8"替换模式（默认）","Replace Mode (Default)");
    const char* freeLbl=Localized(u8"自由模式","Free Mode");
    int nextMode=mode;
    if(ImGui::RadioButton(repLbl,mode==0))nextMode=0;
    Item(Action::StageModeSet,p.id,"replace");
    FlowSameLine(CalcRadioWidth(freeLbl));
    if(ImGui::RadioButton(freeLbl,mode==1))nextMode=1;
    Item(Action::StageModeSet,p.id,"free");
    if(nextMode!=mode)Send(Action::StageModeSet,p.id,stageId,double(nextMode));
    if(mode==0){
      TextDisabledWrapped(Localized(
          u8"替换模式：命中场景中主槽角色后原地替换并跟随移动；主角色不在场景时不播放。",
          "Replace Mode: replaces & follows the live main-slot character; stays idle when the lead is absent."));
      auto waitIt=view->stageWaitingForLead.find({p.id,stageId});
      if(waitIt!=view->stageWaitingForLead.end()&&waitIt->second){
        TextColoredWrapped(ImVec4(1.0f,0.78f,0.30f,1.0f),Localized(
            u8"等待主角色入场：主槽角色未在当前场景中，入场后将自动开始替换播放。",
            "Waiting for lead character: main-slot actor is not in the current scene; playback will start once present."));
      }
    }else{
      TextDisabledWrapped(Localized(
          u8"自由模式：独立生成自由舞台与多组播放，不跟随主角色，可用 3D 拖动/旋转环任意摆放。",
          "Free Mode: spawns independent playback groups without following the main character; move/rotate freely with the 3D gizmo."));
    }
    bool standInCloth=view->stageStandInClothEnabled;
    if(CheckboxWrapped("standin_cloth",Localized(u8"启用替身布料物理（4~7人编舞关闭可提帧）","Enable Stand-In Cloth Physics (disable for 4-7+ actor FPS)"),&standInCloth)){
      savedStandInCloth=standInCloth;hasSavedStandInCloth=true;saveLayoutAt=GetTickCount64()+500;
      Send(Action::StageStandInClothToggle,{},{},standInCloth?1.0:0.0);
    }
    Item(Action::StageStandInClothToggle,{});
    ImGui::PopID();
  }
  bool TimelineHasCamera(const EiemDirectory::Package& p,const std::string& timelineId) const {
    if(!p.program||timelineId.empty()||!p.program->timelines.count(timelineId))return false;
    const auto& def=p.program->timelines.at(timelineId);
    for(const auto& raw:def.clips){
      for(const auto& cand:p.program->PlaybackCandidates(raw)){
        auto it=p.shapeAnimations.find(cand);
        if(it!=p.shapeAnimations.end()&&it->second.HasCamera())return true;
      }
    }
    return false;
  }
  bool TimelineHasAudio(const EiemDirectory::Package& p,const std::string& timelineId) const {
    if(!p.program)return false;
    auto tlIt=p.program->timelines.find(timelineId);
    if(tlIt==p.program->timelines.end())return false;
    for(const auto& raw:tlIt->second.clips){
      for(const auto& cand:p.program->PlaybackCandidates(raw)){
        auto it=p.shapeAnimations.find(cand);
        if(it!=p.shapeAnimations.end()&&it->second.HasAudio())return true;
      }
    }
    return false;
  }
  void DrawStageGroupTransformControls(const EiemDirectory::Package& p,const std::string& stageId,int groupId){
    if(!StageAllowsTransform(p,stageId))return;
    const std::string vStageKey=groupId<=0?stageId:(stageId+"#g"+std::to_string(groupId));
    const std::pair<std::string,std::string> key{p.id,vStageKey};
    StageGroupTransform tf;
    if(auto it=view->stageGroupTransforms.find(key);it!=view->stageGroupTransforms.end())tf=it->second;
    const bool freeActive=(view->stageFreeMoveTarget==key);
    ImGui::PushID("group_tf");
    char hdr[112];
    if(freeActive)
      std::snprintf(hdr,sizeof(hdr),"%s",Localized(u8"位置与朝向 [3D 拖动/旋转环已开启]###tf_hdr","Position & Rotation [3D Drag/Ring ON]###tf_hdr"));
    else
      std::snprintf(hdr,sizeof(hdr),"%s",Localized(u8"微调位置与朝向###tf_hdr","Fine-Tune Position & Rotation###tf_hdr"));
    if(ImGui::TreeNode(hdr)){
      bool wantFree=freeActive;
      if(CheckboxWrapped("free_move",Localized(u8"开启 3D 鼠标拖动与旋转环（自适应地形）","Enable 3D Mouse Drag & Yaw Ring (Terrain Snap)"),&wantFree))
        Send(Action::StageFreeMoveToggle,p.id,vStageKey,wantFree?1.0:0.0);
      Item(Action::StageFreeMoveToggle,p.id,vStageKey);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"像游戏拍照模式一样操作：\n• 鼠标左键拖动角色/圆环内部：在地面自由平移并自动贴合地形高度\n• 鼠标左键拖动脚底圆环：旋转整组朝向\n• 鼠标右键短按或 Esc：退出拖动模式（按住右键可正常转游戏镜头）\n• 键盘备用：方向键/IJKL平移 · U/O旋转 · PgUp/PgDn升降 · Home移至镜头前 · End重置",
            "Photo-Mode style 3D manipulation:\n• Left-drag character / inside ring: move with automatic terrain height snap\n• Left-drag ground ring: rotate group yaw\n• Short right-click or Esc: exit gizmo (hold RMB to orbit camera)\n• Keyboard fallback: Arrows/IJKL move, U/O rotate, PgUp/PgDn height, Home front, End reset"));

      const char* bFwd=Localized(u8"↑前","Fwd");
      const char* bBack=Localized(u8"↓后","Back");
      const char* bLeft=Localized(u8"←左","Left");
      const char* bRight=Localized(u8"→右","Right");
      const char* bFront=Localized(u8"移至镜头前","Snap Front");
      const char* bReset=Localized(u8"重置","Reset");
      if(ImGui::SmallButton(bFwd))Send(Action::StageGroupTransformSet,p.id,vStageKey+"|nudge_fwd",0.25);
      FlowSameLine(CalcButtonWidth(bBack,true));
      if(ImGui::SmallButton(bBack))Send(Action::StageGroupTransformSet,p.id,vStageKey+"|nudge_fwd",-0.25);
      FlowSameLine(CalcButtonWidth(bLeft,true));
      if(ImGui::SmallButton(bLeft))Send(Action::StageGroupTransformSet,p.id,vStageKey+"|nudge_right",-0.25);
      FlowSameLine(CalcButtonWidth(bRight,true));
      if(ImGui::SmallButton(bRight))Send(Action::StageGroupTransformSet,p.id,vStageKey+"|nudge_right",0.25);
      FlowSameLine(CalcButtonWidth(bFront,true));
      if(ImGui::SmallButton(bFront))Send(Action::StageGroupTransformSet,p.id,vStageKey+"|front",2.6);
      FlowSameLine(CalcButtonWidth(bReset,true));
      if(ImGui::SmallButton(bReset))Send(Action::StageGroupTransformSet,p.id,vStageKey+"|reset",0.0);

      double yaw=tf.yawDeg;
      ImGui::PushID("tf_yaw");
      if(SliderWithNumber(Localized(u8"朝向旋转 (°)","Rotation Yaw (°)"),yaw,-180.0,180.0,"%.1f°",
                          Action::StageGroupTransformSet,p.id,vStageKey+"|yaw"))
        Send(Action::StageGroupTransformSet,p.id,vStageKey+"|yaw",yaw);
      ImGui::PopID();

      double dy=tf.dy;
      ImGui::PushID("tf_dy");
      if(SliderWithNumber(Localized(u8"高度偏移 Y (m)","Height Y (m)"),dy,-2.0,5.0,"%.2f m",
                          Action::StageGroupTransformSet,p.id,vStageKey+"|dy"))
        Send(Action::StageGroupTransformSet,p.id,vStageKey+"|dy",dy);
      ImGui::PopID();

      double dx=tf.dx, dz=tf.dz;
      ImGui::PushID("tf_dx");
      if(SliderWithNumber(Localized(u8"水平偏移 X (m)","Offset X (m)"),dx,-15.0,15.0,"%.2f m",
                          Action::StageGroupTransformSet,p.id,vStageKey+"|dx"))
        Send(Action::StageGroupTransformSet,p.id,vStageKey+"|dx",dx);
      ImGui::PopID();
      ImGui::PushID("tf_dz");
      if(SliderWithNumber(Localized(u8"水平偏移 Z (m)","Offset Z (m)"),dz,-15.0,15.0,"%.2f m",
                          Action::StageGroupTransformSet,p.id,vStageKey+"|dz"))
        Send(Action::StageGroupTransformSet,p.id,vStageKey+"|dz",dz);
      ImGui::PopID();

      ImGui::TreePop();
    }
    ImGui::PopID();
  }
  void DrawActorPicker(const EiemDirectory::Package& p,const std::string& slotId,
                       const std::string& label,const std::string& description={},
                       bool isDraft=false,const std::string& draftStageId={}){
    const auto& program=*p.program;
    const auto hashPos=slotId.find('#');
    const std::string baseSlotId=hashPos==std::string::npos?slotId:slotId.substr(0,hashPos);
    const std::pair<std::string,std::string> slotKey=isDraft
        ?std::make_pair(p.id,draftStageId+"|"+baseSlotId)
        :std::make_pair(p.id,slotId);
    const std::pair<std::string,std::string> baseKey{p.id,baseSlotId};
    const auto slotDefIt=program.actorSlots.find(baseSlotId);
    const std::string defaultSrc=slotDefIt!=program.actorSlots.end()?slotDefIt->second.defaultSource:std::string{};
    const bool allowSquad=slotDefIt!=program.actorSlots.end()&&slotDefIt->second.allowSquad;
    const bool allowGame=slotDefIt!=program.actorSlots.end()&&slotDefIt->second.allowGame;
    const auto* namesMap=(view&&view->displayNames)?view->displayNames.get():nullptr;
    std::string currentSrc;
    if(isDraft){
      auto selIt=view->stageDraftSlotSelection.find(slotKey);
      if(selIt!=view->stageDraftSlotSelection.end())currentSrc=selIt->second;
    }else{
      auto selIt=view->stageSlotSelection.find(slotKey);
      currentSrc=selIt!=view->stageSlotSelection.end()?selIt->second:defaultSrc;
    }
    const std::vector<StageActorChoice>* perSlotChoices=nullptr;
    if(!isDraft){
      if(auto cIt=view->stageSlotChoices.find(slotKey);cIt!=view->stageSlotChoices.end()&&!cIt->second.empty()){
        perSlotChoices=&cIt->second;
      }else if(baseKey!=slotKey&&view->stageSlotChoices.count(baseKey)&&!view->stageSlotChoices.at(baseKey).empty()){
        perSlotChoices=&view->stageSlotChoices.at(baseKey);
      }
    }else if(auto cIt=view->stageSlotChoices.find(baseKey);cIt!=view->stageSlotChoices.end()&&!cIt->second.empty()){
      perSlotChoices=&cIt->second;
    }
    const auto* globalSquad=(!perSlotChoices&&allowSquad&&view->globalStageSquadChoices)?view->globalStageSquadChoices.get():nullptr;
    const auto* globalGame=(!perSlotChoices&&allowGame&&view->globalStageGameChoices)?view->globalStageGameChoices.get():nullptr;

    auto findPreview=[&]()->std::string{
      if(currentSrc.empty()){
        return isDraft?std::string(Localized(u8"自动分配（未占用角色）","Auto-pick (unused actor)"))
                      :std::string(Localized(u8"选择干员","Select operator"));
      }
      if(currentSrc=="none"||currentSrc=="hidden")return std::string(Localized(u8"隐藏","Hidden"));
      if(perSlotChoices){
        for(const auto& ch:*perSlotChoices)if(ch.id==currentSrc)return ch.label;
      }else{
        if(globalSquad)for(const auto& ch:*globalSquad)if(ch.id==currentSrc)return ch.label;
        if(globalGame)for(const auto& ch:*globalGame)if(ch.id==currentSrc)return ch.label;
        if(currentSrc.rfind("game:",0)==0)
          return EiemCharacterMods::TargetDisplayLabel(currentSrc.substr(5),english,namesMap);
      }
      return currentSrc;
    };
    std::string preview=findPreview();
    if(!isDraft&&!program.rigProfiles.empty()){
      auto profIt=view->stageSlotProfiles.find(slotKey);
      if(profIt!=view->stageSlotProfiles.end()&&!profIt->second.empty())
        preview+="  ["+profIt->second+"]";
    }
    const Action assignAct=isDraft?Action::StageDraftSlotAssign:Action::StageSlotAssign;
    const std::string assignPrefix=isDraft?(draftStageId+"|"+baseSlotId+"|"):(slotId+"|");
    const std::string pushId=isDraft?("draft_"+draftStageId+"_"+baseSlotId):slotId;
    ImGui::PushID(pushId.c_str());
    ImGui::TextWrapped("%s",label.c_str());
    ImGui::SetNextItemWidth(-1);
    const bool opened=ImGui::BeginCombo("##actor_picker",preview.c_str());
    Item(assignAct,p.id,isDraft?(draftStageId+"|"+baseSlotId):slotId);
    if(opened){
      static std::map<std::pair<std::string,std::string>,std::array<char,96>> pickerFilters;
      auto& filterBuf=pickerFilters[slotKey];
      const size_t approxCount=perSlotChoices?perSlotChoices->size():
          (1+(globalSquad?globalSquad->size():0)+(globalGame?globalGame->size():0));
      if(approxCount>6||allowGame){
        ImGui::SetNextItemWidth(-1);
        ImGui::InputTextWithHint("##actor_filter",
            Localized(u8"搜索中文名或代号 (如 莱万汀 / endminf)...","Search name or operator ID..."),
            filterBuf.data(),filterBuf.size());
      }else{
        filterBuf[0]='\0';
      }
      std::string rawNeedle=filterBuf.data();
      while(!rawNeedle.empty()&&std::isspace(static_cast<unsigned char>(rawNeedle.front())))rawNeedle.erase(rawNeedle.begin());
      while(!rawNeedle.empty()&&std::isspace(static_cast<unsigned char>(rawNeedle.back())))rawNeedle.pop_back();
      std::string needle=rawNeedle;
      std::transform(needle.begin(),needle.end(),needle.begin(),[](unsigned char c){return char(std::tolower(c));});
      bool exactMatch=false;
      auto drawChoice=[&](const std::string& cid,const std::string& clbl){
        if(!needle.empty()){
          std::string hay=clbl+" "+cid;
          std::transform(hay.begin(),hay.end(),hay.begin(),[](unsigned char c){return char(std::tolower(c));});
          if(hay.find(needle)==std::string::npos)return;
          if(cid=="game:"+needle)exactMatch=true;
        }
        ImGui::PushID(cid.empty()?"__auto__":cid.c_str());
        const bool selected=cid==currentSrc;
        if(ImGui::Selectable(clbl.c_str(),selected)&&!selected)
          Send(assignAct,p.id,assignPrefix+cid);
        Item(assignAct,p.id,assignPrefix+cid);
        if(selected)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      };
      if(isDraft)drawChoice("",Localized(u8"自动分配（未占用角色）","Auto-pick (unused actor)"));
      if(perSlotChoices){
        for(const auto& ch:*perSlotChoices)drawChoice(ch.id,ch.label);
      }else{
        drawChoice("none",Localized(u8"隐藏","Hidden"));
        if(globalSquad)for(const auto& ch:*globalSquad)drawChoice(ch.id,ch.label);
        bool sawDefault=false;
        if(globalGame){
          for(const auto& ch:*globalGame){
            if(ch.id==defaultSrc)sawDefault=true;
            drawChoice(ch.id,ch.label);
          }
        }
        if(!sawDefault&&defaultSrc.rfind("game:",0)==0){
          drawChoice(defaultSrc,EiemCharacterMods::TargetDisplayLabel(defaultSrc.substr(5),english,namesMap));
        }
      }
      if(allowGame&&!needle.empty()&&!exactMatch&&needle.size()>=2&&needle.size()<=48&&
         std::all_of(needle.begin(),needle.end(),[](unsigned char c){
           return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';
         })){
        ImGui::Separator();
        const std::string customId="game:"+needle;
        const std::string customLabel=std::string(Localized(u8"按代号加载干员: ","Load operator by ID: "))+needle;
        if(ImGui::Selectable(customLabel.c_str(),false)){
          Send(assignAct,p.id,assignPrefix+customId);
          filterBuf[0]='\0';
        }
        Item(assignAct,p.id,assignPrefix+customId);
      }
      ImGui::EndCombo();
    }
    if(!description.empty()&&TooltipHovered())
      WrappedTooltip(description.c_str());
    ImGui::PopID();
  }
  void DrawDraftSlotPickers(const EiemDirectory::Package& p,const EiemControlProgram::Program::Stage& stage){
    const auto& program=*p.program;
    auto slotRoleLabel=[&](size_t i,const std::string& slotId){
      auto slotIt=program.actorSlots.find(slotId);
      std::string roleLabel=slotIt!=program.actorSlots.end()&&!slotIt->second.label.empty()?
        slotIt->second.label:slotId;
      if(i==0)roleLabel+=Localized(u8"（主角色）"," (Main)");
      return roleLabel;
    };
    if(!stage.slots.empty()){
      DrawActorPicker(p,stage.slots[0],slotRoleLabel(0,stage.slots[0]),{},true,stage.id);
    }
    if(stage.slots.size()<=1)return;
    if(ImGui::SmallButton(Localized(u8"一键填入未占用在场角色","Auto-Fill Unused Live Actors")))
      Send(Action::StageDraftAutoFill,p.id,stage.id);
    Item(Action::StageDraftAutoFill,p.id,stage.id);
    if(TooltipHovered())
      WrappedTooltip(Localized(
          u8"优先挑选尚未在其它播放组起舞的在场干员填入下一组槽位，不会提前生成角色。",
          "Pre-fill the next group's slots with live actors not already dancing in other groups, without spawning yet."));
    const size_t companionCount=stage.slots.size()-1;
    if(stage.slots.size()>3){
      char compHdr[96];
      std::snprintf(compHdr,sizeof(compHdr),
                    Localized(u8"预选伴舞槽位（共 %zu 人）###draft_comp_slots","Pre-select Companions (%zu actors)###draft_comp_slots"),
                    companionCount);
      if(ImGui::TreeNode(compHdr)){
        for(size_t i=1;i<stage.slots.size();++i)
          DrawActorPicker(p,stage.slots[i],slotRoleLabel(i,stage.slots[i]),{},true,stage.id);
        ImGui::TreePop();
      }
    }else{
      for(size_t i=1;i<stage.slots.size();++i)
        DrawActorPicker(p,stage.slots[i],slotRoleLabel(i,stage.slots[i]),{},true,stage.id);
    }
  }
  void DrawGroupAudioControls(const EiemDirectory::Package& p,const std::string& vStageKey,const std::string& tlId,
                              bool sameLineAfter=false){
    if(tlId.empty()||!TimelineHasAudio(p,tlId))return;
    const std::pair<std::string,std::string> gKey{p.id,vStageKey};
    auto audIt=view->stageGroupAudioEnabled.find(gKey);
    bool grpOn=audIt==view->stageGroupAudioEnabled.end()||audIt->second;
    auto pkgAudIt=view->audioEnabled.find(p.id);
    const bool pkgOn=pkgAudIt==view->audioEnabled.end()||pkgAudIt->second;
    const char* audLbl=pkgOn?Localized(u8"本组音轨","Group audio")
                            :Localized(u8"本组音轨（总音轨静音中）","Group audio (mod muted)");
    if(sameLineAfter)FlowSameLine(CalcCheckboxWidth(audLbl));
    if(CheckboxWrapped("grp_aud",audLbl,&grpOn))
      Send(Action::StageGroupAudioToggle,p.id,vStageKey,grpOn?1.0:0.0);
    Item(Action::StageGroupAudioToggle,p.id,vStageKey);
    if(TooltipHovered())
      WrappedTooltip(Localized(
          u8"单独开关此播放组的音轨（不影响主时钟同步）；同动作新建组默认静音以防重音，可随时勾选开启。",
          "Independently toggle this group's audio track without stalling clock sync; duplicate-action groups start muted to prevent echo."));
    auto volIt=view->stageGroupAudioVolume.find(gKey);
    double grpVol=(volIt==view->stageGroupAudioVolume.end()?1.0:volIt->second)*100.0;
    ImGui::PushID("grp_aud_vol");
    if(SliderWithNumber(Localized(u8"本组音量","Group Volume"),grpVol,0.0,200.0,"%.0f%%",
                        Action::StageGroupAudioVolume,p.id,vStageKey))
      Send(Action::StageGroupAudioVolume,p.id,vStageKey,grpVol/100.0);
    ImGui::PopID();
  }
  void DrawGroupSlotPickers(const EiemDirectory::Package& p,const EiemControlProgram::Program::Stage& stage,
                            int groupId,bool anchorHint){
    const auto& program=*p.program;
    const bool isPrimary=(groupId<=0);
    auto slotRoleLabel=[&](size_t i,const std::string& slotId){
      auto slotIt=program.actorSlots.find(slotId);
      std::string roleLabel=slotIt!=program.actorSlots.end()&&!slotIt->second.label.empty()?
        slotIt->second.label:slotId;
      if(i==0)roleLabel+=anchorHint?Localized(u8"（主角色 / 舞台原点）"," (Main / Stage Anchor)")
                                   :Localized(u8"（主角色）"," (Main)");
      return roleLabel;
    };
    if(!stage.slots.empty()){
      const auto& s0=stage.slots[0];
      const std::string v0=isPrimary?s0:(s0+"#g"+std::to_string(groupId));
      DrawActorPicker(p,v0,slotRoleLabel(0,s0));
    }
    if(stage.slots.size()<=1)return;
    const std::string autoFillArg=stage.id+"|"+std::to_string(groupId);
    if(ImGui::SmallButton(Localized(u8"一键填入在场角色","Auto-Fill Live Actors")))
      Send(Action::StageGroupAutoFill,p.id,autoFillArg);
    Item(Action::StageGroupAutoFill,p.id,autoFillArg);
    if(TooltipHovered())
      WrappedTooltip(Localized(
          u8"保持主角色不变，自动使用当前场景在场干员/小队成员填满其余伴舞槽位（避免重复选人）。",
          "Keep the lead actor and automatically fill all companion slots with distinct live actors from the current scene."));
    const size_t companionCount=stage.slots.size()-1;
    if(stage.slots.size()>3){
      char compHdr[96];
      std::snprintf(compHdr,sizeof(compHdr),
                    Localized(u8"伴舞槽位（共 %zu 人）###comp_slots","Companion Slots (%zu actors)###comp_slots"),
                    companionCount);
      if(ImGui::TreeNode(compHdr)){
        for(size_t i=1;i<stage.slots.size();++i){
          const auto& slotId=stage.slots[i];
          const std::string vSlot=isPrimary?slotId:(slotId+"#g"+std::to_string(groupId));
          DrawActorPicker(p,vSlot,slotRoleLabel(i,slotId));
        }
        ImGui::TreePop();
      }
    }else{
      for(size_t i=1;i<stage.slots.size();++i){
        const auto& slotId=stage.slots[i];
        const std::string vSlot=isPrimary?slotId:(slotId+"#g"+std::to_string(groupId));
        DrawActorPicker(p,vSlot,slotRoleLabel(i,slotId));
      }
    }
  }
  void DrawAudioMixControls(const char* comboId,const char* distId){
    const char* mixModes[]={
      Localized(u8"全部混音（多舞台同响）","Mix All"),
      Localized(u8"3D 距离衰减（推荐多舞台）","3D Distance Attenuation"),
      Localized(u8"仅独奏最新播放","Solo Latest Active")
    };
    int curMode=std::clamp(view->stageAudioMixMode,0,2);
    ImGui::TextWrapped("%s",Localized(u8"多舞台音频策略","Multi-Stage Audio"));
    ImGui::SetNextItemWidth(-1);
    if(ImGui::Combo(comboId,&curMode,mixModes,3)){
      savedAudioMixMode=curMode;hasSavedAudioMixMode=true;saveLayoutAt=GetTickCount64()+500;
      Send(Action::AudioMixMode,{},{},double(curMode));
    }
    if(curMode==1){
      double maxDist=view->stageAudioMaxDist;
      ImGui::PushID(distId);
      if(SliderWithNumber(Localized(u8"听觉衰减半径 (m)","Audio Falloff Radius (m)"),maxDist,5.0,60.0,"%.0f m",Action::AudioMaxDist,{},{})){
        savedAudioMaxDist=maxDist;hasSavedAudioMaxDist=true;saveLayoutAt=GetTickCount64()+500;
        Send(Action::AudioMaxDist,{},{},maxDist);
      }
      ImGui::PopID();
    }
  }
  struct ActionEntry {
    const EiemDirectory::Package* pkg=nullptr;
    bool isTimeline=false;
    std::string itemId;
    std::string stageId;
    std::string label;
    bool playing=false;
    bool paused=false;
  };
  mutable const Snapshot* cachedActionsSnap=nullptr;
  mutable const EiemCharacterMods::Group* cachedActionsGroup=nullptr;
  mutable const EiemDirectory::Package* cachedActionsFallback=nullptr;
  mutable std::vector<ActionEntry> cachedActionEntries;
  const std::vector<ActionEntry>& CollectActionEntries(const EiemDirectory::Package& fallbackPkg) const {
    if(view&&cachedActionsSnap==view.get()&&cachedActionsGroup==activeActionsGroup&&cachedActionsFallback==&fallbackPkg)
      return cachedActionEntries;
    cachedActionsSnap=view.get();
    cachedActionsGroup=activeActionsGroup;
    cachedActionsFallback=&fallbackPkg;
    cachedActionEntries.clear();
    std::vector<const EiemDirectory::Package*> sources;
    if(activeActionsGroup&&view&&view->graph){
      for(const auto& member:activeActionsGroup->members){
        const auto& pkg=view->graph->at(member.package);
        if(!pkg.shapeAnimations.empty()||(pkg.program&&!pkg.program->timelines.empty()))
          sources.push_back(&pkg);
      }
    }else if(!fallbackPkg.shapeAnimations.empty()||(fallbackPkg.program&&!fallbackPkg.program->timelines.empty())){
      sources.push_back(&fallbackPkg);
    }
    const bool multiPkg=sources.size()>1;
    auto& entries=cachedActionEntries;
    for(const auto* pkg:sources){
      std::set<std::string> owned;
      const bool hasTimelines=pkg->program&&!pkg->program->timelines.empty();
      const std::string modLabel=Label(*pkg);
      if(hasTimelines){
        for(const auto& [tlId,def]:pkg->program->timelines){
          for(const auto& raw:def.clips)
            for(const auto& cand:pkg->program->PlaybackCandidates(raw))owned.insert(cand);
          for(const auto& [slotId,raw]:def.slotClips)
            for(const auto& cand:pkg->program->PlaybackCandidates(raw))owned.insert(cand);
        }
        const auto& timelines=Playback(pkg->id).timelines;
        for(const auto& [tlId,def]:pkg->program->timelines){
          std::string stageId=(!def.stage.empty()&&pkg->program->stages.count(def.stage))?def.stage:std::string{};
          auto live=timelines.find(tlId);
          bool playing=live!=timelines.end();
          bool paused=playing&&live->second.paused;
          if(!playing&&!stageId.empty()){
            if(auto egIt=view->stageExtraGroups.find({pkg->id,stageId});egIt!=view->stageExtraGroups.end()){
              for(int g:egIt->second){
                auto gtIt=view->stageGroupTimeline.find({pkg->id,stageId+"#g"+std::to_string(g)});
                if(gtIt!=view->stageGroupTimeline.end()&&gtIt->second==tlId){playing=true;break;}
              }
            }
          }
          const std::string base=!def.label.empty()?def.label:tlId.substr(8);
          std::string full=(multiPkg&&modLabel!=base)?(modLabel+" · "+base):base;
          if(!stageId.empty()){
            const size_t nSlots=pkg->program->stages.at(stageId).slots.size();
            if(nSlots>1){
              char badge[32];
              std::snprintf(badge,sizeof(badge),english?" [%zuP]":u8" [%zu人]",nSlots);
              full+=badge;
            }
          }
          entries.push_back({pkg,true,tlId,std::move(stageId),std::move(full),playing,paused});
        }
      }
      for(const auto& [clipId,clip]:pkg->shapeAnimations){
        if(owned.count(clipId))continue;
        bool playing=view->boundAnimations.count({pkg->id,clipId})!=0;
        bool paused=false;
        if(!playing&&!clip.DrivesGameRig()&&clip.faceTracks.empty()){
          const auto& clips=Playback(pkg->id).clips;
          if(auto cIt=clips.find(clipId);cIt!=clips.end()){
            playing=cIt->second.playing;paused=cIt->second.paused;
          }
        }
        const std::string base=clip.key.vk?clip.label+"  ["+EiemFormatKeyChord(clip.key)+"]":clip.label;
        const std::string full=(multiPkg&&modLabel!=clip.label)?(modLabel+" · "+base):base;
        entries.push_back({pkg,false,clipId,{},full,playing,paused});
      }
    }
    return entries;
  }
  bool ResolveActiveAction(const EiemDirectory::Package& fallbackPkg,
                           const std::vector<ActionEntry>*& entriesOut,ActionEntry& chosen){
    const auto& entries=CollectActionEntries(fallbackPkg);
    entriesOut=&entries;
    if(entries.empty())return false;
    auto it=std::find_if(entries.begin(),entries.end(),[&](const ActionEntry& e){
      return e.pkg->id==selectedActionPackage&&e.itemId==selectedActionItem;
    });
    if(it==entries.end()&&!selectedActionPackage.empty()){
      it=std::find_if(entries.begin(),entries.end(),[&](const ActionEntry& e){
        return e.pkg->id==selectedActionPackage;
      });
    }
    if(it==entries.end()){
      it=std::find_if(entries.begin(),entries.end(),[](const ActionEntry& e){return e.playing;});
    }
    if(it==entries.end()){
      for(auto cand=entries.begin();cand!=entries.end();++cand){
        if(cand->isTimeline){
          auto sIt=view->timelineSelection.find(cand->pkg->id);
          if(sIt!=view->timelineSelection.end()&&sIt->second==cand->itemId){it=cand;break;}
        }else{
          auto sIt=view->animationSelection.find(cand->pkg->id);
          if(sIt!=view->animationSelection.end()&&sIt->second==cand->itemId){it=cand;break;}
        }
      }
    }
    if(it==entries.end())it=entries.begin();
    chosen=*it;
    selectedActionPackage=chosen.pkg->id;
    selectedActionItem=chosen.itemId;
    return true;
  }
  void DrawStandaloneClipControls(const EiemDirectory::Package& p,const std::string& clipId){
    auto current=p.shapeAnimations.find(clipId);
    if(current==p.shapeAnimations.end())return;
    const auto& clip=current->second;
    const auto& playback=Playback(p.id).clips.at(clip.id);
    ImGui::PushID(clip.id.c_str());
    if(clip.DrivesGameRig()||!clip.faceTracks.empty()){
      if(view->boundAnimations.count({p.id,clip.id}))ImGui::TextWrapped("%s",Localized(u8"已接管游戏动作","Driving the game animation"));
      else if(playback.playing)TextDisabledWrapped(Localized(u8"已启用，等待目标或由另一动作接管","Enabled. Waiting for a target or another animation is active."));
    }
    if(clip.gameClock){
      const auto action=playback.playing?Action::AnimationStop:Action::AnimationPlay;
      if(ImGui::Button(playback.playing?Localized(u8"停用","Disable"):Localized(u8"启用","Enable")))Send(action,p.id,clip.id);
      Item(action,p.id,clip.id);
    }else{
      const auto action=!playback.playing||playback.paused?Action::AnimationPlay:Action::AnimationPause;
      const auto label=playback.paused?Localized(u8"继续","Resume"):playback.playing?Localized(u8"暂停","Pause"):Localized(u8"播放","Play");
      if(ImGui::Button(label))Send(action,p.id,clip.id);
      Item(action,p.id,clip.id);
      const char* stopLbl=Localized(u8"停止","Stop");
      FlowSameLine(CalcButtonWidth(stopLbl));
      if(ImGui::Button(stopLbl))Send(Action::AnimationStop,p.id,clip.id);
      Item(Action::AnimationStop,p.id,clip.id);
      const auto& timeline=Playback(p.id).selectedTimeline;
      const bool shared=timeline.has_value();
      const double duration=shared?timeline->duration:clip.duration;
      double time=shared?timeline->seconds:playback.time;
      char timelineLabel[96];
      const auto format=shared?Localized(u8"共享时间轴（总长 %.6g 秒）","Shared timeline (%.6g s total)"):
                               Localized(u8"时间轴（总长 %.6g 秒）","Timeline (%.6g s total)");
      std::snprintf(timelineLabel,sizeof(timelineLabel),format,duration);
      ImGui::PushID("timeline");
      if(SliderWithNumber(timelineLabel,time,0,duration,"%.2f s",Action::AnimationSeek,p.id,clip.id))
        Send(Action::AnimationSeek,p.id,clip.id,time);
      ImGui::PopID();
      const std::string speedVar=shared?timeline->speedVariable:clip.speedVariable;
      if(!speedVar.empty()&&view->values.at(p.id).count(speedVar)){
        double speed=view->values.at(p.id).at(speedVar),low=.1,high=4;
        if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,low,high,"%.2fx",Action::AnimationSpeed,p.id,clip.id)&&std::isfinite(speed)&&speed>0)
          Send(Action::AnimationSpeed,p.id,clip.id,speed);
        if(ImGui::Button(Localized(u8"恢复作者默认","Restore author defaults")))Send(Action::AnimationReset,p.id,clip.id);
        Item(Action::AnimationReset,p.id,clip.id);
      }
    }
    ImGui::PopID();
  }
  void DrawFreeStageWorkspace(const EiemDirectory::Package& p,const std::string& stageId,
                              const std::string& preferredTl,bool showProfile,bool showSpeed,
                              bool showCamera=true,bool showAudio=true,bool showMix=true){
    if(!p.program||stageId.empty()||!p.program->stages.count(stageId))return;
    const auto& program=*p.program;
    const auto& stage=program.stages.at(stageId);

    std::vector<std::string> stageTimelines;
    bool anyAudio=false;
    for(const auto& [tid,tdef]:program.timelines){
      if(tdef.stage==stageId){
        stageTimelines.push_back(tid);
        if(TimelineHasAudio(p,tid))anyAudio=true;
      }
    }
    if(stageTimelines.empty())return;

    std::string createTl=preferredTl;
    if(std::find(stageTimelines.begin(),stageTimelines.end(),createTl)==stageTimelines.end())
      createTl=stageTimelines.front();

    // Detect active primary group (Group 0) and active extra groups (#g1..#g4).
    std::string activePrimaryTl;
    const EiemControlPanel::Snapshot::Timeline* primaryLive=nullptr;
    const auto& timelines=Playback(p.id).timelines;
    for(const auto& tid:stageTimelines){
      if(auto it=timelines.find(tid);it!=timelines.end()){
        activePrimaryTl=tid;
        primaryLive=&it->second;
        break;
      }
    }
    std::vector<int> extraGroups;
    if(auto eIt=view->stageExtraGroups.find({p.id,stageId});eIt!=view->stageExtraGroups.end())
      extraGroups=eIt->second;

    const size_t activeGroupCount=(primaryLive?1u:0u)+extraGroups.size();
    const bool unlimitedGroups=stage.maxGroups==0;
    const bool canCreate=unlimitedGroups||activeGroupCount<size_t(stage.maxGroups);

    ImGui::PushID(stageId.c_str());
    // Creator bar: pick action (when >1) + pre-creation cast picker + prominent "+ 新建播放组" button
    if(stageTimelines.size()>1){
      const auto& def=program.timelines.at(createTl);
      const std::string preview=!def.label.empty()?def.label:createTl.substr(8);
      ImGui::TextWrapped("%s",Localized(u8"新建组动作","New Group Action"));
      ImGui::SetNextItemWidth(-1);
      if(ImGui::BeginCombo("##create_tl",preview.c_str())){
        if(stageTimelines.size()>6){
          ImGui::SetNextItemWidth(-1);
          ImGui::InputTextWithHint("##create_tl_filter",Localized(u8"搜索动作名称...","Search actions..."),
                                   stageTimelineFilter,sizeof(stageTimelineFilter));
        }else stageTimelineFilter[0]='\0';
        for(const auto& tid:stageTimelines){
          const auto& td=program.timelines.at(tid);
          const std::string lbl=!td.label.empty()?td.label:tid.substr(8);
          if(stageTimelineFilter[0]&&!ContainsInsensitive(lbl,stageTimelineFilter))continue;
          if(ImGui::Selectable(lbl.c_str(),tid==createTl))
            Send(Action::AnimationSelect,p.id,tid);
        }
        ImGui::EndCombo();
      }
    }
    if(canCreate&&!stage.slots.empty()){
      if(!primaryLive){
        const ImGuiTreeNodeFlags flags=(activeGroupCount==0)?ImGuiTreeNodeFlags_DefaultOpen:0;
        const char* hdr=(activeGroupCount==0)
            ?Localized(u8"初始角色配置（创建前预选，自动记忆）###pre_cast",
                       "Initial Cast (pick before creating, saved)###pre_cast")
            :Localized(u8"新建组角色预选（主组配置，自动记忆）###pre_cast",
                       "Pre-select Cast (Primary Group, saved)###pre_cast");
        if(ImGui::TreeNodeEx(hdr,flags)){
          DrawGroupSlotPickers(p,stage,0,true);
          ImGui::TreePop();
        }
      }else{
        size_t draftedCount=0;
        for(const auto& sId:stage.slots){
          if(auto dIt=view->stageDraftSlotSelection.find({p.id,stageId+"|"+sId});
             dIt!=view->stageDraftSlotSelection.end()&&!dIt->second.empty())
            ++draftedCount;
        }
        char draftHdr[128];
        if(draftedCount>0){
          std::snprintf(draftHdr,sizeof(draftHdr),
                        Localized(u8"下一组角色预选（已自选 %zu 槽）###next_cast",
                                  "Next Group Cast Pre-select (%zu custom)###next_cast"),
                        draftedCount);
        }else{
          std::snprintf(draftHdr,sizeof(draftHdr),"%s",
                        Localized(u8"下一组角色预选（创建前可选，留空自动分配）###next_cast",
                                  "Next Group Cast Pre-select (optional)###next_cast"));
        }
        if(ImGui::TreeNode(draftHdr)){
          DrawDraftSlotPickers(p,stage);
          ImGui::TreePop();
        }
      }
    }
    ImGui::BeginDisabled(!canCreate);
    const std::string createArg=stageId+"|"+createTl;
    char createBtnBuf[128];
    if(activeGroupCount>0&&!unlimitedGroups){
      std::snprintf(createBtnBuf,sizeof(createBtnBuf),
                    Localized(u8"+ 新建播放组（%zu/%u）","+ New Playback Group (%zu/%u)"),
                    activeGroupCount,stage.maxGroups);
    }else{
      std::snprintf(createBtnBuf,sizeof(createBtnBuf),"%s",
                    Localized(u8"+ 新建播放组（立即播放）","+ New Playback Group (Play Now)"));
    }
    if(ImGui::Button(createBtnBuf,{-1,0}))
      Send(Action::StagePlaybackGroupCreate,p.id,createArg);
    Item(Action::StagePlaybackGroupCreate,p.id,createArg);
    ImGui::EndDisabled();
    if(TooltipHovered(ImGuiHoveredFlags_AllowWhenDisabled)){
      if(unlimitedGroups){
        WrappedTooltip(Localized(
            u8"按上方预选角色新建一个独立播放组并立即开始播放（当前舞台不限并发组数）；\n点击组卡片上的「移除播放组」即停止播放并彻底清理该组角色。",
            "Create a new independent playback group using the pre-selected cast above (unlimited concurrent groups).\nClick 'Remove Group' on any card to stop playback and cleanly despawn its actors."));
      }else{
        char tipBuf[256];
        std::snprintf(tipBuf,sizeof(tipBuf),Localized(
            u8"按上方预选角色新建一个独立播放组并立即开始播放（当前舞台最多同时运行 %u 组）；\n点击组卡片上的「移除播放组」即停止播放并彻底清理该组角色。",
            "Create a new independent playback group using the pre-selected cast above (up to %u concurrent groups).\nClick 'Remove Group' on any card to stop playback and cleanly despawn its actors."),
            stage.maxGroups);
        WrappedTooltip(tipBuf);
      }
    }

    if(showMix&&anyAudio){
      DrawAudioMixControls("##free_mix_mode","stage_audio_dist");
    }

    if(activeGroupCount==0){
      ImGui::Spacing();
      TextDisabledWrapped(Localized(
          u8"暂无运行中的播放组。可在上方选好角色后点击「+ 新建播放组」开始播放；移除播放组即停止并清理角色。",
          "No active playback groups. Pick your cast above and click '+ New Playback Group' to start; removing a group stops and clears its actors."));
      ImGui::PopID();
      return;
    }

    size_t displayOrdinal=0;
    auto drawGroupCard=[&](int groupId,const std::string& tlId,const EiemControlPanel::Snapshot::Timeline* liveClk){
      ++displayOrdinal;
      const bool isPrimary=(groupId<=0);
      const std::string vStageKey=isPrimary?stageId:(stageId+"#g"+std::to_string(groupId));
      const std::pair<std::string,std::string> stageKey{p.id,vStageKey};
      const bool gizmoOn=(view->stageFreeMoveTarget==stageKey);
      std::string tlLabel=tlId;
      if(!tlId.empty()&&program.timelines.count(tlId)){
        const auto& d=program.timelines.at(tlId);
        tlLabel=!d.label.empty()?d.label:tlId.substr(8);
      }else if(!isPrimary&&tlId.empty()){
        tlLabel=Localized(u8"跟随主组同步","Synced with Primary");
      }

      ImGui::PushID(groupId);
      ImGui::Separator();
      char titleBuf[160];
      std::snprintf(titleBuf,sizeof(titleBuf),Localized(u8"播放组 #%zu · %s","Playback Group #%zu · %s"),
                    displayOrdinal,tlLabel.c_str());
      const char* removeLbl=Localized(u8"移除播放组","Remove Group");
      ImGui::TextWrapped("%s",titleBuf);
      FlowSameLine(CalcButtonWidth(removeLbl,true));
      ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.68f,0.22f,0.22f,0.88f));
      ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.82f,0.28f,0.28f,1.0f));
      ImGui::PushStyleColor(ImGuiCol_ButtonActive,ImVec4(0.55f,0.16f,0.16f,1.0f));
      const std::string removeArg=stageId+"|"+std::to_string(groupId);
      if(ImGui::SmallButton(removeLbl))
        Send(Action::StagePlaybackGroupRemove,p.id,removeArg);
      Item(Action::StagePlaybackGroupRemove,p.id,removeArg);
      ImGui::PopStyleColor(3);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"停止此播放组并立即清理其生成的所有角色、镜头与音轨。",
            "Stop this playback group and cleanly remove all of its spawned actors, camera and audio."));
      DrawGroupReplaceStatus(p,stageId,vStageKey,liveClk!=nullptr);

      // Row 1: Pause/Resume + Photo-Mode 3D Drag & Yaw Ring toggle!
      const bool paused=liveClk&&liveClk->paused;
      bool hasPrevBtn=false;
      if(isPrimary){
        const auto act=paused?Action::AnimationPlay:Action::AnimationPause;
        if(ImGui::SmallButton(paused?Localized(u8"继续","Resume"):Localized(u8"暂停","Pause")))
          Send(act,p.id,tlId);
        Item(act,p.id,tlId);
        hasPrevBtn=true;
      }else if(liveClk){
        if(ImGui::SmallButton(paused?Localized(u8"继续","Resume"):Localized(u8"暂停","Pause")))
          Send(Action::StageGroupPauseToggle,p.id,vStageKey);
        Item(Action::StageGroupPauseToggle,p.id,vStageKey);
        hasPrevBtn=true;
      }
      const bool allowTransform=StageAllowsTransform(p,stageId);
      if(allowTransform){
        if(stage.gizmo){
          const char* gizmoLbl=gizmoOn
              ?Localized(u8"退出拖动/旋转环","Exit Drag/Ring")
              :Localized(u8"拖动与旋转环","Drag & Rotate Ring");
          if(hasPrevBtn)FlowSameLine(CalcButtonWidth(gizmoLbl,true));
          if(gizmoOn){
            ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.18f,0.58f,0.82f,0.95f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.24f,0.68f,0.94f,1.0f));
          }
          if(ImGui::SmallButton(gizmoLbl))
            Send(Action::StageFreeMoveToggle,p.id,vStageKey,gizmoOn?0.0:1.0);
          Item(Action::StageFreeMoveToggle,p.id,vStageKey);
          if(gizmoOn)ImGui::PopStyleColor(2);
          if(TooltipHovered())
            WrappedTooltip(Localized(
                u8"在游戏画面中直接用鼠标拖动角色平移（自动贴合地形），拖动脚底发光圆环旋转朝向；短按右键或 Esc 退出（按住右键可正常转视角）。",
                "Drag the actor in-world with the mouse (auto terrain-adaptive height), drag the ground ring to rotate yaw; short right-click or Esc to exit (hold RMB to orbit camera)."));
          hasPrevBtn=true;
        }
        const char* snapLbl=Localized(u8"移至镜头前","Snap Front");
        if(hasPrevBtn)FlowSameLine(CalcButtonWidth(snapLbl,true));
        if(ImGui::SmallButton(snapLbl))
          Send(Action::StageGroupTransformSet,p.id,vStageKey+"|front",2.6);
        const char* resetLbl=Localized(u8"重置位置","Reset Pos");
        FlowSameLine(CalcButtonWidth(resetLbl,true));
        if(ImGui::SmallButton(resetLbl))
          Send(Action::StageGroupTransformSet,p.id,vStageKey+"|reset",0.0);

        if(gizmoOn){
          TextColoredWrapped(ImVec4(0.42f,0.86f,1.0f,1.0f),Localized(
              u8"拖动模式中：左键拖角色平移（自动贴地）· 左键拖地环旋转 · 短按右键/Esc退出",
              "Gizmo active: LMB drag actor (terrain snap) · LMB drag ring to rotate · Short RMB/Esc exit"));
        }
      }

      // Profile badge
      if(showProfile&&!program.rigProfiles.empty()){
        std::string badge;
        for(const auto& slotId:stage.slots){
          const std::string vSlot=isPrimary?slotId:(slotId+"#g"+std::to_string(groupId));
          const auto slotDefIt=program.actorSlots.find(slotId);
          const std::string slotLabel=slotDefIt!=program.actorSlots.end()?slotDefIt->second.label:slotId;
          auto spIt=view->stageSlotProfiles.find({p.id,vSlot});
          const std::string prof=(spIt!=view->stageSlotProfiles.end()&&!spIt->second.empty())?
            spIt->second:std::string(Localized(u8"默认","Default"));
          if(!badge.empty())badge+=" | ";
          badge+=slotLabel+":"+prof;
        }
        if(!badge.empty()){
          std::string wrappedBadge="["+badge+"]";
          TextDisabledWrapped(wrappedBadge.c_str());
        }
      }

      // Action switcher if multiple timelines exist on this stage
      if(stageTimelines.size()>1){
        ImGui::TextWrapped("%s",Localized(u8"切换动作","Switch Action"));
        ImGui::SetNextItemWidth(-1);
        if(ImGui::BeginCombo("##grp_tl",tlLabel.c_str())){
          if(stageTimelines.size()>6){
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##grp_tl_filter",Localized(u8"搜索动作名称...","Search actions..."),
                                     stageTimelineFilter,sizeof(stageTimelineFilter));
          }else stageTimelineFilter[0]='\0';
          for(const auto& tid:stageTimelines){
            const auto& d=program.timelines.at(tid);
            const std::string lbl=!d.label.empty()?d.label:tid.substr(8);
            if(stageTimelineFilter[0]&&!ContainsInsensitive(lbl,stageTimelineFilter))continue;
            if(ImGui::Selectable(lbl.c_str(),tid==tlId)&&tid!=tlId){
              if(isPrimary)Send(Action::AnimationPlay,p.id,tid);
              else Send(Action::StageGroupTimelineSelect,p.id,vStageKey+"|"+tid);
            }
          }
          ImGui::EndCombo();
        }
      }

      // Group options: Camera (primary only) + per-group independent Audio (every active group!)
      bool hasPrevChk=false;
      if(isPrimary&&showCamera&&TimelineHasCamera(p,tlId)){
        auto camIt=view->cameraEnabled.find(p.id);
        bool camOn=camIt==view->cameraEnabled.end()||camIt->second;
        const char* camLbl=Localized(u8"舞台镜头","Stage camera");
        if(CheckboxWrapped("free_cam",camLbl,&camOn))
          Send(Action::CameraToggle,p.id,{},camOn?1.0:0.0);
        Item(Action::CameraToggle,p.id);
        hasPrevChk=true;
      }
      if(!tlId.empty()&&TimelineHasAudio(p,tlId)){
        DrawGroupAudioControls(p,vStageKey,tlId,hasPrevChk);
      }
      (void)showAudio;

      // Progress scrubber
      if(liveClk&&liveClk->duration>0.0){
        double t=liveClk->seconds;
        char progLbl[96];
        std::snprintf(progLbl,sizeof(progLbl),Localized(u8"进度（%.6g 秒）","Progress (%.6g s)"),liveClk->duration);
        ImGui::PushID("grp_seek");
        if(isPrimary){
          if(SliderWithNumber(progLbl,t,0.0,liveClk->duration,"%.2f s",Action::AnimationSeek,p.id,tlId))
            Send(Action::AnimationSeek,p.id,tlId,t);
        }else{
          if(SliderWithNumber(progLbl,t,0.0,liveClk->duration,"%.2f s",Action::StageGroupSeek,p.id,vStageKey))
            Send(Action::StageGroupSeek,p.id,vStageKey,t);
        }
        ImGui::PopID();
      }
      if(isPrimary&&showSpeed&&liveClk&&!liveClk->speedVariable.empty()){
        auto pkgVals=view->values.find(p.id);
        if(pkgVals!=view->values.end()&&pkgVals->second.count(liveClk->speedVariable)){
          double speed=pkgVals->second.at(liveClk->speedVariable);
          ImGui::PushID("grp_speed");
          if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,.1,4.0,"%.2fx",Action::AnimationSpeed,p.id,tlId)&&
             std::isfinite(speed)&&speed>0)
            Send(Action::AnimationSpeed,p.id,tlId,speed);
          ImGui::PopID();
        }
      }

      // Role cast pickers for this playback group (lead always shown, 4+ companions collapsible + auto-fill)
      DrawGroupSlotPickers(p,stage,groupId,false);

      DrawStageGroupTransformControls(p,stageId,groupId);
      ImGui::PopID();
    };

    if(primaryLive)drawGroupCard(0,activePrimaryTl,primaryLive);
    for(int g:extraGroups){
      const std::string vStageKey=stageId+"#g"+std::to_string(g);
      std::string gTl;
      if(auto tIt=view->stageGroupTimeline.find({p.id,vStageKey});tIt!=view->stageGroupTimeline.end())
        gTl=tIt->second;
      const EiemControlPanel::Snapshot::Timeline* gClk=nullptr;
      if(auto cIt=GroupClocks().find({p.id,vStageKey});cIt!=GroupClocks().end())
        gClk=&cIt->second;
      else if(gTl.empty()&&primaryLive)
        gClk=primaryLive;
      drawGroupCard(g,gTl,gClk);
    }
    ImGui::PopID();
  }
  void DrawStageCast(const EiemDirectory::Package& p,const std::string& stageId,bool includePrimary=true){
    if(!p.program||stageId.empty()||!p.program->stages.count(stageId))return;
    const auto& program=*p.program;
    const auto& stage=program.stages.at(stageId);
    const auto extraIt=view->stageExtraGroups.find({p.id,stageId});
    const bool hasExtra=extraIt!=view->stageExtraGroups.end()&&!extraIt->second.empty();
    ImGui::PushID(stageId.c_str());
    if(includePrimary){
      ImGui::Separator();
      ImGui::TextWrapped("%s",hasExtra
          ?Localized(u8"演出组 #1（主舞台）","Stage Group #1 (Primary)")
          :Localized(u8"演出角色配置（可随时切换干员）","Stage Cast (switch operators anytime)"));
      if(hasExtra){
        std::string primaryTl;
        const auto& timelines=Playback(p.id).timelines;
        for(const auto& [tid,tdef]:program.timelines){
          if(tdef.stage==stageId&&timelines.count(tid)){primaryTl=tid;break;}
        }
        if(!primaryTl.empty()&&TimelineHasAudio(p,primaryTl))
          DrawGroupAudioControls(p,stageId,primaryTl,false);
      }
      DrawGroupSlotPickers(p,stage,0,true);
      DrawStageGroupTransformControls(p,stageId,0);
    }
    if(hasExtra){
      for(size_t idx=0;idx<extraIt->second.size();++idx){
        const int g=extraIt->second[idx];
        const std::string vStageKey=stageId+"#g"+std::to_string(g);
        ImGui::PushID(g);
        ImGui::Separator();
        char hdr[64];
        std::snprintf(hdr,sizeof(hdr),Localized(u8"演出组 #%zu","Stage Group #%zu"),idx+2);
        const char* remLbl=Localized(u8"移除该组","Remove group");
        ImGui::TextWrapped("%s",hdr);
        FlowSameLine(CalcButtonWidth(remLbl,true));
        const std::string removeArg=stageId+"|"+std::to_string(g);
        if(ImGui::SmallButton(remLbl))
          Send(Action::StageGroupRemove,p.id,removeArg);
        Item(Action::StageGroupRemove,p.id,removeArg);
        DrawGroupReplaceStatus(p,stageId,vStageKey,true);
        std::string curTl;
        if(auto tIt=view->stageGroupTimeline.find({p.id,vStageKey});tIt!=view->stageGroupTimeline.end())
          curTl=tIt->second;
        std::vector<std::pair<std::string,const EiemControlProgram::Program::Timeline*>> stageTimelines;
        for(const auto& [tid,tdef]:program.timelines){
          if(tdef.stage==stageId)stageTimelines.emplace_back(tid,&tdef);
        }
        if(stageTimelines.size()>1){
          std::string tlPreview=curTl.empty()?std::string(Localized(u8"跟随主组同步","Sync with Primary Group")):curTl;
          if(!curTl.empty()&&program.timelines.count(curTl)){
            const auto& d=program.timelines.at(curTl);
            tlPreview=!d.label.empty()?d.label:curTl.substr(8);
          }
          ImGui::TextWrapped("%s",Localized(u8"本组动作","Group Action"));
          ImGui::SetNextItemWidth(-1);
          if(ImGui::BeginCombo("##grp_tl",tlPreview.c_str())){
            if(stageTimelines.size()>6){
              ImGui::SetNextItemWidth(-1);
              ImGui::InputTextWithHint("##cast_tl_filter",Localized(u8"搜索动作名称...","Search actions..."),
                                       stageTimelineFilter,sizeof(stageTimelineFilter));
            }else stageTimelineFilter[0]='\0';
            if(ImGui::Selectable(Localized(u8"跟随主组同步","Sync with Primary Group"),curTl.empty()))
              Send(Action::StageGroupTimelineSelect,p.id,vStageKey+"|");
            for(const auto& [tid,tdefPtr]:stageTimelines){
              const std::string tLabel=!tdefPtr->label.empty()?tdefPtr->label:tid.substr(8);
              if(stageTimelineFilter[0]&&!ContainsInsensitive(tLabel,stageTimelineFilter))continue;
              if(ImGui::Selectable(tLabel.c_str(),curTl==tid))
                Send(Action::StageGroupTimelineSelect,p.id,vStageKey+"|"+tid);
            }
            ImGui::EndCombo();
          }
        }
        if(!curTl.empty()&&TimelineHasAudio(p,curTl))
          DrawGroupAudioControls(p,vStageKey,curTl,false);
        DrawGroupSlotPickers(p,stage,g,false);
        DrawStageGroupTransformControls(p,stageId,g);
        ImGui::PopID();
      }
    }
    const bool unlimitedGroups=stage.maxGroups==0;
    const size_t maxExtra=stage.maxGroups>1?size_t(stage.maxGroups-1):0;
    const size_t extraCount=hasExtra?extraIt->second.size():0;
    const bool canAddExtra=unlimitedGroups||(extraCount<maxExtra);
    if(unlimitedGroups||maxExtra>0){
      ImGui::Spacing();
      if(canAddExtra&&!stage.slots.empty()){
        if(ImGui::TreeNode(Localized(u8"下一组角色预选（添加前可选，留空自动分配）###cast_next","Next Group Cast Pre-select (optional)###cast_next"))){
          DrawDraftSlotPickers(p,stage);
          ImGui::TreePop();
        }
      }
      ImGui::BeginDisabled(!canAddExtra);
      if(ImGui::Button(Localized(u8"+ 添加一组主角色（多组同跳）","+ Add main actor group"),{-1,0}))
        Send(Action::StageGroupAdd,p.id,stageId);
      Item(Action::StageGroupAdd,p.id,stageId);
      ImGui::EndDisabled();
      if(TooltipHovered(ImGuiHoveredFlags_AllowWhenDisabled))
        WrappedTooltip(Localized(
            u8"让多组主角色同时播放同一支动画：主角色在场时直接在其位置起舞，否则在主舞台旁自动排开（共享同一份内存样本）。",
            "Play the same animation on multiple main-actor groups simultaneously (anchors to each live main character or spaces side-by-side)."));
    }
    ImGui::PopID();
  }
  void DrawTimelineBar(const EiemDirectory::Package& p,const std::string& timelineId,
                       const std::string& heading,bool showProfile,bool showSpeed,
                       const std::string& stageId={},
                       bool showCamera=true,bool showAudio=true,bool showMix=true,bool showFollow=true){
    const auto& program=*p.program;
    if(!heading.empty())ImGui::TextWrapped("%s",heading.c_str());
    if(showProfile&&!program.rigProfiles.empty()){
      if(!stageId.empty()&&program.stages.count(stageId)){
        const auto& stage=program.stages.at(stageId);
        std::string badge;
        for(const auto& slotId:stage.slots){
          const auto slotDefIt=program.actorSlots.find(slotId);
          const std::string slotLabel=slotDefIt!=program.actorSlots.end()?slotDefIt->second.label:slotId;
          auto spIt=view->stageSlotProfiles.find({p.id,slotId});
          const std::string prof=(spIt!=view->stageSlotProfiles.end()&&!spIt->second.empty())?
            spIt->second:std::string(Localized(u8"默认","Default"));
          if(!badge.empty())badge+=" | ";
          badge+=slotLabel+":"+prof;
        }
        if(!badge.empty()){
          std::string wrappedBadge="["+badge+"]";
          TextDisabledWrapped(wrappedBadge.c_str());
        }
      }else{
        auto prof=view->activeProfiles.find(p.id);
        const std::string profileName=(prof!=view->activeProfiles.end()&&!prof->second.empty())?
          prof->second:std::string(Localized(u8"默认","Default"));
        char profBuf[128];
        std::snprintf(profBuf,sizeof(profBuf),Localized(u8"[体型: %s]","[Profile: %s]"),profileName.c_str());
        TextDisabledWrapped(profBuf);
      }
    }
    if(timelineId.empty()||!program.timelines.count(timelineId)){
      TextDisabledWrapped(Localized(u8"未选择动作组","No action group selected"));
      return;
    }
    const auto& def=program.timelines.at(timelineId);
    const EiemControlPanel::Snapshot::Timeline* live=nullptr;
    const auto& timelines=Playback(p.id).timelines;
    if(auto found=timelines.find(timelineId);found!=timelines.end())live=&found->second;
    const bool playing=live!=nullptr;
    const bool paused=playing&&live->paused;
    const auto primaryAction=!playing||paused?Action::AnimationPlay:Action::AnimationPause;
    const char* primaryLabel=paused?Localized(u8"继续","Resume"):playing?Localized(u8"暂停","Pause"):Localized(u8"播放","Play");
    if(ImGui::Button(primaryLabel))Send(primaryAction,p.id,timelineId);
    Item(primaryAction,p.id,timelineId);
    const char* stopLbl=Localized(u8"停止","Stop");
    FlowSameLine(CalcButtonWidth(stopLbl));
    ImGui::BeginDisabled(!playing);
    if(ImGui::Button(stopLbl))Send(Action::AnimationStop,p.id,timelineId);
    Item(Action::AnimationStop,p.id,timelineId);
    ImGui::EndDisabled();
    if(!stageId.empty()&&program.stages.count(stageId)&&program.stages.at(stageId).gizmo&&playing&&StageAllowsTransform(p,stageId)){
      const std::pair<std::string,std::string> stageKey{p.id,stageId};
      const bool gizmoOn=(view->stageFreeMoveTarget==stageKey);
      const char* gizmoLbl=gizmoOn
          ?Localized(u8"退出拖动/旋转环","Exit Drag/Ring")
          :Localized(u8"拖动与旋转环","Drag & Rotate Ring");
      FlowSameLine(CalcButtonWidth(gizmoLbl));
      if(gizmoOn){
        ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.18f,0.58f,0.82f,0.95f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.24f,0.68f,0.94f,1.0f));
      }
      if(ImGui::Button(gizmoLbl))
        Send(Action::StageFreeMoveToggle,p.id,stageId,gizmoOn?0.0:1.0);
      Item(Action::StageFreeMoveToggle,p.id,stageId);
      if(gizmoOn)ImGui::PopStyleColor(2);
    }
    if(showCamera&&TimelineHasCamera(p,timelineId)){
      const char* camLbl=Localized(u8"启用舞台镜头","Use stage camera");
      FlowSameLine(CalcCheckboxWidth(camLbl));
      auto camIt=view->cameraEnabled.find(p.id);
      bool camOn=camIt==view->cameraEnabled.end()||camIt->second;
      if(CheckboxWrapped("bar_cam",camLbl,&camOn))
        Send(Action::CameraToggle,p.id,{},camOn?1.0:0.0);
      Item(Action::CameraToggle,p.id);
    }
    const bool hasAudio=TimelineHasAudio(p,timelineId);
    bool hasRowChk=false;
    if(showAudio&&hasAudio){
      const char* audLbl=Localized(u8"启用音轨","Enable audio");
      auto audIt=view->audioEnabled.find(p.id);
      bool audOn=audIt==view->audioEnabled.end()||audIt->second;
      if(CheckboxWrapped("bar_aud",audLbl,&audOn))
        Send(Action::AudioToggle,p.id,{},audOn?1.0:0.0);
      Item(Action::AudioToggle,p.id);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"关闭后仅静音该动作音轨，不影响动作与主时钟同步播放。",
            "Mutes this action's audio track without pausing animation clock sync."));
      hasRowChk=true;
    }
    if(showFollow&&!stageId.empty()&&StageRuntimeMode(p,stageId)==0){
      const char* folLbl=Localized(u8"跟随主角色移动","Follow main actor");
      if(hasRowChk)FlowSameLine(CalcCheckboxWidth(folLbl));
      auto folIt=view->followMainActor.find(p.id);
      bool folOn=folIt==view->followMainActor.end()||folIt->second;
      if(CheckboxWrapped("bar_fol",folLbl,&folOn))
        Send(Action::StageFollowToggle,p.id,{},folOn?1.0:0.0);
      Item(Action::StageFollowToggle,p.id);
      if(TooltipHovered())
        WrappedTooltip(Localized(
            u8"开启后整套舞台动作会实时跟随主角色根骨移动与转向，可一边走动一边播放舞蹈。",
            "Continuously anchor stage choreography to the live main character's root position and heading while moving."));
    }
    if(hasAudio){
      if(showAudio){
        auto volIt=view->audioVolume.find(p.id);
        double vol=(volIt==view->audioVolume.end()?1.0:volIt->second)*100.0;
        ImGui::PushID("bar_audio_vol");
        if(SliderWithNumber(Localized(u8"音轨音量","Track Volume"),vol,0.0,200.0,"%.0f%%",Action::AudioVolume,p.id,timelineId))
          Send(Action::AudioVolume,p.id,{},vol/100.0);
        ImGui::PopID();
      }
      if(showMix){
        DrawAudioMixControls("##bar_mix_mode","bar_audio_dist");
      }
    }
    double duration=live?live->duration:0.0;
    std::string speedVar=live?live->speedVariable:std::string{};
    if(!live){
      const std::string activeProfile=view->activeProfiles.count(p.id)?view->activeProfiles.at(p.id):std::string{};
      for(const auto& rawMember:def.clips){
        const auto resolved=program.ResolvePlaybackId(rawMember,activeProfile);
        if(resolved.empty())continue;
        auto clipIt=p.shapeAnimations.find(resolved);
        if(clipIt==p.shapeAnimations.end())continue;
        duration=(std::max)(duration,clipIt->second.duration);
        if(speedVar.empty()&&!clipIt->second.speedVariable.empty())speedVar=clipIt->second.speedVariable;
      }
    }
    double time=live?live->seconds:0.0;
    if(duration>0.0){
      char timelineLabel[128];
      std::snprintf(timelineLabel,sizeof(timelineLabel),
                    Localized(u8"进度（总长 %.6g 秒）","Progress (%.6g s total)"),duration);
      ImGui::PushID("bar_seek");
      if(SliderWithNumber(timelineLabel,time,0.0,duration,"%.2f s",Action::AnimationSeek,p.id,timelineId))
        Send(Action::AnimationSeek,p.id,timelineId,time);
      ImGui::PopID();
    }
    if(showSpeed&&!speedVar.empty()){
      auto pkgVals=view->values.find(p.id);
      if(pkgVals!=view->values.end()&&pkgVals->second.count(speedVar)){
        double speed=pkgVals->second.at(speedVar);
        ImGui::PushID("bar_speed");
        if(SliderWithNumber(Localized(u8"速度倍率","Playback speed"),speed,.1,4.0,"%.2fx",Action::AnimationSpeed,p.id,timelineId)&&
           std::isfinite(speed)&&speed>0)
          Send(Action::AnimationSpeed,p.id,timelineId,speed);
        if(ImGui::Button(Localized(u8"恢复默认速度","Reset speed")))Send(Action::AnimationReset,p.id,timelineId);
        Item(Action::AnimationReset,p.id,timelineId);
        ImGui::PopID();
      }
    }
  }
  bool ProgramNode(const EiemDirectory::Package& p,const std::string& id){
    const auto& program=*p.program;const auto& u=program.ui.at(id);const auto& values=Playback(p.id).effective;
    if(hiddenShapes->count(u.variable))return false;
    bool disabled=false;try{if(u.visible&&!u.visible->Evaluate(values))return false;disabled=u.enabled&&!u.enabled->Evaluate(values);}catch(const std::exception& e){ImGui::TextWrapped("%s: %s",id.c_str(),e.what());return false;}
    ImGui::PushID(id.c_str());ImGui::BeginDisabled(disabled);
    auto children=[&](){auto f=program.children.find(id);if(f==program.children.end()||f->second.empty())return;
      const float minColWidth=std::max(110.f,fontSize*6.5f);
      const bool useTable=u.type=="row"&&f->second.size()>1&&ImGui::GetContentRegionAvail().x>=minColWidth*float(f->second.size());
      if(useTable){if(ImGui::BeginTable("##row",int(f->second.size()),ImGuiTableFlags_SizingStretchSame)){for(const auto& child:f->second){ImGui::TableNextColumn();ProgramNode(p,child);}ImGui::EndTable();}}
      else for(const auto& child:f->second)ProgramNode(p,child);};
    if(u.type=="group"){if(ImGui::CollapsingHeader(u.label.c_str(),u.expanded?ImGuiTreeNodeFlags_DefaultOpen:0))children();}
    else if(u.type=="row")children();
    else if(u.type=="tabs"){if(ImGui::BeginTabBar("##tabs",ImGuiTabBarFlags_FittingPolicyScroll)){children();ImGui::EndTabBar();}}
    else if(u.type=="tab"){if(ImGui::BeginTabItem(u.label.c_str())){children();ImGui::EndTabItem();}}
    else if(u.type=="button"){if(ImGui::Button(u.label.c_str()))Send(Action::InvokeAction,p.id,u.action);Item(Action::InvokeAction,p.id,u.action);}
    else if(u.type=="dropdown"){
      const auto& param=program.parameters.at(u.variable);
      const int current=int(std::llround(view->values.at(p.id).at(u.variable)));
      const char* preview=(current>=0&&size_t(current)<u.options.size())?u.options[size_t(current)].c_str():"";
      if(!u.label.empty())ImGui::TextWrapped("%s",u.label.c_str());
      ImGui::SetNextItemWidth(-1);
      const bool opened=ImGui::BeginCombo("##dropdown",preview);
      Item(Action::Value,p.id,u.variable);
      if(opened){
        for(size_t i=0;i<u.options.size();++i){
          ImGui::PushID(int(i));
          const bool selected=int(i)==current;
          if(ImGui::Selectable(u.options[i].c_str(),selected)&&!selected)
            Send(Action::Value,p.id,u.variable,double(i));
          if(selected)ImGui::SetItemDefaultFocus();
          ImGui::PopID();
        }
        ImGui::EndCombo();
      }
      if(!u.description.empty()&&TooltipHovered())
        WrappedTooltip(u.description.c_str());
      (void)param;
    }
    else if(u.type=="actor_picker"){
      DrawActorPicker(p,u.slot,u.label,u.description);
    }
    else if(u.type=="action_selector"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(!ResolveActiveAction(p,entriesPtr,cur)){
        TextDisabledWrapped(Localized(u8"暂无已启用的动作 Mod","No enabled action Mods"));
      }else{
        const auto& entries=*entriesPtr;
        const std::string heading=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"动作选择","Action"));
        if(entries.size()>1){
          char hdrBuf[128];
          std::snprintf(hdrBuf,sizeof(hdrBuf),english?"%s (%zu)":u8"%s（共 %zu 个）",heading.c_str(),entries.size());
          ImGui::TextUnformatted(hdrBuf);
        }else{
          ImGui::TextUnformatted(heading.c_str());
        }
        ImGui::SetNextItemWidth(-1);
        std::string preview=cur.label;
        if(cur.playing)preview+=cur.paused?Localized(u8"（已暂停）"," (paused)"):Localized(u8"（播放中）"," (playing)");
        const bool opened=ImGui::BeginCombo("##ActionSelector",preview.c_str());
        Item(Action::AnimationSelect,cur.pkg->id);
        if(opened){
          if(entries.size()>6){
            ImGui::SetNextItemWidth(-1);
            ImGui::InputTextWithHint("##action_filter",
                Localized(u8"搜索动作名称、Mod 或人数 (如 桃源 / 3人)...","Search action, mod, or slot count..."),
                actionSelectorFilter,sizeof(actionSelectorFilter));
          }else{
            actionSelectorFilter[0]='\0';
          }
          for(size_t i=0;i<entries.size();++i){
            const auto& e=entries[i];
            if(actionSelectorFilter[0]&&!ContainsInsensitive(e.label,actionSelectorFilter)&&
               !ContainsInsensitive(e.pkg->id,actionSelectorFilter))
              continue;
            ImGui::PushID(int(i));
            std::string lbl=e.label;
            if(e.playing)lbl+=e.paused?Localized(u8"（已暂停）"," (paused)"):Localized(u8"（播放中）"," (playing)");
            const bool isSel=(e.pkg->id==cur.pkg->id&&e.itemId==cur.itemId);
            if(ImGui::Selectable(lbl.c_str(),isSel)){
              selectedActionPackage=e.pkg->id;
              selectedActionItem=e.itemId;
              Send(Action::AnimationSelect,e.pkg->id,e.itemId);
            }
            Item(Action::AnimationSelect,e.pkg->id,e.itemId);
            if(isSel)ImGui::SetItemDefaultFocus();
            ImGui::PopID();
          }
          ImGui::EndCombo();
        }
        if(!u.description.empty()&&TooltipHovered())
          WrappedTooltip(u.description.c_str());
      }
    }
    else if(u.type=="stage_mode_picker"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&!cur.stageId.empty()){
        DrawStageModeSelector(*cur.pkg,cur.stageId);
      }
    }
    else if(u.type=="stage_groups"){
      if(!u.timeline.empty()||!u.stage.empty()){
        std::string targetTimeline=u.timeline;
        if(targetTimeline.empty()&&!u.stage.empty()){
          for(const auto& [tlId,tlState]:Playback(p.id).timelines){
            auto defIt=program.timelines.find(tlId);
            if(defIt!=program.timelines.end()&&defIt->second.stage==u.stage){targetTimeline=tlId;break;}
          }
          if(targetTimeline.empty()){
            for(const auto& [tlId,def]:program.timelines){
              if(def.stage==u.stage){targetTimeline=tlId;break;}
            }
          }
        }
        const bool hasStage=!u.stage.empty()&&program.stages.count(u.stage)!=0;
        if(hasStage&&StageRuntimeMode(p,u.stage)==1){
          DrawFreeStageWorkspace(p,u.stage,targetTimeline,u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix);
        }else{
          DrawTimelineBar(p,targetTimeline,{},u.showProfile,u.showSpeed,u.stage,u.showCamera,u.showAudio,u.showMix,u.showFollow);
          if(hasStage)DrawStageCast(p,u.stage,true);
        }
      }else{
        const std::vector<ActionEntry>* entriesPtr=nullptr;
        ActionEntry cur;
        if(ResolveActiveAction(p,entriesPtr,cur)){
          ImGui::PushID(cur.pkg->id.c_str());
          ImGui::PushID(cur.itemId.c_str());
          if(cur.isTimeline){
            const bool hasStage=!cur.stageId.empty()&&cur.pkg->program&&cur.pkg->program->stages.count(cur.stageId)!=0;
            if(hasStage&&StageRuntimeMode(*cur.pkg,cur.stageId)==1){
              DrawFreeStageWorkspace(*cur.pkg,cur.stageId,cur.itemId,u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix);
            }else{
              DrawTimelineBar(*cur.pkg,cur.itemId,{},u.showProfile,u.showSpeed,cur.stageId,u.showCamera,u.showAudio,u.showMix,u.showFollow);
              if(hasStage)DrawStageCast(*cur.pkg,cur.stageId,true);
            }
          }else{
            DrawStandaloneClipControls(*cur.pkg,cur.itemId);
          }
          ImGui::PopID();
          ImGui::PopID();
        }
      }
    }
    else if(u.type=="stage_camera_toggle"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&TimelineHasCamera(*cur.pkg,cur.itemId)){
        auto camIt=view->cameraEnabled.find(cur.pkg->id);
        bool camOn=camIt==view->cameraEnabled.end()||camIt->second;
        const std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"启用舞台镜头","Use stage camera"));
        if(CheckboxWrapped("stg_cam",lbl.c_str(),&camOn))
          Send(Action::CameraToggle,cur.pkg->id,{},camOn?1.0:0.0);
        Item(Action::CameraToggle,cur.pkg->id);
        if(!u.description.empty()&&TooltipHovered())
          WrappedTooltip(u.description.c_str());
      }
    }
    else if(u.type=="stage_follow_toggle"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&!cur.stageId.empty()&&StageRuntimeMode(*cur.pkg,cur.stageId)==0){
        auto folIt=view->followMainActor.find(cur.pkg->id);
        bool folOn=folIt==view->followMainActor.end()||folIt->second;
        const std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"跟随主角色移动","Follow main actor"));
        if(CheckboxWrapped("stg_fol",lbl.c_str(),&folOn))
          Send(Action::StageFollowToggle,cur.pkg->id,{},folOn?1.0:0.0);
        Item(Action::StageFollowToggle,cur.pkg->id);
        if(TooltipHovered())
          WrappedTooltip(!u.description.empty()?u.description.c_str():Localized(
              u8"开启后整套舞台动作会实时跟随主角色根骨移动与转向，可一边走动一边播放舞蹈。",
              "Continuously anchor stage choreography to the live main character's root position and heading while moving."));
      }
    }
    else if(u.type=="stage_audio_controls"){
      const std::vector<ActionEntry>* entriesPtr=nullptr;
      ActionEntry cur;
      if(ResolveActiveAction(p,entriesPtr,cur)&&cur.isTimeline&&TimelineHasAudio(*cur.pkg,cur.itemId)){
        auto audIt=view->audioEnabled.find(cur.pkg->id);
        bool audOn=audIt==view->audioEnabled.end()||audIt->second;
        const std::string lbl=(u.label!=u.id&&!u.label.empty())?u.label:std::string(Localized(u8"启用动作音轨","Enable audio track"));
        if(CheckboxWrapped("stg_aud",lbl.c_str(),&audOn))
          Send(Action::AudioToggle,cur.pkg->id,{},audOn?1.0:0.0);
        Item(Action::AudioToggle,cur.pkg->id);
        if(TooltipHovered())
          WrappedTooltip(Localized(
              u8"本动作 Mod 的总音轨开关；各播放组卡片内也可单独静音与调节各自音量。",
              "Master audio toggle for this action Mod; individual playback group cards also provide per-group mute and volume controls."));
        auto volIt=view->audioVolume.find(cur.pkg->id);
        double vol=(volIt==view->audioVolume.end()?1.0:volIt->second)*100.0;
        ImGui::PushID("stg_audio_vol");
        if(SliderWithNumber(Localized(u8"音轨音量","Track Volume"),vol,0.0,200.0,"%.0f%%",Action::AudioVolume,cur.pkg->id,cur.itemId))
          Send(Action::AudioVolume,cur.pkg->id,{},vol/100.0);
        ImGui::PopID();
      }
    }
    else if(u.type=="stage_audio_mix"){
      const auto& entries=CollectActionEntries(p);
      const bool anyAudio=std::any_of(entries.begin(),entries.end(),[&](const ActionEntry& e){
        return e.isTimeline&&TimelineHasAudio(*e.pkg,e.itemId);
      });
      if(anyAudio)DrawAudioMixControls("##stg_mix_mode","stg_audio_dist");
    }
    else if(u.type=="timeline_bar"){
      std::string targetTimeline=u.timeline;
      if(targetTimeline.empty()&&!u.stage.empty()){
        for(const auto& [tlId,tlState]:Playback(p.id).timelines){
          auto defIt=program.timelines.find(tlId);
          if(defIt!=program.timelines.end()&&defIt->second.stage==u.stage){targetTimeline=tlId;break;}
        }
        if(targetTimeline.empty()){
          for(const auto& [tlId,def]:program.timelines){
            if(def.stage==u.stage){targetTimeline=tlId;break;}
          }
        }
      }
      if(targetTimeline.empty()){
        const auto& state=Playback(p.id);
        if(state.selectedTimeline)targetTimeline=state.selectedTimeline->id;
        else if(!state.timelines.empty())targetTimeline=state.timelines.begin()->first;
        else if(program.timelines.size()==1)targetTimeline=program.timelines.begin()->first;
      }
      std::string heading=u.label;
      if(heading==u.id&&!targetTimeline.empty()&&program.timelines.count(targetTimeline)){
        const auto& def=program.timelines.at(targetTimeline);
        heading=!def.label.empty()?def.label:targetTimeline.substr(8);
      }
      const bool hasStage=!u.stage.empty()&&program.stages.count(u.stage)!=0;
      if(hasStage)DrawStageModeSelector(p,u.stage);
      if(hasStage&&StageRuntimeMode(p,u.stage)==1){
        DrawFreeStageWorkspace(p,u.stage,targetTimeline,u.showProfile,u.showSpeed,u.showCamera,u.showAudio,u.showMix);
      }else{
        DrawTimelineBar(p,targetTimeline,heading,u.showProfile,u.showSpeed,u.stage,u.showCamera,u.showAudio,u.showMix,u.showFollow);
        if(!u.description.empty()&&TooltipHovered())
          WrappedTooltip(u.description.c_str());
        if(hasStage){
          bool hasExplicitPickers=false;
          for(const auto& [uiId,uiNode]:program.ui){
            if(uiNode.type=="actor_picker"){hasExplicitPickers=true;break;}
          }
          DrawStageCast(p,u.stage,!hasExplicitPickers);
        }
      }
    }
    else if(u.type=="text"){if(u.variable.empty())ImGui::TextWrapped("%s",u.label.c_str());else ImGui::TextWrapped("%s: %.6g",u.label.c_str(),values.at(u.variable));}
    else Parameter(p,program.parameters.at(u.variable),u.type,u.label);
    ImGui::EndDisabled();ImGui::PopID();return true;
  }
  void ProgramParameters(const EiemDirectory::Package& p){
    if(const auto& error=Playback(p.id).error;!error.empty())ImGui::TextWrapped("%s",error.c_str());
    try{const auto& program=*p.program;
      auto root=program.children.find("");
      if(root!=program.children.end())for(const auto& id:root->second){
        if(program.ui.at(id).scope=="actions")continue;
        ProgramNode(p,id);
      }
      for(const auto& row:program.parameters){const auto& parameter=row.second;
        if(hiddenShapes->count(row.first)||!parameter.exposed||program.placedParameters.count(row.first))continue;
        ImGui::PushID(row.first.c_str());Parameter(p,parameter,parameter.uiType,parameter.label);ImGui::PopID();}
    }catch(const std::exception& e){ImGui::TextWrapped(Localized(u8"UI 表达式错误: %s","UI expression error: %s"),e.what());}
  }
  void CustomSettings(const EiemDirectory::Package& p) {
    const bool expanded=ImGui::CollapsingHeader(Localized(u8"作者窗口###author-window","Author window###author-window"));
    Item(Action::BrowseCharacter,p.id,"author-window");
    if(!expanded)return;
    bool enabled=view->customGuiEnabled.at(p.id);
    if(CheckboxWrapped("allow_gui",Localized(u8"允许作者窗口","Allow author window"),&enabled))Send(Action::GuiEnabled,p.id,{},enabled?1:0);
    Item(Action::GuiEnabled,p.id);
    bool opened=store.GuiSession(p.id)!=0;
    const char* toggleLbl=opened?Localized(u8"关闭作者窗口","Close author window"):Localized(u8"打开作者窗口","Open author window");
    FlowSameLine(CalcButtonWidth(toggleLbl));
    ImGui::BeginDisabled(!enabled||!p.customGui.error.empty()||!p.loadError.empty());
    if(ImGui::Button(toggleLbl)&&
       !store.ToggleGui(*view,p.id))customErrors[p.id].clear();
    Item(Action::BrowseCharacter,p.id,"toggle-author-window");
    ImGui::EndDisabled();
    if(p.customGui.key.vk)TextDisabledWrapped(EiemFormatKeyChord(p.customGui.key).c_str());
    if(!p.customGui.error.empty())ImGui::TextWrapped("%s",p.customGui.error.c_str());
    if(auto failure=customErrors.find(p.id);failure!=customErrors.end())
      ImGui::TextWrapped("%s",failure->second.empty()?Localized(u8"作者面板打开数量已达上限","Too many author panels are open."):failure->second.c_str());
    if(auto editor=custom.find(p.id);editor!=custom.end()&&GetTickCount64()<editor->second.queueNoticeUntil)
      ImGui::TextWrapped("%s",QueueFullMessage());
    if(!p.program)if(const auto& error=Playback(p.id).error;!error.empty())
      ImGui::TextWrapped("%s",error.c_str());
  }
  void DrawCustom(const std::map<std::string,uint64_t>& open) {
    if(!view||!view->graph||open.empty())return;
    for(const auto& p:*view->graph)if(open.count(p.id)) {
      if(!view->customGuiEnabled.count(p.id)||!view->customGuiEnabled.at(p.id)||
         !p.customGui.error.empty()||!p.loadError.empty()){store.CloseGui(p.id);continue;}
      auto [item,created]=custom.try_emplace(p.id,p.id,customState,open.at(p.id));
      auto& editor=item->second;
      if(created)editor.script.LoadFile((p.root/"mod.ini").u8string(),p.customGui.script);
      EiemLuaUi::ImageLoader images=[&](const char* path,ImVec2 sampleSize){
        return customImages.Load(device.Get(),editor.session,p.root,path,sampleSize);
      };
      EiemVariables writes;
      const auto& state=Playback(p.id);
      if(editor.script.Draw(state.effective,writes,p.defaults,&images,state.clips,p.program.get())) {
        customErrors.erase(p.id);
        auto requests=editor.script.TakeRequests();
        if(!requests.empty()&&!store.Submit({view->revision,editor.session,Action::GuiRequests,p.id,{},0,std::move(requests)}))
          QueueFull(editor.queueNoticeUntil,"customGui=",p.id);
      } else {
        customErrors[p.id]=editor.script.error;
        store.Report("customGui="+p.id+" reason="+editor.script.error);
        store.CloseGui(p.id);
      }
      if(editor.script.closeRequested)store.CloseGui(p.id);
    }
  }
  void Keys(const EiemDirectory::Package& p,std::pair<std::string,std::string>& nextHold) {
    if(HasKeys(p)){
      bool active=view->keySwitchEnabled.at(p.id);
      if(CheckboxWrapped("mod_keys",Localized(u8"响应此 Mod 的快捷键","Enable shortcuts for this Mod"),&active))Send(Action::Keyboard,p.id,{},active?1:0);
      Item(Action::Keyboard,p.id);
    }
    if(p.program){
      if(const auto& error=Playback(p.id).error;!error.empty())ImGui::TextWrapped("%s",error.c_str());
      auto button=[&](const std::string& id,const std::string& label){
        ImGui::PushID(id.c_str());
        if(ImGui::Button(label.c_str()))Send(Action::InvokeAction,p.id,id);
        Item(Action::InvokeAction,p.id,id);
        ImGui::PopID();
      };
      std::set<std::string> offered;
      for(const auto& event:p.program->events){
        const auto& action=p.program->actions.at(event.action);
        const auto label="["+EiemFormatKeyChord(event.key)+"] "+action.label;
        if(action.exposed&&event.trigger!="hold"&&offered.insert(event.action).second)button(event.action,label);
        else ImGui::TextWrapped("%s",label.c_str());
      }
      if(p.program->ui.empty())for(const auto& [id,action]:p.program->actions)
        if(action.exposed&&!offered.count(id))button(id,action.label);
    }
    for(const auto& [id,clip]:p.shapeAnimations)
      if(clip.key.vk)ImGui::TextWrapped("[%s] %s",EiemFormatKeyChord(clip.key).c_str(),clip.label.c_str());
      for(const auto& b:p.bindings){
        ImGui::PushID(b.id.c_str());auto control=p.controls.find(b.variable);
        const auto& name=!b.label.empty()?b.label:(control==p.controls.end()?b.id:control->second.label);
        std::ostringstream label;label<<'['<<EiemFormatKeyChord(b.key)<<"]  "<<name;
        if(b.type=="hold")label<<Localized(u8"  按住 -> ","  Hold -> ")<<b.values.front();label<<"    "<<view->values.at(p.id).at(b.variable);
        const float btnH=std::max(28.f,ImGui::GetFrameHeight()+6.f);
        bool clicked=ImGui::Button(label.str().c_str(),{-1,btnH});
        Item(b.type=="hold"?Action::Hold:Action::Invoke,p.id,name);
        if(b.type=="hold"){if(ImGui::IsItemActive()&&ImGui::IsMouseDown(ImGuiMouseButton_Left))nextHold={p.id,b.id};}
        else if(clicked)Send(Action::Invoke,p.id,b.id);
        ImGui::PopID();
      }
  }
  void Parameters(const EiemDirectory::Package& p) {
    if(!p.customGui.script.empty())CustomSettings(p);
    if(p.program)ProgramParameters(p);
      for(const auto& row:p.controls){
        if(p.program&&p.program->parameters.count(row.first))continue;
        if(p.materialTracks.count(row.first)||hiddenShapes->count(row.first)||EffectToggle(p,row.first))continue;
        ImGui::PushID(row.first.c_str());double value=view->values.at(p.id).at(row.first);const auto& c=row.second;
        if(c.minimum==c.maximum)ImGui::TextWrapped("%s = %.3f",c.label.c_str(),value);
        else if(SliderWithNumber(c.label.c_str(),value,c.minimum,c.maximum,"%.3f",Action::Value,p.id,row.first))
          Send(Action::Value,p.id,row.first,value);
        ImGui::PopID();
      }
  }
  void Animations(const EiemDirectory::Package& p) {
    // Collect clips that belong internally to any [Timeline...] (including [Variant...] candidates)
    // so the action-group dropdown shows clean Action Groups instead of dumping raw body variants,
    // camera tracks, or audio tracks!
    std::set<std::string> timelineOwnedClips;
    const bool hasTimelines=p.program&&!p.program->timelines.empty();
    if(hasTimelines){
      for(const auto& [tlId,def]:p.program->timelines){
        for(const auto& raw:def.clips){
          for(const auto& cand:p.program->PlaybackCandidates(raw))timelineOwnedClips.insert(cand);
        }
        for(const auto& [slotId,raw]:def.slotClips){
          for(const auto& cand:p.program->PlaybackCandidates(raw))timelineOwnedClips.insert(cand);
        }
      }
    }

    // Determine currently selected Timeline (action group) if this Mod declares timelines.
    std::string selectedTl;
    if(hasTimelines){
      if(const auto& timelines=Playback(p.id).timelines;!timelines.empty())
        selectedTl=timelines.begin()->first;
      if(selectedTl.empty()){
        if(auto selIt=view->timelineSelection.find(p.id);
           selIt!=view->timelineSelection.end()&&p.program->timelines.count(selIt->second))
          selectedTl=selIt->second;
      }
      if(selectedTl.empty())selectedTl=p.program->timelines.begin()->first;
    }

    auto current=p.shapeAnimations.find(view->animationSelection.at(p.id));
    if(current!=p.shapeAnimations.end()&&timelineOwnedClips.count(current->first))current=p.shapeAnimations.end();
    if(!hasTimelines&&current==p.shapeAnimations.end()&&p.shapeAnimations.size()==1)current=p.shapeAnimations.begin();

    std::string previewStr;
    if(!selectedTl.empty()&&current==p.shapeAnimations.end()){
      const auto& def=p.program->timelines.at(selectedTl);
      previewStr=!def.label.empty()?def.label:selectedTl.substr(8);
    }else if(current!=p.shapeAnimations.end()){
      previewStr=current->second.label;
    }else{
      previewStr=Localized(u8"选择动作组","Select an action group");
    }

    ImGui::TextUnformatted(Localized(u8"动作组","Action Group"));
    ImGui::SetNextItemWidth(-1);
    const bool pickGroup=ImGui::BeginCombo("##AnimationGroup",previewStr.c_str());
    Item(Action::AnimationSelect,p.id);
    if(pickGroup){
      if(hasTimelines)for(const auto& [id,group]:p.program->timelines){
        ImGui::PushID(id.c_str());
        std::string label=!group.label.empty()?group.label:id.substr(8);
        if(Playback(p.id).timelines.count(id))
          label+=Localized(u8"（播放中）"," (playing)");
        const bool isSel=(id==selectedTl&&current==p.shapeAnimations.end());
        if(ImGui::Selectable(label.c_str(),isSel))Send(Action::AnimationSelect,p.id,id);
        Item(Action::AnimationSelect,p.id,id);
        if(isSel)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      for(auto option=p.shapeAnimations.begin();option!=p.shapeAnimations.end();++option){
        const auto& clip=option->second;
        if(timelineOwnedClips.count(clip.id))continue;
        ImGui::PushID(clip.id.c_str());
        auto label=clip.key.vk?clip.label+"  ["+EiemFormatKeyChord(clip.key)+"]":clip.label;
        if(view->boundAnimations.count({p.id,clip.id}))label+=Localized(u8"（已接管）"," (active)");
        else if(!clip.DrivesGameRig()&&clip.faceTracks.empty()){
          const auto& state=Playback(p.id).clips.at(clip.id);
          if(state.playing)label+=state.paused?Localized(u8"（已暂停）"," (paused)"):
                                                   Localized(u8"（播放中）"," (playing)");
        }
        if(ImGui::Selectable(label.c_str(),option==current))Send(Action::AnimationSelect,p.id,clip.id);
        Item(Action::AnimationSelect,p.id,clip.id);
        if(option==current)ImGui::SetItemDefaultFocus();
        ImGui::PopID();
      }
      ImGui::EndCombo();
    }

    // Stage Action Group view: Replace Mode (default) vs Free Mode selector!
    if(!selectedTl.empty()&&current==p.shapeAnimations.end()){
      const auto& def=p.program->timelines.at(selectedTl);
      ImGui::PushID(selectedTl.c_str());
      const bool hasStage=!def.stage.empty()&&p.program->stages.count(def.stage)!=0;
      if(hasStage)DrawStageModeSelector(p,def.stage);
      if(hasStage&&StageRuntimeMode(p,def.stage)==1){
        DrawFreeStageWorkspace(p,def.stage,selectedTl,true,true);
      }else{
        DrawTimelineBar(p,selectedTl,{},true,true,def.stage);
        if(hasStage)DrawStageCast(p,def.stage,true);
      }
      ImGui::PopID();
      return;
    }

    if(current!=p.shapeAnimations.end()){
      DrawStandaloneClipControls(p,current->first);
    }
  }
  static bool ContainsInsensitive(std::string_view haystack,std::string_view needle){
    if(needle.empty())return true;
    const auto lowHay=EiemCharacterMods::LowerAscii(haystack);
    const auto lowNeedle=EiemCharacterMods::LowerAscii(needle);
    return lowHay.find(lowNeedle)!=std::string::npos;
  }
  std::string GroupDisplayLabel(const std::string& id) const {
    return EiemCharacterMods::TargetDisplayLabel(id,english,(view&&view->displayNames)?view->displayNames.get():nullptr);
  }
  bool IsCharacterLive(const std::string& id) const {
    return view&&!id.empty()&&view->liveCharacters.count(id)!=0;
  }
  void DrawEffectCheckboxes(const EiemDirectory::Package& p){
    std::set<std::string> effectVariables;
    for(const auto& [id,effect]:p.effects){
      if(!effectVariables.insert(effect.variable).second)continue;
      auto control=p.controls.find(effect.variable);
      auto values=view->values.find(p.id);
      if(control==p.controls.end()||values==view->values.end()||!values->second.count(effect.variable))continue;
      if(p.program){
        auto param=p.program->parameters.find(effect.variable);
        if(param!=p.program->parameters.end()&&(!param->second.exposed||param->second.computed))continue;
      }
      bool enabled=values->second.at(effect.variable)>=.5;
      ImGui::PushID(effect.variable.c_str());
      if(CheckboxWrapped("eff",control->second.label.c_str(),&enabled))Send(Action::Value,p.id,effect.variable,enabled?1:0);
      Item(Action::Value,p.id,effect.variable);
      ImGui::PopID();
    }
  }
  void EffectsView(const EiemCharacterMods::Group& group){
    size_t standaloneCount=0,bundledCount=0;
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      if(EiemCharacterMods::IsStandaloneEffect(p))++standaloneCount;
      else ++bundledCount;
    }
    if(!effectsIncludeBundledExplicit)effectsIncludeBundled=(standaloneCount==0);
    if(bundledCount>0){
      char chkLbl[128];
      std::snprintf(chkLbl,sizeof(chkLbl),
          Localized(u8"包含角色/武器皮肤内置特效 (%zu)","Include skin/weapon bundled effects (%zu)"),bundledCount);
      if(CheckboxWrapped("fx_bundled",chkLbl,&effectsIncludeBundled))effectsIncludeBundledExplicit=true;
    }
    const char* filterKinds[]={
      Localized(u8"全部特效目标","All Effect Targets"),
      Localized(u8"仅角色特效","Character Effects"),
      Localized(u8"仅武器特效","Weapon Effects"),
      Localized(u8"其它/独立特效","Other / Standalone")
    };
    ImGui::SetNextItemWidth(-1);
    ImGui::Combo("##fx_kind_filter",&effectsFilterMode,filterKinds,4);
    if(group.members.size()>4){
      const bool hasFilter=modFilter[0]!='\0';
      const float clearW=hasFilter?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
      ImGui::SetNextItemWidth(std::max(100.f,ImGui::GetContentRegionAvail().x-clearW));
      ImGui::InputTextWithHint("##fx_search",
          Localized(u8"搜索特效 Mod / 角色 / 武器...","Search effect Mod / target..."),
          modFilter,sizeof(modFilter));
      if(hasFilter){ImGui::SameLine();if(ImGui::SmallButton("X##fx_clr"))modFilter[0]='\0';}
    }
    struct VisibleFx {
      const EiemDirectory::Package* pkg=nullptr;
      bool standalone=false;
      std::string targetSummary;
    };
    std::vector<VisibleFx> visible;
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      const bool standalone=EiemCharacterMods::IsStandaloneEffect(p);
      if(!standalone&&!effectsIncludeBundled)continue;
      std::set<std::string> targetIds;
      bool hasChar=false,hasWpn=false;
      auto collectTarget=[&](const std::string& path){
        if(path.empty())return;
        auto tid=EiemCharacterMods::AppearanceTarget(path);
        if(tid.empty())return;
        if(EiemCharacterMods::IsWeaponId(tid))hasWpn=true;
        else if(!EiemCharacterMods::IsNpcId(tid))hasChar=true;
        targetIds.insert(std::move(tid));
      };
      for(const auto& [eid,eff]:p.effects){
        collectTarget(eff.targetPath);
        collectTarget(eff.targetPrefab);
        for(const auto& lod:eff.lodTargets)collectTarget(lod.path);
      }
      if(effectsFilterMode==1&&!hasChar)continue;
      if(effectsFilterMode==2&&!hasWpn)continue;
      if(effectsFilterMode==3&&(hasChar||hasWpn))continue;
      std::string summary;
      for(const auto& tid:targetIds){
        if(!summary.empty())summary+=", ";
        summary+=GroupDisplayLabel(tid);
      }
      if(summary.empty())summary=Localized(u8"通用 / 独立目标","Standalone / Other");
      if(modFilter[0]!='\0'&&!ContainsInsensitive(Label(p)+" "+summary,modFilter))continue;
      visible.push_back({&p,standalone,std::move(summary)});
    }
    if(visible.empty()){
      TextDisabledWrapped(Localized(u8"当前筛选条件下没有特效 Mod","No effect Mods match the current filter"));
      return;
    }
    const bool foldCards=visible.size()>4;
    for(size_t idx=0;idx<visible.size();++idx){
      const auto& item=visible[idx];
      const auto& p=*item.pkg;
      ImGui::PushID(p.id.c_str());
      const std::string tag=item.standalone
          ?Localized(u8"独立特效","Standalone VFX")
          :Localized(u8"皮肤内置","Bundled");
      const std::string header=Label(p)+"  ["+tag+"]";
      bool open=true;
      if(foldCards){
        open=ImGui::CollapsingHeader(header.c_str(),idx==0?ImGuiTreeNodeFlags_DefaultOpen:0);
      }else{
        ImGui::SeparatorText(header.c_str());
      }
      if(open){
        std::string targetLine=std::string(Localized(u8"绑定目标：","Target: "))+item.targetSummary;
        TextDisabledWrapped(targetLine.c_str());
        DrawEffectCheckboxes(p);
        if(!p.loadError.empty())
          ImGui::TextWrapped(Localized(u8"保留上次有效配置: %s","Keeping the last valid configuration: %s"),p.loadError.c_str());
      }
      ImGui::PopID();
    }
  }
  void Appearance(const EiemCharacterMods::Group& group) {
    const auto choices=store.Appearance();
    const auto status=store.appearanceStatus.load();
    const std::string* active=nullptr;
    if(choices){auto entry=choices->find(group.id);if(entry!=choices->end())active=&entry->second;}
    std::vector<const EiemDirectory::Package*> baseMods;
    std::vector<const EiemDirectory::Package*> additiveMods;
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      if(member.appearance)baseMods.push_back(&p);
      if(group.id.empty()||member.additive||!p.loadError.empty())additiveMods.push_back(&p);
    }
    if(!group.id.empty()&&!baseMods.empty()){
      ImGui::BeginDisabled(status==AppearanceStatus::Pending||!store.requestAppearance);
      if(baseMods.size()<=6){
        auto option=[&](const char* label,const std::string& mod,bool selected,bool automatic){
          ImGui::PushID(automatic?"automatic":mod.c_str());
          if(ImGui::RadioButton(label,selected))Send(Action::Appearance,mod,group.id,automatic?1:0);
          Item(Action::Appearance,mod,automatic?"automatic":group.id);
          ImGui::PopID();
        };
        option(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"),{},!active,true);
        option(Localized(u8"原版外观","Original appearance"),{},active&&active->empty(),false);
        for(const auto* p:baseMods){
          option(Label(*p).c_str(),p->id,active&&p->id==*active,false);
        }
      }else{
        std::string preview=!active?std::string(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"))
            :active->empty()?std::string(Localized(u8"原版外观","Original appearance")):*active;
        if(active&&!active->empty()){
          for(const auto* p:baseMods)if(p->id==*active){preview=Label(*p);break;}
        }
        char skinHdr[96];
        std::snprintf(skinHdr,sizeof(skinHdr),Localized(u8"主外观选择（%zu 个可选）","Primary Appearance (%zu options)"),baseMods.size());
        ImGui::TextUnformatted(skinHdr);
        ImGui::SetNextItemWidth(-1);
        const bool opened=ImGui::BeginCombo("##appearance_pick",preview.c_str());
        Item(Action::Appearance,"",group.id);
        if(opened){
          ImGui::SetNextItemWidth(-1);
          ImGui::InputTextWithHint("##skin_filter",Localized(u8"搜索外观 Mod...","Search appearance Mod..."),
                                   appearanceFilter,sizeof(appearanceFilter));
          if(appearanceFilter[0]=='\0'){
            if(ImGui::Selectable(Localized(u8"按 Mod 现有规则组合","Use existing Mod rules"),!active))
              Send(Action::Appearance,{},group.id,1);
            Item(Action::Appearance,{},"automatic");
            if(ImGui::Selectable(Localized(u8"原版外观","Original appearance"),active&&active->empty()))
              Send(Action::Appearance,{},group.id,0);
            Item(Action::Appearance,{},group.id);
            ImGui::Separator();
          }
          for(const auto* p:baseMods){
            const auto lbl=Label(*p);
            if(appearanceFilter[0]!='\0'&&!ContainsInsensitive(lbl,appearanceFilter))continue;
            ImGui::PushID(p->id.c_str());
            const bool selected=active&&p->id==*active;
            if(ImGui::Selectable(lbl.c_str(),selected))Send(Action::Appearance,p->id,group.id,0);
            Item(Action::Appearance,p->id,group.id);
            if(selected)ImGui::SetItemDefaultFocus();
            ImGui::PopID();
          }
          ImGui::EndCombo();
        }
      }
      ImGui::EndDisabled();
      if(status==AppearanceStatus::Pending)TextDisabledWrapped(Localized(u8"正在刷新模型…","Refreshing the model..."));
      if(status==AppearanceStatus::Failed)ImGui::TextWrapped("%s",Localized(
        u8"外观选择、模型刷新或设置保存遇到错误。可重试或查看 EFF 日志。",
        "Could not apply or save the appearance. Try again or check the EFF log."));
    }
    const bool foldAdditive=additiveMods.size()>3;
    if(foldAdditive)ImGui::SeparatorText(Localized(u8"附加件与特效","Add-ons & Effects"));
    for(const auto& member:group.members){
      const auto& p=view->graph->at(member.package);
      const bool showRow=group.id.empty()||member.additive||!p.loadError.empty();
      if(!showRow)continue;
      ImGui::PushID(p.id.c_str());
      bool open=true;
      if(foldAdditive){
        open=ImGui::CollapsingHeader(Label(p).c_str());
      }else if(group.id.empty()||member.additive){
        ImGui::TextWrapped("%s",Label(p).c_str());
      }
      if(open){
        if(member.additive)DrawEffectCheckboxes(p);
        if(!p.loadError.empty())ImGui::TextWrapped(Localized(u8"保留上次有效配置: %s","Keeping the last valid configuration: %s"),p.loadError.c_str());
      }
      ImGui::PopID();
    }
  }
  void Settings(){
    ImGui::TextWrapped("%s",Localized(u8"界面语言","Interface language"));
    bool nextEnglish=english;
    if(ImGui::RadioButton(u8"中文 (Chinese)",!english))nextEnglish=false;
    Item(Action::BrowseCharacter,"settings","zh-CN");
    FlowSameLine(CalcRadioWidth("English"));
    if(ImGui::RadioButton("English",english))nextEnglish=true;
    Item(Action::BrowseCharacter,"settings","en");
    if(english!=nextEnglish){
      english=nextEnglish;
      UpdateWindowTitle();
      saveLayoutAt=GetTickCount64();
    }

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    ImGui::TextWrapped("%s",Localized(u8"界面字体大小","Interface font size"));
    struct FontPreset { const char* zh; const char* en; float px; };
    const FontPreset presets[]={
      {u8"小 (14)","Small (14)",14.f},
      {u8"标准 (17)","Default (17)",17.f},
      {u8"大 (20)","Large (20)",20.f},
      {u8"特大 (24)","XL (24)",24.f},
    };
    float nextFont=fontSize;
    for(size_t i=0;i<std::size(presets);++i){
      const char* lbl=Localized(presets[i].zh,presets[i].en);
      if(i>0)FlowSameLine(CalcButtonWidth(lbl));
      const bool active=std::fabs(fontSize-presets[i].px)<0.3f;
      if(active){
        ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.22f,0.44f,0.68f,1.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.28f,0.54f,0.80f,1.0f));
      }
      if(ImGui::Button(lbl))nextFont=presets[i].px;
      if(active)ImGui::PopStyleColor(2);
    }
    const char* minusLbl=" - ";
    const char* plusLbl=" + ";
    const char* resetFontLbl=Localized(u8"恢复默认","Reset");
    if(ImGui::Button(minusLbl))nextFont=std::max(12.f,nextFont-1.f);
    ImGui::SameLine();
    const float trailingW=CalcButtonWidth(plusLbl)+CalcButtonWidth(resetFontLbl)+2.f*ImGui::GetStyle().ItemSpacing.x;
    const float sliderW=std::max(110.f,ImGui::GetContentRegionAvail().x-trailingW);
    ImGui::SetNextItemWidth(sliderW);
    ImGui::SliderFloat("##font_size",&nextFont,12.f,28.f,"%.1f px");
    FlowSameLine(CalcButtonWidth(plusLbl));
    if(ImGui::Button(plusLbl))nextFont=std::min(28.f,nextFont+1.f);
    FlowSameLine(CalcButtonWidth(resetFontLbl));
    if(ImGui::Button(resetFontLbl))nextFont=17.f;
    nextFont=std::clamp(std::round(nextFont*2.f)*0.5f,12.f,28.f);
    if(std::fabs(nextFont-fontSize)>0.01f){
      fontSize=nextFont;
      saveLayoutAt=GetTickCount64()+500;
    }
    TextDisabledWrapped(Localized(
        u8"预览：终末地 EFF 面板排版与字体缩放 123.45 / Preview AaBbCc",
        "Preview: Endfield EFF layout & font scaling 123.45 / 预览文字"));

    ImGui::Spacing();
    ImGui::Separator();
    ImGui::Spacing();
    if(!store.logDirectory.empty())
      ImGui::TextLinkOpenURL(Localized(u8"打开日志目录","Open log folder"),store.logDirectory.c_str());
    ImGui::TextLinkOpenURL(Localized(u8"报告问题","Report an issue"),
      "https://github.com/ssice-a/EFF/issues/new?template=runtime-bug.yml");
  }
  void Draw() {
#ifdef EIEM_PANEL_TEST
    testItems.clear();
#endif
    ImGui::SetNextWindowPos({0,0});ImGui::SetNextWindowSize({float(width),float(height)});
    ImGui::SetNextWindowBgAlpha(1.f);
    ImGui::Begin("EFF controls",nullptr,ImGuiWindowFlags_NoTitleBar|ImGuiWindowFlags_NoResize|ImGuiWindowFlags_NoCollapse|ImGuiWindowFlags_NoMove|ImGuiWindowFlags_NoSavedSettings);
    const auto settingsButton=showSettings?Localized(u8"返回 / Back###settings","Back###settings"):
      Localized(u8"设置 / Settings###settings","Settings###settings");
    const float buttonWidth=ImGui::CalcTextSize(settingsButton,nullptr,true).x+2*ImGui::GetStyle().FramePadding.x;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX()+std::max(0.f,ImGui::GetContentRegionAvail().x-buttonWidth));
    if(ImGui::Button(settingsButton)){showSettings=!showSettings;saveLayoutAt=GetTickCount64()+500;}
    Item(Action::BrowseCharacter,"settings");
    if(store.modsHidden.load())ImGui::TextWrapped("%s",Localized(u8"所有 Mod 已临时隐藏","All Mods are temporarily hidden"));
    std::pair<std::string,std::string> nextHold;
    if(showSettings)Settings();
    else if(view&&view->characters&&!view->characters->empty()){
      const auto& groups=*view->characters;
      const auto& character=view->character;
      if(restoreCharacter){
        if(!groups.count(savedCharacter)||character==savedCharacter)restoreCharacter=false;
        else if(GetTickCount64()>=nextCharacterRestoreAt){
          Send(Action::BrowseCharacter,{},savedCharacter);
          nextCharacterRestoreAt=GetTickCount64()+500;
        }
      }
      if(!restoreCharacter&&savedCharacter!=character){savedCharacter=character;saveLayoutAt=GetTickCount64()+500;}
      using Cat=EiemCharacterMods::Category;
      constexpr Cat kCatOrder[]={Cat::Characters,Cat::Weapons,Cat::Actions,Cat::Effects,Cat::Functions,Cat::Other};
      std::map<Cat,std::vector<std::string>> byCat;
      for(const auto& [id,g]:groups)byCat[EiemCharacterMods::CategoryOf(id)].push_back(id);
      const Cat currentCat=EiemCharacterMods::CategoryOf(character);
      lastGroupByCategory[currentCat]=character;

      // Top-level 6-category navigation bar (only non-empty categories shown).
      if(byCat.size()>1){
        bool firstCat=true;
        for(Cat cat:kCatOrder){
          auto cIt=byCat.find(cat);
          if(cIt==byCat.end()||cIt->second.empty())continue;
          size_t count=cIt->second.size();
          if(cat==Cat::Actions||cat==Cat::Effects||cat==Cat::Functions)
            count=groups.at(cIt->second.front()).members.size();
          char btnLbl[96];
          std::snprintf(btnLbl,sizeof(btnLbl),"%s (%zu)##cat_%d",
                        EiemCharacterMods::CategoryLabel(cat,english),count,int(cat));
          if(!firstCat)FlowSameLine(CalcButtonWidth(btnLbl));
          firstCat=false;
          const bool selected=(cat==currentCat);
          if(selected){
            ImGui::PushStyleColor(ImGuiCol_Button,ImVec4(0.22f,0.44f,0.68f,1.0f));
            ImGui::PushStyleColor(ImGuiCol_ButtonHovered,ImVec4(0.28f,0.54f,0.80f,1.0f));
          }
          if(ImGui::Button(btnLbl)&&!selected){
            std::string nextId;
            if(auto lastIt=lastGroupByCategory.find(cat);lastIt!=lastGroupByCategory.end()&&groups.count(lastIt->second))
              nextId=lastIt->second;
            if(nextId.empty()&&cat==Cat::Characters){
              for(const auto& cid:cIt->second)if(IsCharacterLive(cid)){nextId=cid;break;}
            }
            if(nextId.empty())nextId=cIt->second.front();
            scopeFilter[0]='\0';
            StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},nextId);
          }
          Item(Action::BrowseCharacter,"cat",std::to_string(int(cat)));
          if(selected)ImGui::PopStyleColor(2);
        }
        ImGui::Separator();
      }

      // Secondary target selector (shown for multi-target categories: Characters / Weapons / Other).
      const bool singleBucketCat=(currentCat==Cat::Actions||currentCat==Cat::Effects||currentCat==Cat::Functions);
      if(!singleBucketCat){
        const auto& catIds=byCat[currentCat];
        const bool hasLiveChars=(currentCat==Cat::Characters)&&std::any_of(catIds.begin(),catIds.end(),
            [&](const std::string& id){return IsCharacterLive(id);});
        if(catIds.size()>4||hasLiveChars){
          if(catIds.size()>4){
            const bool hasSearch=scopeFilter[0]!='\0';
            const float clearW=hasSearch?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
            const char* liveLbl=Localized(u8"★ 仅看在场","★ In-Scene");
            const float liveW=hasLiveChars?(CalcCheckboxWidth(liveLbl)+ImGui::GetStyle().ItemSpacing.x):0.f;
            const float avail=ImGui::GetContentRegionAvail().x;
            const bool sameLineLive=hasLiveChars&&(avail-clearW-liveW>=150.f);
            ImGui::SetNextItemWidth(std::max(100.f,avail-clearW-(sameLineLive?liveW:0.f)));
            ImGui::InputTextWithHint("##scope_filter",
                Localized(u8"搜索中文名 / 代号 / Mod 名...","Search name / ID / Mod..."),
                scopeFilter,sizeof(scopeFilter));
            if(hasSearch){ImGui::SameLine();if(ImGui::SmallButton("X##scope_clr"))scopeFilter[0]='\0';}
            if(hasLiveChars){
              if(sameLineLive)ImGui::SameLine();
              CheckboxWrapped("only_live",liveLbl,&onlyLiveCharacters);
            }
          }else if(hasLiveChars){
            CheckboxWrapped("only_live",Localized(u8"★ 仅看在场角色","★ In-Scene Only"),&onlyLiveCharacters);
          }
        }
        std::vector<std::string> sortedIds=catIds;
        std::stable_sort(sortedIds.begin(),sortedIds.end(),[&](const std::string& a,const std::string& b){
          const bool la=IsCharacterLive(a),lb=IsCharacterLive(b);
          if(la!=lb)return la>lb;
          return GroupDisplayLabel(a)<GroupDisplayLabel(b);
        });
        const char* scopeTitle=currentCat==Cat::Characters?Localized(u8"角色","Character")
            :currentCat==Cat::Weapons?Localized(u8"武器","Weapon")
            :Localized(u8"目标","Target");
        ImGui::TextUnformatted(scopeTitle);ImGui::SetNextItemWidth(-1);
        std::string curPreview=(IsCharacterLive(character)?std::string(u8"★ "):std::string{})+GroupDisplayLabel(character);
        if(const auto& cg=groups.at(character);cg.members.size()>1)
          curPreview+="  ["+std::to_string(cg.members.size())+"]";
        const bool opened=ImGui::BeginCombo("##character",curPreview.c_str());
        Item(Action::BrowseCharacter,"");
        if(opened){
          size_t shownItems=0;
          for(const auto& id:sortedIds){
            const bool isLive=IsCharacterLive(id);
            if(onlyLiveCharacters&&hasLiveChars&&!isLive&&id!=character)continue;
            const std::string disp=GroupDisplayLabel(id);
            if(scopeFilter[0]!='\0'){
              bool match=ContainsInsensitive(disp,scopeFilter)||ContainsInsensitive(id,scopeFilter);
              if(!match){
                for(const auto& m:groups.at(id).members){
                  if(ContainsInsensitive(Label(view->graph->at(m.package)),scopeFilter)){match=true;break;}
                }
              }
              if(!match)continue;
            }
            ++shownItems;
            ImGui::PushID(id.c_str());
            std::string itemLabel=(isLive?std::string(u8"★ "):std::string{})+disp;
            if(const auto& mg=groups.at(id);mg.members.size()>1)
              itemLabel+="  ["+std::to_string(mg.members.size())+"]";
            if(ImGui::Selectable(itemLabel.c_str(),id==character)&&id!=character){
              StopHold();restoreCharacter=false;Send(Action::BrowseCharacter,{},id);
            }
            Item(Action::BrowseCharacter,id);
            if(id==character)ImGui::SetItemDefaultFocus();
            ImGui::PopID();
          }
          if(shownItems==0)TextDisabledWrapped(Localized(u8"无匹配项","No matching targets"));
          ImGui::EndCombo();
        }
      }
      const auto& group=groups.at(character);
      if(shapeVisibilityGraph.lock()!=view->graph){
        shapeVisibility.clear();
        shapeVisibilityGraph=view->graph;
      }
      auto drawMembers=[&](auto include,auto draw,bool allowFold=true){
        std::vector<const EiemDirectory::Package*> matched;
        for(const auto& member:group.members){
          const auto& p=view->graph->at(member.package);
          if(include(p))matched.push_back(&p);
        }
        if(matched.empty()){
          TextDisabledWrapped(Localized(u8"当前分类下没有此类控件","No controls in this category"));
          return;
        }
        const bool showFilter=allowFold&&matched.size()>=5;
        if(showFilter){
          const bool hasFilter=modFilter[0]!='\0';
          const float clearW=hasFilter?(CalcButtonWidth("X",true)+ImGui::GetStyle().ItemSpacing.x):0.f;
          ImGui::SetNextItemWidth(std::max(100.f,ImGui::GetContentRegionAvail().x-clearW));
          ImGui::InputTextWithHint("##mod_filter",Localized(u8"筛选 Mod...","Filter Mods..."),modFilter,sizeof(modFilter));
          if(hasFilter){ImGui::SameLine();if(ImGui::SmallButton("X##mod_clr"))modFilter[0]='\0';}
        }
        const bool useFold=allowFold&&matched.size()>=3;
        size_t drawn=0;
        for(size_t idx=0;idx<matched.size();++idx){
          const auto& p=*matched[idx];
          if(showFilter&&modFilter[0]!='\0'&&!ContainsInsensitive(Label(p),modFilter))continue;
          ++drawn;
          ImGui::PushID(p.id.c_str());
          bool open=true;
          if(useFold){
            const ImGuiTreeNodeFlags flags=(idx==0&&matched.size()<=4)?ImGuiTreeNodeFlags_DefaultOpen:0;
            open=ImGui::CollapsingHeader(Label(p).c_str(),flags);
          }else{
            ImGui::SeparatorText(Label(p).c_str());
          }
          if(open){
            auto shapes=shapeVisibility.find(p.id);
            if(shapes==shapeVisibility.end())shapes=shapeVisibility.emplace(p.id,ShapesWithoutKeys(p)).first;
            hiddenShapes=&shapes->second;
            draw(p);hiddenShapes=nullptr;
          }
          ImGui::PopID();
        }
        if(drawn==0)TextDisabledWrapped(Localized(u8"无匹配的 Mod","No matching Mods"));
      };
      const auto hasParameters=[](const auto& p){
        if(!p.customGui.script.empty()||!p.controls.empty())return true;
        if(!p.program)return false;
        if(auto root=p.program->children.find("");root!=p.program->children.end()){
          for(const auto& id:root->second)
            if(p.program->ui.at(id).scope!="actions")return true;
        }
        return std::any_of(p.program->parameters.begin(),p.program->parameters.end(),
          [&](const auto& row){return row.second.exposed&&!p.program->placedParameters.count(row.first);});
      };
      const auto hasAnyShortcuts=[&](){
        return std::any_of(group.members.begin(),group.members.end(),[&](const auto& member){
          const auto& p=view->graph->at(member.package);
          return HasKeys(p)||(p.program&&p.program->ui.empty()&&std::any_of(p.program->actions.begin(),
            p.program->actions.end(),[](const auto& action){return action.second.exposed;}));
        });
      };
      const auto hasAnyAnimations=[&](){
        return std::any_of(group.members.begin(),group.members.end(),[&](const auto& member){
          const auto& p=view->graph->at(member.package);
          return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());
        });
      };
      const auto hasAnyParams=[&](){
        return std::any_of(group.members.begin(),group.members.end(),[&](const auto& member){
          return hasParameters(view->graph->at(member.package));
        });
      };
      std::vector<const EiemDirectory::Package*> actionHosts;
      if(character==EiemCharacterMods::Actions&&view->graph){
        for(const auto& pkg:*view->graph){
          if(pkg.program&&pkg.program->hasActionsHostUi)actionHosts.push_back(&pkg);
        }
      }
      const bool applyRestoredTab=restoreTab&&!restoreCharacter;
      if(ImGui::BeginTabBar("##character-tabs",ImGuiTabBarFlags_FittingPolicyScroll)){
        auto tab=[&](const char* label,const char* id,auto draw){
          const auto title=std::string(label)+"###"+id;
          const auto flags=applyRestoredTab&&selectedTab==id?ImGuiTabItemFlags_SetSelected:ImGuiTabItemFlags_None;
          const auto show=ImGui::BeginTabItem(title.c_str(),nullptr,flags);
          Item(Action::BrowseCharacter,"tab",id);
          if(show){
            if(!restoreTab&&selectedTab!=id){selectedTab=id;saveLayoutAt=GetTickCount64()+500;}
            draw();ImGui::EndTabItem();
          }
        };
        auto drawParametersTab=[&]{
          std::vector<const EiemDirectory::Package*> available;
          for(const auto& member:group.members)if(const auto& p=view->graph->at(member.package);hasParameters(p))
            available.push_back(&p);
          if(available.empty()){
            TextDisabledWrapped(Localized(u8"没有可调参数","No adjustable parameters"));
            return;
          }
          auto chosen=std::find_if(available.begin(),available.end(),[&](const auto* p){return p->id==parameterPackage;});
          auto current=chosen==available.end()?available.front():*chosen;
          if(available.size()>1){
            ImGui::SetNextItemWidth(-1);
            const bool choosing=ImGui::BeginCombo("##parameter-mod",Label(*current).c_str());
            Item(Action::BrowseCharacter,"parameter-mod");
            if(choosing){
              if(available.size()>8){
                ImGui::SetNextItemWidth(-1);
                ImGui::InputTextWithHint("##param_filter",Localized(u8"搜索 Mod...","Search Mod..."),
                                         parameterFilter,sizeof(parameterFilter));
              }else{
                parameterFilter[0]='\0';
              }
              std::vector<const EiemDirectory::Package*> filtered;
              for(const auto* p:available){
                if(parameterFilter[0]=='\0'||ContainsInsensitive(Label(*p),parameterFilter))filtered.push_back(p);
              }
              ImGuiListClipper clipper;clipper.Begin(int(filtered.size()));
              while(clipper.Step())for(int i=clipper.DisplayStart;i<clipper.DisplayEnd;++i){
                const auto* p=filtered[i];ImGui::PushID(p->id.c_str());
                if(ImGui::Selectable(Label(*p).c_str(),p==current)){parameterPackage=p->id;current=p;}
                Item(Action::BrowseCharacter,"parameter-mod",p->id);
                ImGui::PopID();
              }
              ImGui::EndCombo();
            }
          }
          drawMembers([&](const auto& p){return &p==current;},[&](const auto& p){Parameters(p);},false);
        };
        auto drawShortcutsTab=[&]{
          TextDisabledWrapped(Localized(u8"Ins 打开时暂停 Mod 切换键。","Mod shortcuts are paused while the Ins panel is open."));
          drawMembers([](const auto& p){return HasKeys(p)||(p.program&&p.program->ui.empty()&&std::any_of(p.program->actions.begin(),
            p.program->actions.end(),[](const auto& action){return action.second.exposed;}));},[&](const auto& p){Keys(p,nextHold);});
        };

        if(character==EiemCharacterMods::Effects){
          tab(Localized(u8"特效总览","Effects"),"appearance",[&]{EffectsView(group);});
          if(hasAnyShortcuts())tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          if(hasAnyParams())tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
        }else if(character==EiemCharacterMods::GlobalRules){
          tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
          if(hasAnyShortcuts())tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          if(hasAnyAnimations())
            tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());},[&](const auto& p){Animations(p);});});
        }else if(character==EiemCharacterMods::Actions){
          if(!actionHosts.empty()){
            tab(Localized(u8"动作","Actions"),"animation",[&]{
              activeActionsGroup=&group;
              for(const auto* host:actionHosts){
                ImGui::PushID(host->id.c_str());
                auto shapes=shapeVisibility.find(host->id);
                if(shapes==shapeVisibility.end())shapes=shapeVisibility.emplace(host->id,ShapesWithoutKeys(*host)).first;
                hiddenShapes=&shapes->second;
                try{
                  const auto& program=*host->program;
                  if(auto root=program.children.find("");root!=program.children.end()){
                    for(const auto& id:root->second){
                      if(program.ui.at(id).scope=="actions")ProgramNode(*host,id);
                    }
                  }
                }catch(const std::exception& e){
                  ImGui::TextWrapped(Localized(u8"动作面板 INI 错误: %s","Actions panel INI error: %s"),e.what());
                }
                hiddenShapes=nullptr;
                ImGui::PopID();
              }
              activeActionsGroup=nullptr;
            });
          }else{
            tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());},[&](const auto& p){Animations(p);});});
          }
          tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
        }else{
          tab(Localized(u8"外观","Appearance"),"appearance",[&]{Appearance(group);});
          tab(Localized(u8"动画","Animations"),"animation",[&]{drawMembers([](const auto& p){return !p.shapeAnimations.empty()||(p.program&&!p.program->timelines.empty());},[&](const auto& p){Animations(p);});});
          tab(Localized(u8"按键切换","Shortcuts"),"keys",drawShortcutsTab);
          tab(Localized(u8"参数","Parameters"),"parameters",drawParametersTab);
        }
        ImGui::EndTabBar();
        if(applyRestoredTab)restoreTab=false;
      }
    }else if(!store.modsHidden.load())ImGui::TextWrapped("%s",Localized(u8"没有已启用的 Mod","No enabled Mods"));
    if(nextHold!=std::make_pair(holdPackage,holdName)){
      StopHold();
      if(!nextHold.second.empty()&&Send(Action::Hold,nextHold.first,nextHold.second,1)){
        holdPackage=std::move(nextHold.first);holdName=std::move(nextHold.second);
      }
    }
#ifdef EIEM_PANEL_TEST
    testScrollMax=ImGui::GetScrollMaxY();
#endif
    ImGui::End();
    if(!IsZoomed(hwnd)){
      auto draw=ImGui::GetForegroundDrawList();float size=float(GripSize());auto color=ImGui::GetColorU32(ImGuiCol_TextDisabled);
      for(float inset:{4.f,9.f,14.f})draw->AddLine({float(width)-size+inset,float(height)-3},{float(width)-3,float(height)-size+inset},color);
    }
  }
  void Visible(bool visible) {
    if(shown==visible)return;shown=visible;
    if(visible){ClipCursor(nullptr);ShowWindow(hwnd,SW_SHOW);SetForegroundWindow(hwnd);}
    else{StopHold();ShowWindow(hwnd,SW_HIDE);}
  }
public:
  explicit Window(Store& store):store(store){}
  ~Window(){
    if(gui){
      ImGui::SetCurrentContext(gui);
      if(saveLayoutAt||(shown&&layoutsDrawn))SaveGuiSettings();
    }
    Visible(false);store.window=nullptr;store.editingText=false;ReleaseGraphics();
    if(gui){if(win32Ready)ImGui_ImplWin32_Shutdown();ImGui::DestroyContext(gui);gui=nullptr;}
    if(hwnd)DestroyWindow(hwnd);
  }
  HWND Handle()const{return hwnd;}
#ifdef EIEM_PANEL_TEST
  ID3D11Device* TestDevice()const{return device.Get();}
  bool TestHasItem(Action action,const std::string& package,const std::string& name={})const{
    return testItems.count({action,package,name})!=0;
  }
  RECT TestRect(Action action,const std::string& package,const std::string& name={})const{
    auto item=testItems.find({action,package,name});
    if(item==testItems.end())throw std::runtime_error("panel fixture widget missing action="+std::to_string(int(action))+" package="+package+" name="+name);
    return item->second;
  }
  std::pair<UINT,UINT> TestBufferSize()const{return {surfaceWidth,surfaceHeight};}
  void TestCaptureBackgroundAlpha(UINT x,UINT y){testBackgroundX=x;testBackgroundY=y;testCaptureBackground=true;}
  UINT TestBackgroundAlpha()const{return testBackgroundAlpha;}
  float TestScrollMax()const{return testScrollMax;}
  void TestMouse(int x,int y,bool down){testMouse.emplace_back(x,y,down);}
#endif
  bool Create(D3D_DRIVER_TYPE preferred=D3D_DRIVER_TYPE_WARP) {
    store.Report("stage=window-create");
    WNDCLASSW wc{};wc.lpfnWndProc=Procedure;wc.hInstance=GetModuleHandleW(nullptr);wc.lpszClassName=L"EFF_ResourceControls";wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if(!RegisterClassW(&wc)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return false;
    const DWORD style=insStyle;
    RECT r{0,0,LONG(width),LONG(height)};
    AdjustWindowRectEx(&r,style,FALSE,WS_EX_TOOLWINDOW|WS_EX_TOPMOST);
    // Cross-thread owned windows share activation/hide work with their owner.
    // Keep the panel independent so closing it never waits for Unity's HWND.
    hwnd=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_TOPMOST,wc.lpszClassName,L"EFF",style,CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,this);
    if(!hwnd){store.Report("stage=window-create win32="+std::to_string(GetLastError()));return false;}
    BOOL dark=TRUE;
    DwmSetWindowAttribute(hwnd,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
    store.Report("stage=imgui-context-create");
    IMGUI_CHECKVERSION();gui=ImGui::CreateContext();ImGui::SetCurrentContext(gui);
    auto& io=ImGui::GetIO();io.IniFilename=nullptr;io.LogFilename=nullptr;io.IniSavingRate=.5f;io.ConfigFlags|=ImGuiConfigFlags_NavEnableKeyboard;
    RegisterInsSettings();
    LoadGuiSettings();
    UpdateWindowTitle();
    RECT restored{0,0,LONG(insWidth),LONG(insHeight)};
    AdjustWindowRectExForDpi(&restored,style,FALSE,WS_EX_TOOLWINDOW|WS_EX_TOPMOST,GetDpiForWindow(hwnd));
    SetWindowPos(hwnd,nullptr,0,0,restored.right-restored.left,restored.bottom-restored.top,SWP_NOMOVE|SWP_NOZORDER|SWP_NOACTIVATE);
    store.Report("stage=font-load");
    char windows[MAX_PATH]{};GetWindowsDirectoryA(windows,MAX_PATH);
    const char* fontCandidates[]={"/Fonts/msyh.ttc","/Fonts/msyh.ttf","/Fonts/simhei.ttf","/Fonts/segoeui.ttf"};
    for(const char* rel:fontCandidates){
      auto fontPath=std::string(windows)+rel;
      if(std::filesystem::is_regular_file(std::filesystem::u8path(fontPath))){
        io.Fonts->AddFontFromFileTTF(fontPath.c_str(),17.f);
        break;
      }
    }
    ImGui::StyleColorsDark();auto& styleSettings=ImGui::GetStyle();styleSettings.WindowPadding={18,18};styleSettings.ItemSpacing={10,10};styleSettings.FramePadding={9,6};styleSettings.FrameRounding=5;styleSettings.PopupRounding=8;styleSettings.GrabRounding=4;styleSettings.WindowBorderSize=0;
    styleSettings.Colors[ImGuiCol_WindowBg]={.045f,.055f,.075f,1.f};styleSettings.Colors[ImGuiCol_CheckMark]={.40f,.72f,1.f,1.f};
    styleSettings.Colors[ImGuiCol_Button]={.16f,.26f,.38f,.9f};styleSettings.Colors[ImGuiCol_ButtonHovered]={.22f,.37f,.54f,1.f};styleSettings.Colors[ImGuiCol_FrameBg]={.12f,.16f,.23f,.85f};
    ApplyFontSize(fontSize);
    store.Report("stage=imgui-win32-init");
    win32Ready=ImGui_ImplWin32_Init(hwnd);if(!win32Ready)throw std::runtime_error("stage=imgui-win32");
    for(auto driver:{preferred,OtherDriver(preferred)}){
      try{
        Graphics(driver);store.Report("stage=imgui-dx11-init");rendererReady=ImGui_ImplDX11_Init(device.Get(),context.Get());
        if(!rendererReady)throw std::runtime_error("stage=imgui-dx11");
        if(!ImGui_ImplDX11_CreateDeviceObjects())throw std::runtime_error("stage=imgui-device-objects");
        graphicsDriver=driver;store.failed=false;store.window=hwnd;
        store.Report(std::string("stage=ready backend=gdi driver=")+DriverName(driver));
        return true;
      }catch(const std::exception& error){store.Report(std::string("fallback=1 ")+error.what());ReleaseGraphics();}
    }return false;
  }
  void Tick(HWND foreground=GetForegroundWindow()) {
    if(pendingError){auto error=pendingError;pendingError=nullptr;std::rethrow_exception(error);}
    HWND game=store.gameWindow.load();
    (void)foreground;
    ImGui::SetCurrentContext(gui);
    auto [next,update]=store.ReadFrame();
    const bool reload=view&&next&&view->revision!=next->revision;
    if(view&&next&&(view->scope!=next->scope||view->revision!=next->revision))StopHold();
    if(reload&&!custom.empty())SaveGuiSettings();
    if(reload){custom.clear();customImages.Clear();customErrors.clear();insQueueNoticeUntil=0;}
    if(view!=next||playbackUpdate!=update)cachedActionsSnap=nullptr;
    view=std::move(next);
    playbackUpdate=std::move(update);
    auto open=store.OpenGuis();
    for(auto it=open.begin();it!=open.end();){
      if(!view||!view->customGuiEnabled.count(it->first)||!view->customGuiEnabled.at(it->first)){
        store.CloseGui(it->first);it=open.erase(it);
      }else ++it;
    }
    std::vector<uint64_t> retained;
    const auto previousCustomCount=custom.size();
    for(auto it=custom.begin();it!=custom.end();) {
      auto session=open.find(it->first);
      if(session==open.end()||session->second!=it->second.session){
        customImages.Release(it->second.session);
        it=custom.erase(it);
      }else {retained.push_back(it->second.session);++it;}
    }
    if(retained.size()!=previousCustomCount&&!reload)SaveGuiSettings();
    customState.Collect(retained);
    SetAuthorOnly(!store.open&&!open.empty());
    bool wanted=(store.open||!open.empty())&&IsWindow(game)&&!IsIconic(game);
    const bool visible=wanted&&bool(view);
    const bool firstFrame=visible&&!shown;
    if(firstFrame)store.Report("stage=window-show");
    if(!visible){
      store.editingText=false;
      if((shown&&layoutsDrawn)||saveLayoutAt)SaveGuiSettings();
      Visible(false);
      pendingTooltip=false;
      if(!store.Visible()){
        cachedActionsSnap=nullptr;
        view.reset();playbackUpdate.reset();insQueueNoticeUntil=0;
      }
      return;
    }
    if(firstFrame)store.Report("stage=first-frame-begin");
    if(!width||!height)return;
    RenderTarget();
    ImGui_ImplDX11_NewFrame();ImGui_ImplWin32_NewFrame();
    if(std::fabs(fontSize-appliedFontSize)>0.01f)ApplyFontSize(fontSize);
#ifdef EIEM_PANEL_TEST
    if(!testMouse.empty()){auto& io=ImGui::GetIO();io.ConfigInputTrickleEventQueue=false;io.AddFocusEvent(true);for(const auto& event:testMouse){io.AddMousePosEvent(float(std::get<0>(event)),float(std::get<1>(event)));io.AddMouseButtonEvent(0,std::get<2>(event));}testMouse.clear();}
#endif
    ImGui::NewFrame();
    pendingTooltip=false;
    if(firstFrame)store.Report("stage=first-frame-draw");
    const bool ins=store.open;
    if(ins)Draw();
    customImages.BeginFrame(open.size());
    DrawCustom(open);
    customImages.EndFrame();
    if(ins&&!drewIns&&!open.empty())ImGui::SetWindowFocus("EFF controls");
    drewIns=ins;
    DrawQueueNotice(ins);
    if(ImGui::IsKeyPressed(ImGuiKey_Escape)){store.Close();StopHold();}
    if(firstFrame)store.Report("stage=first-frame-render");
    ImGui::Render();
    layoutsDrawn=true;
    store.editingText=ImGui::GetIO().WantTextInput;
    if(ImGui::GetIO().WantSaveIniSettings||(saveLayoutAt&&GetTickCount64()>=saveLayoutAt))SaveGuiSettings();
    ApplyAuthorRegion();
    const float clear[4]={0,0,0,0};auto rt=target.Get();context->OMSetRenderTargets(1,&rt,nullptr);context->ClearRenderTargetView(rt,clear);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
    if(firstFrame)store.Report("stage=first-frame-readback");
    ReadFrame();
#ifdef EIEM_PANEL_TEST
    if(testCaptureBackground){
      if(testBackgroundX>=surfaceWidth||testBackgroundY>=surfaceHeight)throw std::runtime_error("test pixel outside panel frame");
      testBackgroundAlpha=pixels[size_t(testBackgroundY)*surfaceWidth+testBackgroundX]>>24;
      testCaptureBackground=false;
    }
#endif
    Visible(!authorOnly||!appliedRegion.empty());
    if(shown){
      if(firstFrame)store.Report("stage=first-paint");
      if(!RedrawWindow(hwnd,nullptr,nullptr,RDW_INVALIDATE|RDW_UPDATENOW|RDW_NOERASE)||paintFailed)
        throw std::runtime_error("stage=gdi-paint");
      if(firstFrame)store.Report("stage=first-paint-returned");
    }
  }
  static DWORD WINAPI Run(void* arg) {
    auto& store=*static_cast<Store*>(arg);
    std::unique_ptr<Window> panel;MSG message{};ULONGLONG retryAt=0;auto preferred=D3D_DRIVER_TYPE_WARP;
    uint64_t lastFullVer=0,lastPlaybackVer=0;
    auto lastAppearanceStatus=AppearanceStatus::Ready;
    bool lastModsHidden=false;
    int settleFrames=0;
    while(!store.stopping){
      bool hadMsg=false;
      while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){hadMsg=true;TranslateMessage(&message);DispatchMessageW(&message);}
      try{
        const bool wantVisible=store.Visible();
        if(!panel){
          if(!wantVisible||GetTickCount64()<retryAt){Sleep(80);continue;}
          panel=std::make_unique<Window>(store);
          if(!panel->Create(preferred))throw std::runtime_error("stage=graphics-unavailable");
          lastFullVer=0;lastPlaybackVer=0;
          settleFrames=4;
        }
        // A final hidden Tick releases closed Lua sessions and the rendered snapshot.
        if(!wantVisible&&!panel->shown&&!panel->saveLayoutAt&&!hadMsg&&panel->custom.empty()&&!panel->view&&!panel->playbackUpdate){
          lastFullVer=0;lastPlaybackVer=0;
          Sleep(80);
          continue;
        }
        // Lock-free version check: avoid 4x shared_ptr atomic spinlocks every 33ms when idle,
        // and render only 1 WARP frame (not 3) for periodic playback-clock updates!
        const uint64_t curFullVer=store.FullVersion();
        const uint64_t curPlaybackVer=store.PlaybackVersion();
        const auto appearanceStatus=store.appearanceStatus.load();
        const bool modsHidden=store.modsHidden.load();
        const bool fullChanged=curFullVer!=lastFullVer||
          appearanceStatus!=lastAppearanceStatus||modsHidden!=lastModsHidden;
        const bool playbackChanged=curPlaybackVer!=lastPlaybackVer;
        HWND curGame=store.gameWindow.load();
        const bool gameReady=IsWindow(curGame)&&!IsIconic(curGame);
        const auto now=GetTickCount64();
        const bool noticeExpired=panel->insQueueNoticeUntil&&now>=panel->insQueueNoticeUntil;
        if(noticeExpired)panel->insQueueNoticeUntil=0;
        const bool restoreDue=store.open&&gameReady&&!panel->showSettings&&panel->restoreCharacter&&
          panel->view&&panel->view->characters&&!panel->view->characters->empty()&&now>=panel->nextCharacterRestoreAt;
        const bool needsContinuous=store.HasOpenGuis()||store.editingText||panel->saveLayoutAt!=0||panel->pendingTooltip||
                                   (wantVisible&&gameReady)!=panel->shown||(!wantVisible&&(!panel->custom.empty()||bool(panel->view)));
        if(hadMsg||fullChanged||needsContinuous||noticeExpired||restoreDue){
          settleFrames=3;
        }else if(playbackChanged&&settleFrames<1){
          settleFrames=1;
        }
        if(settleFrames>0){
          panel->Tick(nullptr);
          lastFullVer=curFullVer;
          lastPlaybackVer=curPlaybackVer;
          lastAppearanceStatus=appearanceStatus;
          lastModsHidden=modsHidden;
          if(ImGui::GetCurrentContext()&&(ImGui::IsAnyItemActive()||ImGui::IsMouseDown(0)||ImGui::IsMouseDown(1)))
            settleFrames=2;
          else
            --settleFrames;
          Sleep(wantVisible?16:60);
        }else{
          Sleep(33);
        }
      }catch(const std::exception& error){
        store.Report(std::string("retryMs=3000 ")+error.what());store.failed=true;
        if(panel&&panel->rendererReady)preferred=OtherDriver(panel->graphicsDriver);
        panel.reset();lastFullVer=0;lastPlaybackVer=0;retryAt=GetTickCount64()+3000;
      }
    }
    store.Close();return 0;
  }
};
} // namespace EiemControlPanel
