"""Build local badge font subsets from the cached official Google Fonts files."""
import json
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from build_clock_fonts import ROOT, FONTS


def main():
    text = "".join(chr(i) for i in range(32, 127)) + "áéíóúüñÁÉÍÓÚÜÑ¿¡°µ³²₂₃Ω"
    entries = []
    for family, style, weight, source in FONTS:
        font = TTFont(ROOT / "build" / source)
        cmap = font.getBestCmap()
        glyphs = "".join(c for c in text if ord(c) in cmap)
        missing = "".join(c for c in text if ord(c) not in cmap)
        options = subset.Options()
        options.layout_features = []
        options.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14, 16, 17]
        sub = subset.Subsetter(options=options)
        sub.populate(text=glyphs)
        sub.subset(font)
        if "fvar" in font:
            instantiateVariableFont(font, {"wght": weight}, inplace=True)
        derivative = f"Habbit Badge {family}"
        ps_name = f"HabbitBadge{family}-{style}"
        names = {1: derivative, 2: style, 3: ps_name, 4: f"{derivative} {style}",
                 6: ps_name, 16: derivative, 17: style}
        for platform, encoding, language in ((3, 1, 0x409), (1, 0, 0)):
            for name_id, value in names.items():
                font["name"].setName(value, name_id, platform, encoding, language)
        filename = f"Badge-{family}-{style}.ttf"
        output = ROOT / "firmware/assets" / filename
        font.save(output)
        entries.append({"family": family, "filename": filename, "glyphs": glyphs, "fallback": missing})
        print(f"{family}: {len(glyphs)} glyphs, {output.stat().st_size} bytes")
    (ROOT / "build/badge-font-build.json").write_text(json.dumps(entries, ensure_ascii=False, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
