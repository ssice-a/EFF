"""MSVC regression tests for F10 validation, collider space and renderer restore sources."""
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]


def block(header, first, end):
    data = (ROOT / 'src' / (header + '.h')).read_text(encoding='utf8')
    offset = data.index(first)
    return data[offset:data.index(end, offset)]


def program():
    return r'''
#include <algorithm>
#include <array>
#include <atomic>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cctype>
#include <string_view>
#include <filesystem>
#include <iostream>
#include <map>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

struct Catalog {
    std::filesystem::path root{"mod"};
    const auto& Root() const { return root; }
};
struct Author { Catalog* catalog; };
struct Snapshot { std::map<std::string, std::string> files; };
struct InstalledGeneration {
    std::map<int,Snapshot> snapshot;
    std::map<int,Author*> authors;
};
namespace EiemDemandGenerationDiff {
const auto caller = std::this_thread::get_id();
std::atomic<bool> claimed{false};
int mode;
bool FileMatchesFingerprint(const std::filesystem::path& path, const std::string& expected) {
    assert(path.filename().string()==expected);
    if (mode && caller!=std::this_thread::get_id() && !claimed.exchange(true)) {
        std::this_thread::sleep_for(std::chrono::milliseconds(80));
        if (mode==2) throw std::runtime_error("read failure");
        return false;
    }
    if (mode && caller==std::this_thread::get_id() && !claimed)
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    return true;
}
}
''' + block('eiem_entry_demand_loading_probe', 'bool InstalledGenerationFilesUnchanged(', 'bool SameTargetDeclarations(') + r'''
void reload() {
    using namespace EiemDemandGenerationDiff;
    Catalog catalog;
    Author author{&catalog};
    InstalledGeneration gen;
    gen.snapshot[1] = {};
    assert(!InstalledGenerationFilesUnchanged(gen));
    gen.authors[1] = &author;
    for (int n : {64,65,128}) {
        auto& files=gen.snapshot[1].files;
        for (int i=0;i<n;++i) files[std::to_string(i)]=std::to_string(i);
        mode=0;
        assert(InstalledGenerationFilesUnchanged(gen));
        if (n==64 || std::thread::hardware_concurrency()<2) continue;
        for (mode=1;mode<=2;++mode) {
            claimed=false;
            assert(!InstalledGenerationFilesUnchanged(gen));
            assert(claimed);
        }
    }
    std::cout << "PASS F10 snapshot (64/65/128), hw=" << std::thread::hardware_concurrency() << "\n";
}

struct Matrix4x4 { float m[16]{}; };
using V=std::array<float,3>;
''' + block('eiem_entry_global_cloth', 'std::array<float,4> QuatFromToY(', 'void* MatchColliderBone(') + r'''
bool capsule(Matrix4x4 inverse,V pA,V pB,float a,float b,V& localPos,float& span) {
    struct {float extendA,extendB;} def{a,b};
    std::array<float,4> localRot;
    V center;
    int direction;
    bool alignedOnCenter,reverseDir;
    do {
''' + block('eiem_entry_global_cloth','const std::array<float,3> wDiff{','    }else if(def.rotation') + r'''
        assert(alignedOnCenter && !reverseDir && direction==1);
        assert(std::abs(localRot[3]*localRot[3]*2-1-dy)<0.0001f);
        return true;
    } while(false);
    return false;
}
void geometry() {
    V pos;
    float span;
    Matrix4x4 tr{};
    V a{10,5,2}, b{-2,11,2};
    assert(!capsule(tr,a,b,0,0,pos,span));
    // Inverse of 90 degree Z rotation after scale (2,3,-4).
    tr.m[4]=0.5f; tr.m[1]=-1.f/3; tr.m[10]=-0.25f; tr.m[12]=57;
    assert(capsule(tr,a,b,0,0,pos,span));
    assert(span==5 && pos[0]==1.5f && pos[1]==2 && pos[2]==0);
    assert(capsule(tr,a,{10,5,10},1,3,pos,span));
    assert(span==6 && pos[2]==-2);
    assert(!capsule(tr,a,a,0,0,pos,span));
    tr.m[4]=NAN;
    assert(!capsule(tr,a,b,0,0,pos,span));
    std::cout << "PASS capsule rotation, scale, mirror, extension and degenerate input\n";
}

struct Ref { void* value; void* Get() const {return value;} };
struct RendererRecord {
    bool helperInitDetached=false, retiring=false, retiredIntentOnly=false;
    struct {bool gameReplacingSlot0=false,externalMaterialOverride=false; Ref slot0Material{};} native;
    struct {Ref switchMaterial;} layer0;
};
int deadSentinel=0;
namespace UnityApi { bool Alive(void* p) {return p!=nullptr && p!=&deadSentinel;} }
struct {bool bound=true; int infoSourceMatsField=1, infoSourceMatsPersistentField=2;} gameMatCtrl;
void* ResolveGameRendererInfo(void* r) {return r;}
void il2cpp_field_get_value(void* info,int n,void** out) { *out=static_cast<void**>(info)[n-1]; }
int writes;
void* ReadMaterialSlot0(void* arr) {
    return *static_cast<void**>(arr);
}
void WriteMaterialSlot0(void* arr,void* mat) {
    auto& slot=*static_cast<void**>(arr);
    if (slot!=mat) {slot=mat; ++writes;}
}
''' + block('eiem_entry_renderer_compositor', 'inline void SyncGameRendererInfoSourceSlot0(', 'inline bool IsGameReplacingMaterial(') + r'''
void restores() {
    int old=0,selected=1;
    void* src=&old;
    void* persistent=&old;
    void* r[2]{&src,&persistent};
    RendererRecord rec{};
    rec.layer0.switchMaterial={&selected};
    ReconcileSwitchSource(r,rec);
    assert(src==&selected && persistent==&selected && writes==2);
    persistent=&old;
    ReconcileSwitchSource(r,rec);
    ReconcileSwitchSource(r,rec);
    assert(persistent==&selected && writes==3);
    src=&old;
    for (bool* skip : {&rec.helperInitDetached,&rec.retiring,&rec.retiredIntentOnly,
                       &rec.native.gameReplacingSlot0,&rec.native.externalMaterialOverride}) {
        *skip=true;
        ReconcileSwitchSource(r,rec);
        assert(src==&old && writes==3);
        *skip=false;
    }
    r[1]=r[0];
    ReconcileSwitchSource(r,rec);
    assert(src==&selected && writes==4);
    // Non-switch renderer: stale/destroyed sourceMaterials[0] self-heals to native.slot0Material.
    RendererRecord nonSwitch{};
    int liveNative=2;
    nonSwitch.native.slot0Material={&liveNative};
    src=nullptr;
    persistent=&old;
    r[0]=&src; r[1]=&persistent;
    ReconcileSwitchSource(r,nonSwitch);
    assert(src==nullptr && writes==4); // null slot0 does not falsely heal
    src=&deadSentinel;
    persistent=&deadSentinel;
    ReconcileSwitchSource(r,nonSwitch);
    assert(src==&liveNative && persistent==&liveNative && writes==6);
    std::cout << "PASS renderer restore arrays, repeat, alias and ownership exclusions\n";
}

''' + block('eiem_native_input', 'inline std::string SerializedAssetCabKey(', 'inline std::string SerializedObjectName(') + \
        block('eiem_demand_target_lookup', 'static bool GameBundleSourceKey(', 'static void MeshReferences(') + r'''
void builtins() {
    for (auto name : {"unity default resources", "Library/Unity Default Resources",
                      R"(Library\unity_builtin_extra)", "unity editor resources"})
        assert(!GameBundleSource(name));
    assert(GameBundleSource("CAB-11111111111111111111111111111111"));
    assert(GameBundleSource("MyUnity default resources"));
    std::cout << "PASS Unity builtin path and game CAB distinction\n";
}

namespace EiemDdsTexture {
''' + block('eiem_dds_texture', 'struct Layout {', 'inline bool NativeBaseSupported(') + r'''
}
std::mutex sharedQueryLogMutex;
''' + block('eiem_entry_demand_shared_inputs', 'bool WarnLargeSingleMip(', 'void* SubmitSharedInput(') + r'''
void textureWarning() {
    EiemDdsTexture::Layout layout;
    layout.mips=1;
    layout.bytes=32u*1024u*1024u-1;
    assert(!WarnLargeSingleMip(42,layout));
    ++layout.bytes;
    layout.mips=2;
    assert(!WarnLargeSingleMip(42,layout));
    layout.mips=1;
    assert(WarnLargeSingleMip(42,layout));
    assert(!WarnLargeSingleMip(42,layout));
    for (int i=0;i<63;++i) assert(WarnLargeSingleMip(100+i,layout));
    assert(!WarnLargeSingleMip(999,layout));
    std::cout << "PASS single mip size, repeated key and log cap\n";
}

int main() { reload(); geometry(); restores(); builtins(); textureWarning(); }
'''


def main():
    locator = Path(os.environ['ProgramFiles(x86)']) / 'Microsoft Visual Studio/Installer/vswhere.exe'
    vs = subprocess.check_output([locator, '-latest', '-products', '*', '-requires',
                                  'Microsoft.VisualStudio.Component.VC.Tools.x86.x64',
                                  '-property', 'installationPath'], text=True).strip()
    vcvars = Path(vs) / 'VC/Auxiliary/Build/vcvars64.bat'
    with TemporaryDirectory() as tmp:
        path = Path(tmp)
        (path / 'check.cpp').write_text(program(), encoding='utf8')
        cmd = f'call "{vcvars}" >nul && cl /nologo /utf-8 /EHsc /std:c++17 /MT check.cpp /Fecheck.exe'
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        subprocess.run([path / 'check.exe'], cwd=tmp, check=True)


if __name__ == '__main__':
    main()
