"""Subset Google's Material Symbols Outlined for the original favorite icons."""
import argparse
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont
from fontTools.pens.boundsPen import BoundsPen
from fontTools.pens.svgPathPen import SVGPathPen


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("font", type=Path)
    args = parser.parse_args()
    root = Path(__file__).resolve().parents[1]
    icons = {"light": 0xF02A, "cover": 0xEC12, "heat": 0xEF55, "fan": 0xF168, "printer": 0xF720}
    points = list(icons.values())
    font = TTFont(args.font)
    assert all(point in font.getBestCmap() for point in points)
    options = subset.Options()
    options.layout_features = []
    options.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]
    selection = subset.Subsetter(options=options)
    selection.populate(unicodes=points)
    selection.subset(font)
    instantiateVariableFont(font, {"FILL": 0, "wght": 400, "GRAD": 0, "opsz": 24}, inplace=True)
    output = root / "firmware/assets/Favorites-Symbols-Outlined.ttf"
    font.save(output)
    glyphs = font.getGlyphSet()
    for name, point in icons.items():
        glyph = glyphs[font.getBestCmap()[point]]
        bounds = BoundsPen(glyphs); glyph.draw(bounds)
        path = SVGPathPen(glyphs); glyph.draw(path)
        x1, y1, x2, y2 = bounds.bounds
        # Fit the actual ink, not the font's differing side bearings/baselines.
        # Every outlined icon has a maximum visible dimension of 64 px.
        svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="64" height="64" '
               f'viewBox="{x1} {-y2} {x2-x1} {y2-y1}">'
               f'<path fill="#FFFFFF" transform="scale(1,-1)" d="{path.getCommands()}"/></svg>\n')
        (root / f'firmware/assets/favorite-{name}.svg').write_text(svg, encoding='utf-8')
    print(f"Favorite icons: {len(points)} glyphs, {output.stat().st_size} bytes")
    from build_favorite_vectors import main as build_detail_vectors
    build_detail_vectors()


if __name__ == "__main__":
    main()
