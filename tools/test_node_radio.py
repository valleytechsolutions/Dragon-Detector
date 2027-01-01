"""Build and run the node radio adapter of every board but the P4 Knob against a
simulated radio (tests/node_radio_test.cpp). Install ziglang, or pass --cxx g++."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser();parser.add_argument('--cxx');args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
with TemporaryDirectory(prefix='dd-node-radio-') as directory:
    binary = Path(directory)/('node-radio.exe' if sys.platform=='win32' else 'node-radio')
    subprocess.run(compiler+['-std=c++17','-O1','-UNDEBUG','-I'+str(root/'firmware/include'),'-I'+str(root/'lib/opendroneid/src'),
                             str(root/'tests/node_radio_test.cpp'),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
