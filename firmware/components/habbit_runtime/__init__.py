import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import automation
from esphome.const import CONF_ID
from esphome.components.lvgl import defines as df
from esphome.components import image, font, light, media_player, sensor, time
from esphome.components.habbit_artwork import HabbitArtwork

DEPENDENCIES = ["api", "lvgl", "image", "font", "wifi"]
AUTO_LOAD = ["json"]
ns = cg.esphome_ns.namespace("habbit_runtime")
HabbitRuntime = ns.class_("HabbitRuntime", cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(HabbitRuntime),
    cv.Optional("render_diagnostics",default=False): cv.boolean,
    cv.Required("offline_logo"): cv.use_id(image.Image_),
    cv.Required("pairing_logo"): cv.use_id(image.Image_),
    cv.Required("background_tile"): cv.use_id(image.Image_),
    cv.Optional("main_background"): cv.use_id(image.Image_),
    cv.Required("media_artwork"): cv.use_id(HabbitArtwork),
    cv.Optional("calendar_icon_font"): cv.use_id(font.Font),
    cv.Optional("calendar_fonts"): cv.Schema({
        cv.Required("title"): cv.use_id(font.Font),
        cv.Required("detail"): cv.use_id(font.Font),
    }),
    cv.Optional("favorite_icons"): cv.All(cv.ensure_list(cv.use_id(image.Image_)), cv.Length(min=5, max=5)),
    cv.Optional("favorite_ha_logo"): cv.use_id(image.Image_),
    cv.Optional("printer_detail_image"): cv.use_id(image.Image_),
    cv.Optional("vacuum_detail_image"): cv.use_id(image.Image_),
    cv.Required("offline_font"): cv.use_id(font.Font),
    cv.Optional("small_text_font"): cv.use_id(font.Font),
    cv.Required("assist_question_font"): cv.use_id(font.Font),
    cv.Required("assist_answer_font"): cv.use_id(font.Font),
    cv.Required("pairing_title_font"): cv.use_id(font.Font),
    cv.Required("pairing_ip_font"): cv.use_id(font.Font),
    cv.Required("header_icons"): cv.use_id(font.Font),
    cv.Required("mdi_icons"): cv.use_id(font.Font),
    cv.Required("weather_icons"): cv.use_id(font.Font),
    cv.Required("forecast_icons"): cv.use_id(font.Font),
    cv.Optional("forecast_images"): cv.Schema({
        cv.Optional(state): cv.use_id(image.Image_)
        for state in ("sunny", "clear-night", "partlycloudy", "cloudy", "rainy", "snowy", "fog", "hail", "storm", "windy")
    }),
    cv.Optional("forecast_temperature_font"): cv.use_id(font.Font),
    cv.Required("header_clock"): cv.use_id(time.RealTimeClock),
    cv.Optional("battery_level"): cv.use_id(sensor.Sensor),
    cv.Optional("jarvis_clock_font"): cv.use_id(font.Font),
    cv.Optional("star_wars_clock_font"): cv.use_id(font.Font),
    cv.Required("clock_fonts"): cv.Schema({
        cv.Required("outfit"): cv.use_id(font.Font),
        cv.Optional("figtree"): cv.use_id(font.Font),
        cv.Optional("space_grotesk"): cv.use_id(font.Font),
        cv.Optional("rajdhani"): cv.use_id(font.Font),
    }),
    cv.Required("badge_fonts"): cv.Schema({
        cv.Required("roboto"): cv.use_id(font.Font),
        cv.Optional("outfit"): cv.use_id(font.Font),
        cv.Optional("figtree"): cv.use_id(font.Font),
        cv.Optional("space_grotesk"): cv.use_id(font.Font),
        cv.Optional("rajdhani"): cv.use_id(font.Font),
    }),
    cv.Optional("clock_images", default=[]): cv.All(cv.ensure_list(cv.use_id(image.Image_)), cv.Length(max=8)),
    cv.Optional("mascot_images", default={}): cv.Schema({
        cv.string: cv.All(cv.ensure_list(cv.use_id(image.Image_)), cv.Length(min=1, max=2)),
    }),
    cv.Required("assist_player"): cv.use_id(media_player.MediaPlayer),
    cv.Optional("backlight"): cv.use_id(light.LightState),
    cv.Inclusive("setup_qr", "wifi_portal"): cv.use_id(image.Image_),
    cv.Optional("dynamic_setup_qr", default=False): cv.boolean,
    cv.Required("setup_watermark"): cv.use_id(image.Image_),
    cv.Inclusive("setup_ap_ssid", "wifi_portal"): cv.string,
    cv.Inclusive("setup_ap_password", "wifi_portal"): cv.sensitive(cv.string),
    cv.Optional("demo_mode", default=False): cv.boolean,
    cv.Optional("on_assist_stop"): automation.validate_automation(single=True),
    cv.Optional("on_assist"): automation.validate_automation(single=True),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_offline_logo(await cg.get_variable(config["offline_logo"])))
    cg.add(var.set_pairing_logo(await cg.get_variable(config["pairing_logo"])))
    cg.add(var.set_background_tile(await cg.get_variable(config["background_tile"])))
    if "main_background" in config:
        cg.add(var.set_main_background(await cg.get_variable(config["main_background"])))
    cg.add(var.set_media_artwork(await cg.get_variable(config["media_artwork"])))
    if "calendar_icon_font" in config:
        cg.add(var.set_calendar_icon_font(await cg.get_variable(config["calendar_icon_font"])))
    if "calendar_fonts" in config:
        fonts = config["calendar_fonts"]
        cg.add(var.set_calendar_fonts(await cg.get_variable(fonts["title"]),
                                      await cg.get_variable(fonts["detail"])))
    if "favorite_icons" in config:
        for index, icon_id in enumerate(config["favorite_icons"]):
            cg.add(var.set_favorite_icon(index, await cg.get_variable(icon_id)))
    if "favorite_ha_logo" in config:
        cg.add(var.set_favorite_ha_logo(await cg.get_variable(config["favorite_ha_logo"])))
    if "printer_detail_image" in config:
        cg.add(var.set_printer_detail_image(await cg.get_variable(config["printer_detail_image"])))
    if "vacuum_detail_image" in config:
        cg.add(var.set_vacuum_detail_image(await cg.get_variable(config["vacuum_detail_image"])))
    cg.add(var.set_offline_font(await cg.get_variable(config["offline_font"])))
    if "small_text_font" in config:
        cg.add(var.set_small_text_font(await cg.get_variable(config["small_text_font"])))
    cg.add(var.set_assist_fonts(await cg.get_variable(config["assist_question_font"]),
                               await cg.get_variable(config["assist_answer_font"])))
    cg.add(var.set_pairing_title_font(await cg.get_variable(config["pairing_title_font"])))
    cg.add(var.set_pairing_ip_font(await cg.get_variable(config["pairing_ip_font"])))
    cg.add(var.set_header_icons(await cg.get_variable(config["header_icons"])))
    cg.add(var.set_mdi_icons(await cg.get_variable(config["mdi_icons"])))
    cg.add(var.set_weather_icons(await cg.get_variable(config["weather_icons"])))
    cg.add(var.set_forecast_icons(await cg.get_variable(config["forecast_icons"])))
    for state, icon_id in config.get("forecast_images", {}).items():
        cg.add(var.add_forecast_image(state, await cg.get_variable(icon_id)))
    if "forecast_temperature_font" in config:
        cg.add(var.set_forecast_temperature_font(await cg.get_variable(config["forecast_temperature_font"])))
    cg.add(var.set_header_clock(await cg.get_variable(config["header_clock"])))
    if "battery_level" in config:
        cg.add(var.set_battery_level(await cg.get_variable(config["battery_level"])))
    if "jarvis_clock_font" in config:
        cg.add(var.set_jarvis_clock_font(await cg.get_variable(config["jarvis_clock_font"])))
    if "star_wars_clock_font" in config:
        cg.add(var.set_star_wars_clock_font(await cg.get_variable(config["star_wars_clock_font"])))
    for name, font_id in config["clock_fonts"].items():
        cg.add(var.add_clock_font(name, await cg.get_variable(font_id)))
    for name, font_id in config["badge_fonts"].items():
        cg.add(var.add_badge_font(name, await cg.get_variable(font_id)))
    for image_id in config["clock_images"]:
        cg.add(var.add_clock_image(await cg.get_variable(image_id)))
    for name, image_ids in config["mascot_images"].items():
        for image_id in image_ids:
            cg.add(var.add_mascot_image(name, await cg.get_variable(image_id)))
    cg.add(var.set_assist_player(await cg.get_variable(config["assist_player"])))
    if "backlight" in config:
        cg.add(var.set_backlight(await cg.get_variable(config["backlight"])))
    cg.add(var.set_demo_mode(config["demo_mode"]))
    if "setup_qr" in config:
        cg.add(var.set_setup_qr(await cg.get_variable(config["setup_qr"])))
        cg.add(var.set_setup_credentials(config["setup_ap_ssid"], config["setup_ap_password"]))
    if config["dynamic_setup_qr"]:
        cg.add_define("HABBIT_DYNAMIC_SETUP_QR")
        for widget in ("QRCODE", "CANVAS"):
            df.add_define(f"LV_USE_{widget}", "1")
    cg.add(var.set_setup_watermark(await cg.get_variable(config["setup_watermark"])))
    cg.add(var.set_render_diagnostics(config["render_diagnostics"]))
    cg.add_define("USE_LVGL_FONT")
    cg.add_define("USE_API_HOMEASSISTANT_SERVICES")
    cg.add_define("USE_API_HOMEASSISTANT_ACTION_RESPONSES")
    cg.add_define("USE_API_HOMEASSISTANT_ACTION_RESPONSES_JSON")
    # The dynamically created image widgets share an 8-bit opacity mask.
    df.add_define("LV_DRAW_SW_SUPPORT_A8", "1")
    # Rasterize the bundled vector MDI font at the actual size of each control.
    df.add_define("LV_USE_TINY_TTF", "1")
    # These widgets are created from JSON rather than the YAML widget tree.
    for widget in ("LABEL", "BUTTON", "SLIDER", "BAR", "IMAGE", "ARC", "DROPDOWN", "SWITCH"):
        df.add_define(f"LV_USE_{widget}", "1")
    if "on_assist" in config:
        await automation.build_automation(var.get_assist_trigger(), [], config["on_assist"])

    if "on_assist_stop" in config:
        await automation.build_automation(var.get_assist_stop_trigger(), [], config["on_assist_stop"])
