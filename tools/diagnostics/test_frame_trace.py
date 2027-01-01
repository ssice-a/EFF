"""Compile the real split-TU frame journal with a deterministic clock (MSVC)."""
import csv
import io
import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
PRE = r'''
#define NOMINMAX
#include <windows.h>
extern thread_local long long clockTicks;
inline BOOL ClockForTest(LARGE_INTEGER* t) { t->QuadPart=clockTicks;return TRUE; }
#define QueryPerformanceCounter ClockForTest
#include "eiem_frame_trace.h"
#undef QueryPerformanceCounter
using namespace EiemFrameTrace;
'''
OTHER = PRE + r'''
void prepare(){
  Span section(Kind::Prepare,0xabc);
  {Span wait(Kind::PrepareWait);clockTicks+=2000;}
  {Span discovery(Kind::PrepDiscovery);clockTicks+=3000;}
  {Span native(Kind::NativePrepare,44);clockTicks+=4000;
    for(auto k:{Kind::PrepLayout,Kind::PrepCompose,Kind::PrepCarrier,Kind::PrepMatch,
                Kind::PrepMaterials,Kind::PrepConsumer,Kind::PrepCommit,Kind::PrepView}){
      Span phase(k,44);clockTicks+=2000;
    }
  }
  {Span isolate(Kind::PrepIsolate);clockTicks+=4000;}
  clockTicks+=1000;
}
'''
CASE = PRE + r'''
#include <iostream>
#include <cstdarg>
#include <thread>
#include <stdexcept>
thread_local long long clockTicks=1000000;
void prepare();
std::vector<std::string> messages;
void logLine(const char* fmt, ...){
  char text[4096];va_list ap;va_start(ap,fmt);
  int n=vsnprintf(text,sizeof(text),fmt,ap);va_end(ap);
  if(n<0||n>=sizeof(text))throw std::runtime_error("format overflow");
  messages.emplace_back(text);
}
void expect(bool ok,const char* name){
  std::cout<<(ok?"PASS ":"FAIL ")<<name<<"\n";
  if(!ok)std::exit(1);
}
void boundary(int frame,bool hidden=false,bool loading=false,bool video=false) {
  Boundary(frame,clockTicks,1000000,clockTicks/1000,hidden,loading,video,logLine);
  Focused(true);
}
int main() {
  std::cout << std::unitbuf;
  prepare();
  boundary(70);boundary(70);
  expect(journal.size==0&&messages.empty(),"warmup and duplicate ignored");
  clockTicks+=5000;
  {Span body(Kind::Runtime);
    prepare();
    {Span free(Kind::Reclaim,0xdef);Reclaimed(3,9000);clockTicks+=4000;}
    clockTicks+=1000;
  }
  std::thread worker([]{prepare();Reclaimed(8,80000);});worker.join();
  clockTicks+=10000;
  boundary(73);
  auto r=journal.Copy().back();
  expect(r.frame==70 && r.next==73 && r.wall==50. && r.covered==35. && r.other==15.,
         "actual skipped IDs and unattributed wall time");
  expect(r.self[Index(Kind::Runtime)]==1 && r.self[Index(Kind::Prepare)]==1 && r.self[Index(Kind::PrepareWait)]==2 &&
         r.self[Index(Kind::NativePrepare)]==4 && r.calls[Index(Kind::Prepare)]==1 &&
         r.self[Index(Kind::PrepDiscovery)]==3 && r.self[Index(Kind::PrepIsolate)]==4 &&
         r.self[Index(Kind::PrepConsumer)]==2 && r.self[Index(Kind::PrepView)]==2,
         "no worker or nested double count across translation units");
  expect(r.views==3 && r.viewBytes==9000 && r.slowKey==0xabc && r.slowMs==30 && r.slowOffset==5,
         "view volume, inclusive peak and offset");
  expect(messages.size()==1 && messages[0].find("prepCarrier=2.000/1")!=std::string::npos,
         "normal diagnostic log includes stage times");
  std::cout<<messages[0]<<"\n";
  {
    Span capture(Kind::Capture);
    clockTicks+=3000;
    {Span snap(Kind::Snapshot);clockTicks+=2000;boundary(74);clockTicks+=1000;}
    {Span original(Kind::NativeMatrices);clockTicks+=500;}
    {Span matrices(Kind::Matrices);clockTicks+=1000;}
  }
  {Span release(Kind::Release);clockTicks+=500;}
  Committed(true,true);Focused(false);
  clockTicks+=2000;
  boundary(75,true,false,true);
  auto a=journal.Copy();
  expect(a[1].self[Index(Kind::Capture)]==3&&a[1].self[Index(Kind::Snapshot)]==2&&
         a[2].self[Index(Kind::Snapshot)]==1&&a[2].calls[Index(Kind::Capture)]==1&&
         a[2].covered==3&&a[2].other==2&&a[2].self[Index(Kind::NativeMatrices)]==.5,"span split at callback-driven frame boundary");
  expect(a[2].hidden&&a[2].transition&&a[2].loading&&a[2].video&&!a[2].focused,
         "F11 and loading/video/focus flags");
  try{Span fx(Kind::EffectCreate);clockTicks+=17000;throw 1;}catch(int){}
  boundary(76,true);
  expect(!cursor.top && journal.Copy().back().self[Index(Kind::EffectCreate)]==17,
         "exception drains scope and reports isolated 15 ms event");
  std::cout<<"CSV-BEGIN\n"<<Csv()<<"CSV-END\n";
  AcquireSRWLockShared(&journal.lock);clockTicks+=1000;boundary(77);ReleaseSRWLockShared(&journal.lock);
  expect(journal.missed==1&&journal.size==4,"export contention never blocks writer");
  // Loading holds the adaptive baseline fixed: isolate rate limiting here.
  for(int i=78;i<90;++i){clockTicks+=(i==86?99000:60000);boundary(i,false,true);}
  expect(messages.size()==4,"diagnostic rate limit");
  clockTicks+=1000000;boundary(90);
  expect(messages.size()==6 && messages[4].find("wallMs=99.000")!=std::string::npos &&
         messages[4].find("suppressed=10")!=std::string::npos,"largest excess frame retained");
  for(int i=91;i<=91+int(Capacity);++i){clockTicks+=8000;boundary(i);}
  auto rows=journal.Copy();
  expect(rows.size()==Capacity && rows.front().frame==91 && rows.back().next==91+int(Capacity),
         "bounded export, chronological wrap");
  return 0;
}
'''
BENCH = r'''
#define NOMINMAX
#include "eiem_frame_trace.h"
#include <iostream>
#include <algorithm>
using namespace EiemFrameTrace;
int main() {
  LARGE_INTEGER f; QueryPerformanceFrequency(&f);
  unsigned long frame=0;
  double times[9]{};
  for(auto& sample:times){
    const auto start=Now();
    for(int i=0;i<100000;++i){
      Boundary(++frame,Now(),f.QuadPart,GetTickCount64(),false,false,false,[](const char*,auto...){});
      Span root(Kind::Runtime);Focused(true);
      for(auto k:{Kind::Commit,Kind::Lod,Kind::Input,Kind::Animation,Kind::Material,Kind::Shapes,
                  Kind::Surface,Kind::Post,Kind::Cloth}){Span section(k);}
    }
    sample=double(Now()-start)*10/f.QuadPart;
  }
  std::sort(times,times+9);
  std::cout<<"BENCH journal_and_10_scopes_us median="<<times[4]<<" min="<<times[0]<<" max="<<times[8]<<"\n";
  return journal.size==Capacity ? 0:1;
}
'''


