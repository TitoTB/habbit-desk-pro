"""Local ESPHome image platform; preserves the original JPEG on disk."""
import logging
import zlib
from pathlib import Path
from PIL import Image
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import image
from esphome.const import CONF_FILE, CONF_ID, CONF_RAW_DATA_ID, CONF_TYPE
from esphome.core import HexInt
from .encoding import encode_rgb565, fit_image

ns = cg.esphome_ns.namespace("habbit_rgb565")
PreparedImage = ns.class_("PreparedImage", image.Image_, cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(PreparedImage),
    cv.Required(CONF_FILE): cv.file_,
    cv.GenerateID(CONF_RAW_DATA_ID): cv.declare_id(cg.uint8),
    cv.Optional(CONF_TYPE, default="RGB565"): cv.one_of("RGB565", "RGB", upper=True),
    cv.Optional("size", default="1280x720"): cv.dimensions,
    cv.Optional("crop"): cv.All(cv.ensure_list(cv.int_range(min=0)), cv.Length(min=4, max=4)),
    cv.Optional("output_size"): cv.dimensions,
    cv.Optional("compressed", default=False): cv.boolean,
    cv.Optional("transparency", default="opaque"): cv.one_of("opaque", "alpha_channel"),
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    alpha = config["transparency"] == "alpha_channel"
    if alpha and (config[CONF_TYPE] != "RGB"):
        raise cv.Invalid("alpha_channel requiere type: RGB")
    with Image.open(Path(config[CONF_FILE])) as source:
        prepared = fit_image(source, config["size"], preserve_alpha=alpha)
    if "crop" in config:
        x, y, width, height = config["crop"]
        if width < 1 or height < 1 or x + width > prepared.width or y + height > prepared.height:
            raise cv.Invalid("La region seleccionada queda fuera de la imagen")
        prepared = prepared.crop((x, y, x + width, y + height))
    if "output_size" in config:
        prepared = prepared.resize(config["output_size"], Image.Resampling.LANCZOS)
    image_type = config[CONF_TYPE]
    # LVGL can scale RGB888 without compiling the separate RGB565+A8 transform path.
    encoded = encode_rgb565(prepared) if image_type == "RGB565" else prepared.tobytes("raw", "BGRA" if alpha else "BGR")
    stored = zlib.compress(encoded, 9) if config["compressed"] else encoded
    if config["compressed"]:
        assert zlib.decompress(stored) == encoded
        logging.getLogger(__name__).info("Lossless texture: %d -> %d bytes", len(encoded), len(stored))
    array = cg.progmem_array(config[CONF_RAW_DATA_ID], [HexInt(value) for value in stored])
    var = cg.new_Pvariable(config[CONF_ID], array, prepared.width, prepared.height,
                    image.get_image_type_enum(image_type), image.get_transparency_enum(config["transparency"]),
                    config["compressed"], len(stored))
    await cg.register_component(var, config)
    image.add_metadata(config[CONF_ID], prepared.width, prepared.height, image_type, config["transparency"])
    encoding = "RGB565 with Floyd–Steinberg dithering" if image_type == "RGB565" else "RGB888"
    logging.getLogger(__name__).info("Wallpaper: %dx%d %s, %d bytes",
                                     prepared.width, prepared.height, encoding, len(encoded))
