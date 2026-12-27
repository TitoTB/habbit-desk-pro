"""Build the compressed, two-pose image packs served to the Tab5."""

from pathlib import Path
import zlib

from PIL import Image

PACKAGE = Path(__file__).resolve().parents[1] / "custom_components/habbit_desk_pro"
MASCOTS = {
    "habbit_avocado": ("desk", 400),
    "homie": ("preview/homie", 296),
}


def build():
    output = PACKAGE / "mascots"
    output.mkdir(exist_ok=True)
    for mascot, (source, size) in MASCOTS.items():
        poses = []
        for pose in ("active", "idle"):
            with Image.open(PACKAGE / "frontend" / f"{source}-{pose}.png") as image:
                pixels = image.convert("RGBA").resize((size, size), Image.Resampling.LANCZOS)
                poses.append(pixels.tobytes("raw", "BGRA"))
        packed = zlib.compress(b"".join(poses), 9)
        (output / f"{mascot}.bgra.zlib").write_bytes(packed)


if __name__ == "__main__":
    build()
