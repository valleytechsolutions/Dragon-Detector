"""Check ordinary BLE advertisement catalogs and framing with deterministic input."""
import argparse
from pathlib import Path
import subprocess
import sys

parser = argparse.ArgumentParser()
parser.add_argument('--cxx')
parser.add_argument('--sanitize', action='store_true')
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
output = root / '.work' / ('ble-catalogs.exe' if sys.platform == 'win32' else 'ble-catalogs')
output.parent.mkdir(exist_ok=True)
compiler = [args.cxx] if args.cxx else [sys.executable, '-m', 'ziglang', 'c++']
flags = ['-O1', '-g', '-fsanitize=address,undefined', '-fno-omit-frame-pointer'] if args.sanitize else ['-O2']
subprocess.run(compiler + flags + ['-std=c++17', '-UNDEBUG', '-Wall', '-Wextra',
               '-I' + str(root / 'firmware/include'), str(root / 'tests/ble_catalogs_test.cpp'),
               str(root / 'firmware/src/attack_frames.cpp'), '-o', str(output)], check=True, cwd=root)
subprocess.run([str(output)], check=True, cwd=root)
