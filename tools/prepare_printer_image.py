"""Normalize a supplied transparent printer cutout to the shared detail canvas."""
import argparse
from pathlib import Path
from PIL import Image, ImageOps


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--crop", type=int, nargs=4, required=True, metavar=("LEFT", "TOP", "RIGHT", "BOTTOM"))
    args = parser.parse_args()
    with Image.open(args.source) as source:
        left, top, right, bottom = args.crop
        if not (0 <= left < right <= source.width and 0 <= top < bottom <= source.height):
            parser.error("The crop must stay inside the supplied image")
        # Match the Bambu P2S visible envelope without stretching either model.
        printer = ImageOps.contain(source.convert("RGBA").crop(args.crop), (422, 544), Image.Resampling.LANCZOS)
    canvas = Image.new("RGBA", (700, 700))
    canvas.alpha_composite(printer, (138 + (422-printer.width)//2, 644-printer.height))
    args.destination.parent.mkdir(parents=True, exist_ok=True)
    canvas.save(args.destination, optimize=True)
    print(f"{args.destination}: 700x700, printer {printer.width}x{printer.height}")


if __name__ == "__main__":
    main()
