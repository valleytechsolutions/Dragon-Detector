"""Build and execute the actual P4 node adapter against a simulated radio, and the
node session (node_mode.cpp) as the P4 Knob builds it."""
from pathlib import Path
from tempfile import TemporaryDirectory
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
with TemporaryDirectory(prefix='dd-p4-node-') as directory:
    binary = Path(directory)/'test.exe'
    subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-UNDEBUG',
                    '-I'+str(root/'firmware/include'),str(root/'tests/p4_node_radio_test.cpp'),
                    '-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
    # node_mode_test.cpp declares what the Arduino and ESP-IDF headers would, as in tools/test_core.py.
    stubs = Path(directory)/'stubs';(stubs/'mbedtls').mkdir(parents=True)
    for name in ['Arduino.h','Preferences.h','app.h','recon.h','recipes.h','missions.h','ble_lab.h','wardrive.h',
                 'wardrive_upload.h','bluejay.h','esp_system.h','esp_heap_caps.h','mbedtls/sha256.h']:
        (stubs/name).write_text('#pragma once\n')
    session = Path(directory)/'session.exe'
    subprocess.run([sys.executable,'-m','ziglang','c++','-std=c++17','-UNDEBUG','-DBOARD_WAVESHARE_P4_KNOB',
                    '-I'+str(stubs),'-I'+str(root/'firmware/include'),str(root/'tests/node_mode_test.cpp'),
                    '-o',str(session)],check=True)
    subprocess.run([str(session)],check=True)