def main():
    vswhere = Path(os.environ["ProgramFiles(x86)"]) / "Microsoft Visual Studio/Installer/vswhere.exe"
    vs = subprocess.check_output(
        [vswhere, "-latest", "-products", "*", "-requires", "Microsoft.VisualStudio.Component.VC.Tools.x86.x64",
         "-property", "installationPath"], text=True).strip()
    vc = Path(vs) / "VC/Auxiliary/Build/vcvars64.bat"
    with TemporaryDirectory() as tmp:
        p = Path(tmp)
        for name, code in [('main', CASE), ('other', OTHER), ('bench', BENCH)]:
            (p / (name+'.cpp')).write_text(code, encoding='utf8')
        cmd = (f'call "{vc}" >nul && cl /nologo /utf-8 /EHsc /O2 /std:c++17 /MT /I"{ROOT / "src"}" '
               f'main.cpp other.cpp /Fecheck.exe && cl /nologo /utf-8 /EHsc /O2 /std:c++17 /MT '
               f'/I"{ROOT / "src"}" bench.cpp /Febench.exe')
        subprocess.run('cmd.exe /d /s /c "' + cmd + '"', cwd=tmp, check=True)
        result = subprocess.run([p / 'check.exe'], cwd=tmp, capture_output=True, text=True, timeout=20)
        print(result.stdout, result.stderr, flush=True)
        result.check_returncode()
        tab = result.stdout.split('CSV-BEGIN\n', 1)[1].split('CSV-END', 1)[0]
        rows = list(csv.DictReader(io.StringIO(tab)))
        assert len(rows) == 4 and all(None not in r and None not in r.values() for r in rows)
        from analyze_frame_trace import summary
        (p / 'frames.csv').write_text(tab, encoding='utf8')
        (p / 'frames.log').write_text(result.stdout, encoding='utf8')
        for path in [p / 'frames.csv', p / 'frames.log']:
            first = next(r for r in summary(path)['worst'] if r['key'] == '0000000000000ABC')
            assert first['preparationMs'] == 28 and first['prepareWaitMs'] == 2
        print('PASS preparation sub-stages reconcile, with separate wait time', flush=True)
        assert rows[0]['key'] == '0000000000000ABC' and rows[2]['captureCalls']=='1'
        for r in rows:
            assert abs(float(r['coveredMs']) + float(r['otherMs']) - float(r['wallMs'])) < .001
        print('PASS CSV schema, logical key and disjoint totals', flush=True)
        subprocess.run([p / 'bench.exe'], cwd=tmp, check=True, timeout=30)


if __name__ == '__main__':
    main()
