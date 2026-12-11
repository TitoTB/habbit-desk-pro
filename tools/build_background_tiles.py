"""Build one seamless white alpha tile from the bundled Home Assistant logo."""
from pathlib import Path
import xml.etree.ElementTree as ET

ASSETS = Path(__file__).resolve().parents[1] / "firmware/assets"
TILE_SIZE = 288
ICON_SIZE = 96

def main():
    logo = ET.parse(ASSETS / "homeassistant.svg").getroot()
    path = next(node for node in logo if node.tag.endswith("path")).attrib["d"]
    placements = [(TILE_SIZE/8, TILE_SIZE/4, .08), (TILE_SIZE*5/8, TILE_SIZE/4, .16),
                  (TILE_SIZE*3/8, TILE_SIZE*3/4, .12), (TILE_SIZE*7/8, TILE_SIZE*3/4, .20)]
    pieces = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{TILE_SIZE}" height="{TILE_SIZE}" viewBox="0 0 {TILE_SIZE} {TILE_SIZE}">']
    # No background: the screen supplies the color; only opacity is stored.
    for dx in (-TILE_SIZE, 0, TILE_SIZE):
        for dy in (-TILE_SIZE, 0, TILE_SIZE):
            for x, y, opacity in placements:
                pieces.append(f'<g transform="translate({x+dx} {y+dy}) rotate(-45) scale({ICON_SIZE/24}) translate(-12 -12)" opacity="{opacity}">'
                              f'<path fill="white" d="{path}"/></g>')
    pieces.append('</svg>')
    (ASSETS / "background-tile.svg").write_text("\n".join(pieces) + "\n", encoding="utf-8")
    print(f"Mosaico compartido generado: {TILE_SIZE} x {TILE_SIZE}, iconos de {ICON_SIZE} px, blanco con transparencia.")

if __name__ == "__main__":
    main()
