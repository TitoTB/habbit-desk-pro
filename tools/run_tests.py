"""Run portable Python and JavaScript checks without connecting to a device."""
from pathlib import Path
import subprocess
import sys

root = Path(__file__).resolve().parents[1]
subprocess.run([sys.executable, '-m', 'unittest', 'discover', '-s', 'tests', '-p', 'test_*.py'], cwd=root, check=True)
for path in sorted((root / 'custom_components/habbit_desk_pro/frontend').rglob('*.js')):
    subprocess.run(['node', '--check', str(path)], cwd=root, check=True)
for path in sorted((root / 'tests').glob('test_*.mjs')):
    subprocess.run(['node', str(path)], cwd=root, check=True)
print('Portable Python and JavaScript checks passed. No device contacted.')
