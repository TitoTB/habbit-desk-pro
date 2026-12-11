"""Build the four bundled clock subsets from the official Google Fonts files.

Downloads are cached in build/. Keep the source OFL notices in firmware/assets.
Only clock glyphs are distributed; derivative subsets have distinct font names.
"""
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

ROOT = Path(__file__).resolve().parents[1]
FONTS = (
    ("Outfit", "Medium", 500, "Outfit-variable.ttf"),
    ("Figtree", "Regular", 400, "Figtree-variable.ttf"),
    ("SpaceGrotesk", "Medium", 500, "SpaceGrotesk-variable.ttf"),
    ("Rajdhani", "Medium", 500, "Rajdhani-Medium.ttf"),
)


def main():
    for family, style, weight, source in FONTS:
        font = TTFont(ROOT / "build" / source)
        options = subset.Options()
        options.layout_features = []
        options.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14, 16, 17]
        sub = subset.Subsetter(options=options)
        sub.populate(text="0123456789:-")
        sub.subset(font)
        if "fvar" in font:
            instantiateVariableFont(font, {"wght": weight}, inplace=True)
        derivative = f"Habbit Clock {family}"
        ps_name = f"HabbitClock{family}-{style}"
        names = {1: derivative, 2: style, 3: ps_name, 4: f"{derivative} {style}",
                 6: ps_name, 16: derivative, 17: style}
        for platform, encoding, language in ((3, 1, 0x409), (1, 0, 0)):
            for name_id, value in names.items():
                font["name"].setName(value, name_id, platform, encoding, language)
        output = ROOT / "firmware/assets" / f"Clock-{family}-{style}.ttf"
        font.save(output)
        units = font["head"].unitsPerEm
        cmap = font.getBestCmap()
        widest = max(sum(font["hmtx"][cmap[ord(c)]][0] for c in text)
                     for text in ("23:59", "12:59", "08:08", "00:00")) * 144 / units
        print(f"{family} {weight}: {output.stat().st_size} bytes; widest sample {widest:.1f}px")


if __name__ == "__main__":
    main()
