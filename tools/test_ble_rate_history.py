"""Test the analyzer's observation-rate model without a device or radio."""
import argparse
from pathlib import Path
import subprocess
import sys

parser=argparse.ArgumentParser()
parser.add_argument('--cxx')
args=parser.parse_args()
root=Path(__file__).resolve().parents[1]
output=root/'.work'/('ble-rate-history.exe' if sys.platform=='win32' else 'ble-rate-history')
output.parent.mkdir(exist_ok=True)
compiler=[args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
subprocess.run(compiler+['-std=c++17','-O2','-UNDEBUG','-I'+str(root/'firmware/include'),str(root/'tests/ble_rate_history_test.cpp'),'-o',str(output)],check=True,cwd=root)
subprocess.run([str(output)],check=True,cwd=root)
