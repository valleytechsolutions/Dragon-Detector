"""Run production Wi-Fi join/clock code with a deterministic offline clock."""
import argparse, subprocess, sys
from pathlib import Path

root=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--driver',type=Path,default=root/'firmware/src/network_tools.cpp')
parser.add_argument('--cxx')
args=parser.parse_args()
driver=args.driver.read_text(encoding='utf-8')
def function(signature):
    start=driver.index(signature);end=driver.index('{',start)+1;depth=1
    while depth:
        depth+=(driver[end]=='{')-(driver[end]=='}');end+=1
    return driver[start:end]
names=('void networkStop(','static bool connectProfile(','bool requestTime(','void finishTime(','void networkLoop(')
production='\n'.join(function(name) for name in names)
source=(root/'tests/network_clock_test.cpp').read_text(encoding='utf-8').replace('// PRODUCTION_FUNCTIONS',production)
work=root/'.work/network-clock-tests';work.mkdir(parents=True,exist_ok=True)
cpp=work/'network_clock.cpp';cpp.write_text(source,encoding='utf-8')
compiler=[args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
for board,minimum in [('BOARD_AMOLED_175C',18000),('BOARD_AMOLED_175',18000),('BOARD_WAVESHARE_185B',18000),('BOARD_WAVESHARE_143C',18000),('BOARD_WAVESHARE_206',18000),('BOARD_WAVESHARE_P4_KNOB',18000),('BOARD_STOPWATCH',35000)]:
    exe=work/(board+'.exe')
    subprocess.run(compiler+['-std=c++17','-O1','-UNDEBUG','-I'+str(root/'firmware/include'),'-D'+board,'-DEXPECTED_MINIMUM='+str(minimum),str(cpp),'-o',str(exe)],cwd=root,check=True)
    subprocess.run([str(exe)],check=True)
    print('PASS production clock recovery:',board,flush=True)
