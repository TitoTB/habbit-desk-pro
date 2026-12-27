"""Build the USB installer site from the public, credential-free Tab5 profiles."""

import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
PACKAGE = ROOT / "custom_components" / "habbit_desk_pro"
PANELS = ("st7121", "ili9881c")
PROFILES = tuple(panel + suffix for panel in PANELS for suffix in ("", "-es"))
SITE_FILES = (
    "index.html", "install.css", "install.js", "profiles.js", "model-picker.css",
    "tab5-model.jpg", "usb-device.js", "setup-theme.css",
)


def build(profile, version):
    source = f"firmware/tab5-usb-{profile}.yaml"
    subprocess.run(
        [sys.executable, "-m", "esphome", "--substitution", "habbit_firmware_version", version, "compile", source],
        cwd=ROOT, check=True,
    )
    directory = ROOT / "firmware" / ".esphome" / "build" / f"habbit-usb-{profile}" / "build"
    return directory / "firmware.factory.bin", directory / "firmware.ota.bin"


def verify_factory_image(profile, binary):
    # ESPHome pads the merged file to flash offset 0. The P4 bootloader is at 0x2000.
    with binary.open("rb") as stream:
        stream.seek(0x2000)
        header = stream.read(24)
        if len(header) != 24 or header[0] != 0xE9 or int.from_bytes(header[12:14], "little") != 18:
            raise ValueError(f"{profile}: expected an ESP32-P4 bootloader at offset 0x2000")


def stage_site(output, binaries, version):
    for profile, (factory, ota) in binaries.items():
        verify_factory_image(profile, factory)
        with ota.open("rb") as stream:
            header = stream.read(24)
        if len(header) != 24 or header[0] != 0xE9 or int.from_bytes(header[12:14], "little") != 18:
            raise ValueError(f"{profile}: expected an ESP32-P4 OTA application at offset 0")
    output.mkdir(parents=True)
    for filename in SITE_FILES:
        shutil.copyfile(PACKAGE / "frontend" / "usb" / filename, output / filename)
    shutil.copyfile(PACKAGE / "brand" / "icon.png", output / "brand-icon.png")
    notices = output / "notices"
    notices.mkdir()
    for filename in ("LICENSE", "ARTWORK-LICENSE.md", "THIRD_PARTY_NOTICES.md"):
        shutil.copyfile(ROOT / filename, notices / filename)
    for pattern in ("*-OFL.txt", "*-LICENSE.txt", "*-NOTICE.txt"):
        for notice in (ROOT / "firmware" / "assets").glob(pattern):
            shutil.copyfile(notice, notices / notice.name)
    for profile, (factory, ota) in binaries.items():
        directory = output / "firmware" / profile
        directory.mkdir(parents=True)
        with factory.open("rb") as stream:
            digest = hashlib.file_digest(stream, "sha256").hexdigest()
        factory_filename = f"habbit-{profile}-{digest[:16]}.factory.bin"
        shutil.copyfile(factory, directory / factory_filename)
        with ota.open("rb") as stream:
            ota_digest = hashlib.file_digest(stream, "md5").hexdigest()
        ota_filename = f"habbit-{profile}-{ota_digest[:16]}.ota.bin"
        shutil.copyfile(ota, directory / ota_filename)
        manifest = {
            "name": f"Habbit Desk PRO ({profile})",
            "version": version,
            "home_assistant_domain": "esphome",
            "new_install_prompt_erase": True,
            "builds": [{
                "chipFamily": "ESP32-P4",
                "parts": [{"path": factory_filename, "offset": 0}],
                "ota": {"path": ota_filename, "md5": ota_digest},
            }],
        }
        (directory / "manifest.json").write_text(json.dumps(manifest, indent=2) + "\n", encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("output", type=Path, help="New directory for the static site")
    parser.add_argument("--profile", choices=PROFILES, action="append", help="Build just these profiles for local testing")
    args = parser.parse_args()
    if args.output.exists():
        parser.error("output must be a new directory")
    version = json.loads((PACKAGE / "manifest.json").read_text(encoding="utf-8"))["version"]
    binaries = {profile: build(profile, version) for profile in dict.fromkeys(args.profile or PROFILES)}
    stage_site(args.output, binaries, version)


if __name__ == "__main__":
    main()
