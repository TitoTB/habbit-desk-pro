"""Exercise audio-start gating without a microphone, speaker or device connection."""
from pathlib import Path
import os,subprocess

root=Path(__file__).resolve().parents[1]
output=root/'build/assist-audio-gate-tests'
output.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'build/native-widget-clipping/zig-cache'))
subprocess.run([str(root/'build/native-toolchain/ziglang/zig.exe'),'c++','-std=c++17','-O1',
    '-I'+str(root/'firmware/components/habbit_runtime'),str(root/'tests/native/test_assist_audio_gate.cpp'),
    '-o',str(output/'test_assist_audio_gate.exe')],check=True,cwd=root,env=env)
subprocess.run([str(output/'test_assist_audio_gate.exe')],check=True,cwd=root,env=env)
