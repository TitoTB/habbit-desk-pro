"""Run the climate feedback regression without connecting to any device."""
from pathlib import Path
import os
import subprocess

root=Path(__file__).resolve().parents[1]
output=root/'build/pending-climate-mode-tests'
output.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'build/native-widget-clipping/zig-cache'))
subprocess.run([str(root/'build/native-toolchain/ziglang/zig.exe'),'c++','-std=c++17','-O1',
 '-I'+str(root/'firmware/components/habbit_runtime'),str(root/'tests/native/test_pending_climate_mode.cpp'),
 '-o',str(output/'test_pending_climate_mode.exe')],check=True,cwd=root,env=env)
subprocess.run([str(output/'test_pending_climate_mode.exe')],check=True,cwd=root,env=env)
