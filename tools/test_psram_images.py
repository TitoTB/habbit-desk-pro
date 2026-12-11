"""Exercise the actual copy/cache class with a pinned-SDK-shaped Image stub."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
output=root/'build/psram-image-tests';output.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'build/native-widget-clipping/zig-cache'))
subprocess.run([str(root/'build/native-toolchain/ziglang/zig.exe'),'c++','-std=c++17','-O1',
 '-I'+str(root/'tests/native/psram_image/stubs'),'-I'+str(root/'firmware/components/habbit_runtime'),
 str(root/'tests/native/psram_image/test_psram_image.cpp'),'-o',str(output/'test_psram_image.exe')],check=True,cwd=root,env=env)
subprocess.run([str(output/'test_psram_image.exe')],check=True,cwd=root,env=env)
