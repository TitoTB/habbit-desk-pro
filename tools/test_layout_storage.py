"""Run the storage regression without connecting to or modifying the Tab5."""
import argparse
import os
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--compiler', type=Path, default=root / 'build/native-toolchain/ziglang/zig.exe')
args = parser.parse_args()
out = root / 'build/layout-storage-tests'
out.mkdir(parents=True, exist_ok=True)
fixture = root / 'tests/native/layout_storage'
component = root / 'firmware/components/habbit_runtime'
env = dict(os.environ, ZIG_GLOBAL_CACHE_DIR=str(root / 'build/native-widget-clipping/zig-cache'))
command = [str(args.compiler)]
if args.compiler.stem == 'zig':
    command += ['cc']
command += ['-std=c++17', '-O1', '-nostdinc++', '-fno-exceptions', '-fno-rtti',
            '-I' + str(fixture / 'stubs'), '-I' + str(component),
            str(fixture / 'test_layout_storage.cpp'), str(component / 'layout_storage.cpp'),
            '-o', str(out / 'test_layout_storage.exe')]
subprocess.run(command, check=True, env=env)
subprocess.run([str(out / 'test_layout_storage.exe')], check=True, env=env)
