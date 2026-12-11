"""Bounded background download/decode; UI callbacks run only on the main loop."""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import automation
from esphome.components import image, runtime_image
from esphome.const import CONF_ID

AUTO_LOAD = ["runtime_image", "http_request"]
DEPENDENCIES = ["esp32"]
ns=cg.esphome_ns.namespace("habbit_artwork")
HabbitArtwork=ns.class_("HabbitArtwork",cg.Component,image.Image_)
CONFIG_SCHEMA=cv.Schema({
    cv.GenerateID():cv.declare_id(HabbitArtwork),
    cv.Optional("size",default=384):cv.int_range(min=64,max=512),
    cv.Optional("timeout",default="3s"):cv.positive_time_period_milliseconds,
    cv.Optional("on_download_finished"):automation.validate_automation(single=True),
    cv.Optional("on_error"):automation.validate_automation(single=True),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    runtime_image.AUTOFormat().actions()
    var=cg.new_Pvariable(config[CONF_ID],config["size"])
    await cg.register_component(var,config)
    cg.add(var.set_timeout_ms(config["timeout"].total_milliseconds))
    if "on_download_finished" in config:
        await automation.build_automation(var.get_finished_trigger(),[],config["on_download_finished"])
    if "on_error" in config:
        await automation.build_automation(var.get_error_trigger(),[],config["on_error"])
