from pathlib import Path
import os,subprocess
root=Path(__file__).resolve().parents[1];output=root/'build/artwork-worker-tests';output.mkdir(parents=True,exist_ok=True)
env=dict(os.environ,ZIG_GLOBAL_CACHE_DIR=str(root/'build/native-widget-clipping/zig-cache'))
base=[str(root/'build/native-toolchain/ziglang/zig.exe'),'c++','-std=c++17','-O1','-I'+str(root/'tests/native/artwork/stubs'),'-I'+str(root/'firmware/components/habbit_artwork')]
for name,sources in [('policy',['tests/native/artwork/test_artwork_policy.cpp']),('worker',['tests/native/artwork/test_artwork_worker.cpp','firmware/components/habbit_artwork/habbit_artwork.cpp'])]:
 binary=output/(name+'.exe');subprocess.run(base+[str(root/s) for s in sources]+['-o',str(binary)],check=True,cwd=root,env=env)
 subprocess.run([str(binary)],check=True,cwd=root,env=env,timeout=60)
