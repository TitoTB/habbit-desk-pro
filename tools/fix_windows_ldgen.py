"""Work around cmd.exe's line limit in a generated CMake ldgen batch file.

Only edits generated files under this project's firmware/.esphome/build tree.
Run after the first Windows build reports ldgen.py receiving shell operators,
then repeat the ESPHome compile command. Not needed in HA Device Builder/Linux.
"""
import ctypes
import argparse
import json
from pathlib import Path
import sys

from build_usb_installer import PROFILES


def main():
    if sys.platform != "win32":
        raise SystemExit("Esta correccion solo se aplica a Windows")
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("build_name", nargs="?", default="habbit-desk-pro",
                        choices=["habbit-desk-pro", "habbit-tab5-test", "habbit-tab5-test-es",
                                 "habbit-tab5-ili9881c", "habbit-tab5-ili9881c-es",
                                 *(f"habbit-usb-{profile}" for profile in PROFILES)])
    options = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    build = root / "firmware" / ".esphome" / "build" / options.build_name / "build"
    split = ctypes.windll.shell32.CommandLineToArgvW
    split.argtypes = [ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_int)]
    split.restype = ctypes.POINTER(ctypes.c_wchar_p)
    fixed = 0
    for batch in (build / "CMakeFiles").glob("sections.ld-*.bat"):
        text = batch.read_text(encoding="utf-8")
        line = next((line for line in text.splitlines() if "ldgen.py" in line), None)
        if line is None:
            continue
        command = line.partition(" || ")[0]
        count = ctypes.c_int()
        argv = split(command, ctypes.byref(count))
        if not argv:
            raise RuntimeError("No se pudo interpretar el comando generado")
        args = [argv[i] for i in range(count.value)]
        ctypes.windll.kernel32.LocalFree(ctypes.cast(argv, ctypes.c_void_p))
        if len(args) < 2 or not args[1].endswith("ldgen.py"):
            raise RuntimeError("Comando de enlace inesperado; no se modifica")
        # Python's direct CreateProcess call supports a longer command than cmd.exe.
        if len(command) >= 30000:
            raise RuntimeError("Comando demasiado largo incluso para CreateProcess")
        config = batch.with_suffix(".args.json")
        runner = batch.with_suffix(".runner.py")
        config.write_text(json.dumps({"args": args, "cwd": str(build)}), encoding="utf-8")
        runner.write_text(
            "import json, subprocess, sys\n"
            "from pathlib import Path\n"
            f"data = json.loads(Path({str(config)!r}).read_text(encoding='utf-8'))\n"
            "sys.exit(subprocess.run(data['args'], cwd=data['cwd']).returncode)\n",
            encoding="utf-8",
        )
        backup = batch.with_suffix(".bat.original")
        if not backup.exists():
            backup.write_text(text, encoding="utf-8")
        batch.write_text(
            f'@echo off\n"{args[0]}" "{runner}"\nexit /b %errorlevel%\n',
            encoding="utf-8",
        )
        fixed += 1
    print(f"Comandos ldgen corregidos: {fixed}. Repite la compilacion de ESPHome.")


if __name__ == "__main__":
    main()
