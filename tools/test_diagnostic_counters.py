"""Exercise the firmware's diagnostic bookkeeping without touching hardware."""
from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1]
output=root/'build/diagnostic-counter-tests';output.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'build/native-widget-clipping/zig-cache'))
subprocess.run([str(root/'build/native-toolchain/ziglang/zig.exe'),'c++','-std=c++17','-O1',
 '-I'+str(root/'firmware/components/habbit_runtime'),str(root/'tests/native/test_diagnostic_counters.cpp'),
 '-o',str(output/'test_diagnostic_counters.exe')],check=True,cwd=root,env=env)
subprocess.run([str(output/'test_diagnostic_counters.exe')],check=True,cwd=root,env=env)
