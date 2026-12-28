"""Test ordinary BLE scheduling and production dispatch with fake time/I/O."""
from pathlib import Path
import argparse
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
work = root / '.work/ble-schedule-tests'
work.mkdir(parents=True, exist_ok=True)
driver = (root / 'firmware/src/recon.cpp').read_text(encoding='utf-8')
header = (root / 'firmware/include/recon_internal.h').read_text(encoding='utf-8')

def function(source, signature):
    start = source.index(signature)
    end = source.index('{', start) + 1
    depth = 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]

# Read only the catalog declaration; protocol builders are never linked.
definitions = function((root / 'firmware/src/attack_frames.cpp').read_text(encoding='utf-8'),
                       'const AttackDefinition attackDefinitions')
source = '#include "ble_schedule_fixture.h"\nnamespace dragon::tx {\n' + definitions + ';\n}\n'
source += function(header, 'struct Status ') + ';\nStatus status;\n'
source += (root / 'tests/ble_schedule_platform.h').read_text(encoding='utf-8')
active = driver[driver.index('bool start(AttackMode m,'):]
source += function(driver, 'static bleads::Format bleFormat(') + '\n'
for signature in ('void stop()', 'static bool sessionRunning(', 'static AttackMode scheduledBleMode(',
                  'static bool prepareBle(', 'static void tickBle('):
    source += function(active, signature) + '\n'
source += (root / 'tests/ble_schedule_cases.h').read_text(encoding='utf-8')
fixture = work / 'test.cpp'
fixture.write_text(source, encoding='utf-8')
exe = work / ('test.exe' if sys.platform == 'win32' else 'test')
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
subprocess.run([*compiler, '-std=c++17', '-O1', '-UNDEBUG', '-Wall', '-Wextra',
                '-I' + str(root / 'firmware/include'), '-I' + str(root / 'tests'), str(fixture), '-o', str(exe)], check=True, cwd=root)
subprocess.run([str(exe)], check=True, cwd=root)
tick = function(driver, 'static void tick(uint32_t now)')
assert tick.index('if(!sessionRunning(now))return;') < tick.index('if(ble){tickBle(now);return;}') < tick.index('1000/runRate')
assert 'delay(' not in function(driver, 'static void tickBle(')
assert 'delay(' not in function(driver, 'static bool prepareBle(')
print('PASS production BLE-only dispatch binding; no RF or device I/O')
