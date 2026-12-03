"""Build the already-vendored Helix decoder for the 2.06 media player."""
from pathlib import Path
Import("env")
root = Path(env.subst("$PROJECT_DIR"))
source = root / "hardware/spotpear/lib/ESP8266Audio/src/libhelix-mp3"
env.Append(CPPPATH=[str(source)])
decoder = env.Clone()
decoder.Append(CCFLAGS=["-include", str(root / "firmware/include/p4_mp3_alloc.h")])
env.Append(LIBS=[decoder.BuildLibrary("$BUILD_DIR/dragon-mp3", str(source))])
