"""Branded, self-contained frontend for ESPHome's existing captive portal."""
import gzip
from pathlib import Path
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.components import web_server_base
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
from esphome.const import CONF_ID

DEPENDENCIES = ["captive_portal", "web_server_base"]
ns = cg.esphome_ns.namespace("habbit_portal")
HabbitPortal = ns.class_("HabbitPortal", cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(HabbitPortal),
    cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(web_server_base.WebServerBase),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    var = cg.new_Pvariable(config[CONF_ID], base)
    await cg.register_component(var, config)
    page = gzip.compress(Path(__file__).with_name("portal.html").read_bytes(), mtime=0)
    cg.add_global(cg.RawStatement("static const uint8_t habbit_portal_html[] PROGMEM = {" +
                                  ",".join(str(byte) for byte in page) + "};"))
    cg.add(var.set_page(cg.RawExpression("habbit_portal_html"), len(page)))
