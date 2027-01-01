"""Build and run the node radio adapter of every board but the P4 Knob against a
simulated radio (tests/node_radio_test.cpp), once as most boards and once as the
ESP-Mosaico. Install ziglang, or pass --cxx g++."""
from pathlib import Path
from tempfile import TemporaryDirectory
import argparse
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser();parser.add_argument('--cxx');args = parser.parse_args()
compiler = [args.cxx] if args.cxx else [sys.executable,'-m','ziglang','c++']
with TemporaryDirectory(prefix='dd-node-radio-') as directory:
    for name,defines in (('node-radio',[]),('node-radio-mosaico',['-DBOARD_ESP_MOSAICO'])):
        binary = Path(directory)/(name+'.exe' if sys.platform=='win32' else name)
        subprocess.run(compiler+['-std=c++17','-O1','-UNDEBUG',*defines,'-I'+str(root/'firmware/include'),'-I'+str(root/'lib/opendroneid/src'),
                                 str(root/'tests/node_radio_test.cpp'),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
