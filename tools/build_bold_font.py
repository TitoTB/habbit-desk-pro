"""Create the local bold font from the bundled variable Roboto font."""
from pathlib import Path
from fontTools.ttLib import TTFont
from fontTools.varLib.instancer import instantiateVariableFont

assets = Path(__file__).resolve().parents[1] / "firmware/assets"
font = TTFont(assets / "Roboto.ttf")
axes = {axis.axisTag: axis.defaultValue for axis in font["fvar"].axes}
axes["wght"] = 700
instantiateVariableFont(font, axes, inplace=True).save(assets / "Roboto-Bold.ttf")
print("Roboto-Bold.ttf generado con peso 700.")
