"""Build the offline icon from the supplied Home Assistant SVG (no network access)."""
from pathlib import Path
import argparse
import xml.etree.ElementTree as ET


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--preview", action="store_true", help="Render an illustrative 1280x720 preview")
    options = parser.parse_args()
    assets = Path(__file__).resolve().parents[1] / "firmware" / "assets"
    root = ET.fromstring((assets / "homeassistant.svg").read_text(encoding="utf-8"))
    path = next(node for node in root if node.tag.endswith("path")).attrib["d"]
    # A thicker uninterrupted strike, without an outline or transparent gap.
    # The logo is 80% opaque; the white strike remains opaque to stay legible.
    svg = f'''<svg xmlns="http://www.w3.org/2000/svg" viewBox="-2 -2 28 28">
  <path fill="white" opacity="0.8" d="{path}"/>
  <path d="M2 2L24 24" stroke="white" stroke-width="2.2" stroke-linecap="round"/>
</svg>
'''
    (assets / "homeassistant-offline.svg").write_text(svg, encoding="utf-8")
    print("Icono sin conexion generado a partir del SVG de Home Assistant.")
    if options.preview:
        import resvg_py
        logo = ET.fromstring(svg)
        logo.attrib.update(x="528", y="214", width="224", height="224")
        preview = f'''<svg xmlns="http://www.w3.org/2000/svg" width="1280" height="720">
          <rect width="1280" height="720" fill="#7A1725"/>
          {ET.tostring(logo, encoding="unicode")}
          <text x="640" y="498" text-anchor="middle" font-family="Roboto"
                font-size="30" fill="white">Sin conexión con Home Assistant</text>
        </svg>'''
        output = assets.parents[1] / "build" / "offline-preview.png"
        output.parent.mkdir(exist_ok=True)
        output.write_bytes(resvg_py.svg_to_bytes(
            svg_string=preview, font_files=[str(assets / "Roboto.ttf")], skip_system_fonts=True,
        ))
        print(f"Vista previa ilustrativa: {output}")


if __name__ == "__main__":
    main()
