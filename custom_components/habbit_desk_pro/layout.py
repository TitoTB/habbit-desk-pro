"""Validate editor patches and compare layouts with the Tab5 revision."""

import json
import math
import re
from copy import deepcopy
from pathlib import Path

FONTS = {"outfit", "space_grotesk", "figtree", "rajdhani"}
WIDGET_KINDS = ("vacuum", "printer", "calendar", "multimedia", "goal", "reserve")
MDI_ICONS = json.loads(Path(__file__).with_name("mdi-icons.json").read_text(encoding="utf-8"))
BADGE_ICONS = set(MDI_ICONS)
ACTIONS = {
    "light": {"toggle", "turn_on", "turn_off"}, "switch": {"toggle", "turn_on", "turn_off"},
    "fan": {"toggle", "turn_on", "turn_off"}, "climate": {"toggle", "turn_on", "turn_off"},
    "cover": {"toggle", "open_cover", "close_cover", "stop_cover"},
    "media_player": {"toggle", "turn_on", "turn_off", "media_play_pause", "media_next_track", "media_previous_track", "media_stop"},
    "scene": {"turn_on"}, "script": {"turn_on", "turn_off", "toggle"},
    "button": {"press"}, "input_button": {"press"}, "input_boolean": {"toggle", "turn_on", "turn_off"},
    "automation": {"trigger", "toggle", "turn_on", "turn_off"},
}
STARTER_PAYLOAD = '{"version":1,"blocks":[],"clock_area":{"enabled":true},"favorites":{"enabled":false}}'
FACTORY_PAYLOAD = (
    '{"version":1,"clock_area":{"enabled":true,"time_format":"24h",'
    '"badge":[{"entity":"sensor.habbit_test_temperature","icon":"mdi:thermometer"},'
    '{"entity":"sensor.habbit_test_humidity","icon":"mdi:water-percent"}]},"blocks":[]}'
)
LEGACY_FACTORY_PAYLOAD = FACTORY_PAYLOAD.replace('"time_format":"24h",', '"time_format":"24h","image_interval_seconds":10,', 1)
CHOICES = {
    "header": {
        "language": {"es", "en"},
        "date_format": {"long", "short", "iso"},
        "temperature_unit": {"celsius", "fahrenheit"},
    },
    "clock_area": {
        "time_format": {"12h", "24h"},
        "font": FONTS,
        "animation_effect": {"floating", "static"},
        "mascot": {"habbit_avocado", "homie"},
    },
    "favorites": {},
    "widgets": {},
    "settings": {},
}
BOOLEANS = {"header": {"show_battery_percentage"}, "clock_area": set(), "favorites": set(), "widgets": set(), "settings": {"screensaver_show_event", "screensaver_show_media"}}


def revision(payload):
    """Compute the byte-for-byte FNV-1a revision reported by the Tab5."""
    result = 2166136261
    for byte in payload.encode("utf-8"):
        result = ((result ^ byte) * 16777619) & 0xFFFFFFFF
    return f"{result:08x}"


def parse(payload):
    """Check the envelope before exposing any fields to the editor."""
    if len(payload.encode("utf-8")) > 60000:
        raise ValueError("El diseño supera el límite de memoria de 60000 bytes de la Tab5.")
    layout = json.loads(payload)
    if (
        not isinstance(layout, dict)
        or type(layout.get("version")) is not int
        or layout["version"] != 1
        or not isinstance(layout.get("blocks"), list)
        or len(layout["blocks"]) > 8
        or any(layout.get(section) is not None and not isinstance(layout[section], dict) for section in CHOICES)
    ):
        raise ValueError("El archivo debe contener un diseño Habbit de versión 1.")
    clock = layout.get("clock_area") or {}
    if clock.get("mascot") == "turtle":
        clock["mascot"] = "habbit_avocado"
    if layout.get("settings") is not None:
        validate_screen_settings(layout["settings"])
    favorites = layout.get("favorites") or {}
    for key in ("devices", "items"):
        entries = favorites.get(key, [])
        for item in entries if isinstance(entries, list) else []:
            if isinstance(item, dict) and isinstance(item.get("entities"), list) and len(item["entities"]) > 2:
                raise ValueError("Se pueden combinar como máximo 2 entidades por pantalla.")
    return layout


def validate_screen_settings(settings):
    """Keep persisted settings within the same bounds as the firmware."""
    limits = {"brightness": (15, 100), "volume": (0, 100),
              "screen_off_seconds": (0, 86400), "screensaver_seconds": (0, 86400)}
    for key, value in settings.items():
        if key == 'voice':
            from .voice_config import validate_voice
            validate_voice(value)
            continue
        if key in BOOLEANS["settings"]:
            if type(value) is not bool:
                raise ValueError("Ajustes de pantalla: opción o valor incompatible.")
            continue
        if key not in limits or type(value) is not int or not limits[key][0] <= value <= limits[key][1]:
            raise ValueError("Ajustes de pantalla: opción o valor incompatible.")


def serialize(layout):
    """Encode the payload in the same format as the original layout tool."""
    payload = json.dumps(layout, ensure_ascii=False, separators=(",", ":"), allow_nan=False)
    parse(payload)
    return payload


def import_payload(text, active_revision):
    """Accept a backup only if it matches the configuration currently active."""
    if len(text.encode("utf-8")) > 65536:
        raise ValueError("El archivo es demasiado grande.")
    compact = serialize(json.loads(text))
    if revision(compact) == active_revision:
        return compact
    if revision(text) == active_revision:
        parse(text)
        return text
    raise ValueError("El archivo no coincide con la revisión activa de la Tab5.")


def _text(value, limit):
    return isinstance(value, str) and len(value.encode("utf-8")) <= limit


def _sensor(value):
    return _text(value, 120) and re.fullmatch(r"sensor\.[a-z0-9_]+", value) is not None


def _condition(value, extra_keys=()):
    if not isinstance(value, dict) or set(value) - {"op", "value", *extra_keys}:
        return False
    op, threshold = value.get("op"), value.get("value")
    if op not in ("eq", "ne", "lt", "lte", "gt", "gte"):
        return False
    if type(threshold) in (int, float):
        return abs(threshold) <= 3.402823466e38 and math.isfinite(threshold)
    return op in ("eq", "ne") and _text(threshold, 120)


def validate_badges(badges):
    """Accept only conditions and resources understood by the Tab5 firmware."""
    if not isinstance(badges, list) or len(badges) > 8:
        raise ValueError("Puedes configurar hasta 8 badges.")
    for index, badge in enumerate(badges, 1):
        prefix = f"Badge {index}: "
        if not isinstance(badge, dict) or set(badge) - {"entity", "icon", "decimals", "history_entity", "critical", "display"}:
            raise ValueError(prefix + "opciones incompatibles.")
        if not _sensor(badge.get("entity")):
            raise ValueError(prefix + "selecciona una entidad sensor válida.")
        if not isinstance(badge.get("icon"), str) or badge["icon"] not in BADGE_ICONS:
            raise ValueError(prefix + "el icono no está disponible en el dispositivo.")
        if "history_entity" in badge and not _sensor(badge["history_entity"]):
            raise ValueError(prefix + "la entidad del histórico debe ser un sensor.")
        if type(badge.get("decimals", 0)) is not int or not 0 <= badge.get("decimals", 0) <= 4:
            raise ValueError(prefix + "los decimales deben estar entre 0 y 4.")
        if badge.get("critical") is not None:
            critical = badge["critical"]
            if isinstance(critical, dict) and "any" in critical:
                rules = critical["any"]
                valid = (set(critical) == {"any"} and isinstance(rules, list) and 1 <= len(rules) <= 8
                         and all(_condition(rule) for rule in rules))
            else:
                valid = _condition(critical)
            if not valid:
                raise ValueError(prefix + "indica entre una y ocho condiciones críticas válidas.")
        display = badge.get("display")
        if display is None:
            continue
        if (not isinstance(display, dict) or set(display) - {"default", "rules"}
                or not _text(display.get("default"), 80) or not isinstance(display.get("rules"), list)
                or len(display["rules"]) > 8):
            raise ValueError(prefix + "indica un texto alternativo y hasta 8 reglas.")
        for rule in display["rules"]:
            if not _condition(rule, ("text", "color")) or not _text(rule.get("text"), 80):
                raise ValueError(prefix + "cada regla requiere condición, valor y texto de hasta 80 bytes.")
            if "color" in rule and (not isinstance(rule["color"], str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", rule["color"])):
                raise ValueError(prefix + "el color debe tener formato #RRGGBB.")


def edit(payload, changes):
    """Merge only the editable fields and preserve the rest of the layout."""
    layout = parse(payload)
    result = deepcopy(layout)
    if result.get("header") is not None:
        result["header"].pop("battery_entity", None)
    clock_area = result.get("clock_area") or {}
    # Older firmware still reads this flag, so always enable it when applying a design.
    clock_area["enabled"] = True
    result["clock_area"] = clock_area
    for section, options in changes.items():
        if section not in CHOICES or not isinstance(options, dict):
            raise ValueError("Sección de diseño no editable.")
        if not options:
            continue
        target = result.get(section) or {}
        result[section] = target
        for key, value in options.items():
            if key in CHOICES[section]:
                valid = isinstance(value, str) and value in CHOICES[section][key]
            elif key in BOOLEANS[section]:
                valid = type(value) is bool
            elif section == "header" and key == "weather_entity":
                valid = isinstance(value, str) and (
                    not value or len(value) <= 120 and re.fullmatch(r"weather\.[a-z0-9_]+", value)
                )
            elif section == "clock_area" and key == "image_interval_seconds":
                valid = type(value) is int and 2 <= value <= 3600
            elif section == "settings" and key == "voice":
                from .voice_config import validate_voice
                validate_voice(value)
                valid = True
            elif section == "settings" and key in ("brightness", "volume", "screen_off_seconds", "screensaver_seconds"):
                minimum, maximum = ((15, 100) if key == "brightness" else (0, 100) if key == "volume" else (0, 86400))
                valid = type(value) is int and minimum <= value <= maximum
            elif section == "clock_area" and key == "badge":
                validate_badges(value)
                valid = True
            elif section == "favorites" and key == "items":
                validate_favorites(value, target)
                valid = True
                target["enabled"] = True
            elif section == "favorites" and key == "devices":
                validate_devices(value, target)
                if "items" not in options:
                    target["items"] = [{key: item[key] for key in ("entity", "icon", "action", "entities", "entity_icons", "climate_types") if key in item}
                                       for item in value if item.get("favorite", False)]
                valid = True
                target["enabled"] = True
            elif section == "widgets" and key in ("order", "active"):
                valid = (isinstance(value, list) and all(isinstance(kind, str) and kind in WIDGET_KINDS for kind in value)
                         and len(set(value)) == len(value))
            elif section == "widgets" and key in WIDGET_KINDS:
                if value is None:
                    target.pop(key, None)
                    continue
                validate_widget(key, value)
                valid = True
            else:
                valid = False
            if not valid:
                raise ValueError(f"Valor incompatible para {key}.")
            target[key] = deepcopy(value)
            if key == "animation_effect":
                target.pop("floating", None)
    synchronize_device_widgets(result, changes, layout)
    return payload if result == layout else serialize(result)


def linked_widget_device(kind, config, devices):
    eligible = [item for item in devices if isinstance(item.get('printer'), dict) or item.get('action') == 'habbit.printer'] if kind == 'printer' else [
        item for item in devices if 'printer' not in item and any(entity.startswith('vacuum.') for entity in item.get('entities', [item['entity']]))]
    link = config.get('device_entity')
    if link:
        matches = [item for item in eligible if link in item.get('entities', [item['entity']]) or link == item['entity']]
    elif 'device_entity' in config:
        return None
    else:
        matches = [item for item in eligible if config.get('entity') in item.get('entities', [item['entity']])
                   or kind == 'printer' and item.get('printer', {}).get('state_entity') == config.get('entity')]
    return matches[0] if len(matches) == 1 else None


def synchronize_device_widgets(result, changes, previous=None):
    """Keep a single sensor configuration, migrating old widget bindings once."""
    widgets = result.get('widgets') or {}
    favorites = result.get('favorites') or {}
    devices = favorites.get('devices', []) if favorites.get('enabled', True) else []
    for kind in ('printer', 'vacuum'):
        config = widgets.get(kind)
        if not isinstance(config, dict):
            continue
        device = linked_widget_device(kind, config, devices)
        legacy = config
        old = (previous or {}).get('widgets', {}).get(kind)
        if device and 'entity' not in config and isinstance(old, dict) and 'entity' in old and linked_widget_device(kind, old, devices) is device:
            legacy = old
        if device and 'entity' in legacy and 'devices' not in changes.get('favorites', {}):
            bindings = device.setdefault(kind, {})
            fields = ('progress_entity', 'room_entity', 'elapsed_entity') if kind == 'vacuum' else ('progress_entity', 'file_entity', 'finish_entity')
            for key in fields:
                if key not in bindings and legacy.get(key):
                    bindings[key] = legacy[key]
            if kind == 'printer' and 'state_entity' not in bindings and legacy.get('entity'):
                bindings['state_entity'] = legacy['entity']
        if device:
            widgets[kind] = {key: config[key] for key in ('title', 'hide_when_idle') if key in config}
            widgets[kind]['device_entity'] = device['entity']
        if not device:
            explicit = changes.get('widgets', {}).get('active', [])
            if kind in explicit:
                raise ValueError('Vincula un dispositivo compatible antes de activar el widget de ' + ('impresora 3D' if kind == 'printer' else 'aspirador') + '.')
            active = widgets.get('active', [name for name in WIDGET_KINDS if widgets.get(name) is not None])
            widgets['active'] = [name for name in active if name != kind]
    for kind in ('printer', 'vacuum'):
        if kind in changes.get('widgets', {}).get('active', []) and not linked_widget_device(kind, widgets.get(kind) or {}, devices):
            raise ValueError('Vincula un dispositivo compatible antes de activar el widget de ' + ('impresora 3D' if kind == 'printer' else 'aspirador') + '.')


def _entity(value, domains):
    return (_text(value, 120) and re.fullmatch(r"[a-z_]+\.[a-z0-9_]+", value) is not None
            and value.split(".")[0] in domains)


def validate_widget(kind, config):
    if not isinstance(config, dict):
        raise ValueError("La configuración del widget debe ser un objeto.")
    for option in ("hide_when_idle", "hide_without_events"):
        if option in config and type(config[option]) is not bool:
            raise ValueError("Las opciones de visibilidad deben ser booleanas.")
    if kind == "calendar":
        if "sources" not in config or set(config) - {"sources", "agenda_sources", "agenda_colors", "hide_without_events"}:
            raise ValueError("Opciones del calendario incompatibles.")
        for key, domains in (("sources", {"calendar", "sensor"}), ("agenda_sources", {"calendar"})):
            sources = config.get(key, [])
            if (not isinstance(sources, list)
                    or any(not _entity(entity, domains) for entity in sources) or len(set(sources)) != len(sources)):
                raise ValueError("Selecciona fuentes compatibles y sin duplicados.")
        colors = config.get("agenda_colors", {})
        if (not isinstance(colors, dict) or any(entity not in config.get("sources", []) + config.get("agenda_sources", [])
                or not isinstance(color, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", color) for entity, color in colors.items())):
            raise ValueError("Los colores deben corresponder a los calendarios seleccionados.")
    elif kind == "multimedia":
        if set(config) - {"entity", "home_assistant_url", "hide_when_idle"} or not _entity(config.get("entity"), {"media_player"}):
            raise ValueError("Selecciona una entidad media_player válida.")
        url = config.get("home_assistant_url", "")
        if not isinstance(url, str) or (url and (not re.fullmatch(r"https?://[^/\s?#@\\][^\s?#@\\]*", url) or len(url.encode()) > 220)):
            raise ValueError("La URL de Home Assistant debe ser http o https.")
    elif kind == "reserve":
        if (set(config) - {"entity", "capacity", "title", "unit", "icon", "decimals", "segments", "show_quantity"}
                or not _entity(config.get("entity"), {"sensor", "input_number", "number", "counter"})):
            raise ValueError("Selecciona una entidad numérica para el widget Nivel.")
        capacity = config.get("capacity", 100)
        if type(capacity) not in (int, float) or not 0 < capacity <= 1e30 or not math.isfinite(capacity):
            raise ValueError("La capacidad total debe ser un número positivo y finito.")
        if (not _text(config.get("title", ""), 120) or not _text(config.get("unit", ""), 28)
                or type(config.get("decimals", 0)) is not int or not 0 <= config.get("decimals", 0) <= 4
                or type(config.get("segments", 24)) is not int or not 10 <= config.get("segments", 24) <= 32
                or type(config.get("show_quantity", True)) is not bool):
            raise ValueError("Comprueba título, unidad, decimales y slots (entre 10 y 32).")
        icon = config.get("icon", "mdi:cpu-64-bit")
        if not isinstance(icon, str) or icon not in MDI_ICONS:
            raise ValueError("Introduce un icono MDI válido.")
    elif kind == "goal":
        if (set(config) - {"entity", "target", "title", "unit", "icon", "color", "decimals"}
                or not _entity(config.get("entity"), {"sensor", "input_number", "number", "counter"})):
            raise ValueError("Selecciona una entidad numérica compatible para el objetivo.")
        target = config.get("target")
        if type(target) not in (int, float) or not 0 < target <= 1.7976931348623157e308:
            raise ValueError("La meta del objetivo debe ser un número positivo.")
        if (not _text(config.get("title", ""), 120) or not _text(config.get("unit", ""), 28)
                or type(config.get("decimals", 0)) is not int or not 0 <= config.get("decimals", 0) <= 4):
            raise ValueError("Título, unidad o decimales del objetivo incompatibles.")
        if not isinstance(config.get("icon", "mdi:chart-line"), str) or config.get("icon", "mdi:chart-line") not in {"mdi:thermometer", "mdi:water-percent", "mdi:home-thermometer",
                "mdi:molecule-co2", "mdi:air-filter", "mdi:brightness-5", "mdi:flash", "mdi:battery", "mdi:water",
                "mdi:chart-line", "mdi:gauge", "mdi:eye-outline", "mdi:currency-btc", "mdi:youtube"}:
            raise ValueError("Icono del objetivo incompatible con el firmware.")
        color = config.get("color", "#BD535D")
        if not isinstance(color, str) or not re.fullmatch(r"#[0-9a-fA-F]{6}", color):
            raise ValueError("El color del objetivo debe ser #RRGGBB.")
    elif kind in ("vacuum", "printer"):
        if 'entity' not in config and 'device_entity' in config:
            if (set(config) - {'device_entity', 'title', 'hide_when_idle'}
                    or not isinstance(config['device_entity'], str)
                    or config['device_entity'] and not _entity(config['device_entity'], DEVICE_DOMAINS)
                    or not _text(config.get('title', ''), 120)):
                raise ValueError('Selecciona un dispositivo compatible para el widget.')
            return
        optional = {"room_entity", "elapsed_entity"} if kind == "vacuum" else {"file_entity", "finish_entity"}
        domains = {"vacuum"} if kind == "vacuum" else {"sensor", "binary_sensor", "select", "input_select"}
        if (set(config) - {"entity", "progress_entity", "title", "hide_when_idle", "device_entity", *optional}
                or not _entity(config.get("entity"), domains)
                or not _entity(config.get("progress_entity"), {"sensor", "number", "input_number"})
                or not _text(config.get("title", ""), 120)):
            raise ValueError("Selecciona la entidad de estado y el sensor de porcentaje del widget.")
        if config.get("device_entity") and not _entity(config["device_entity"], DEVICE_DOMAINS):
            raise ValueError("El control del widget debe apuntar a un dispositivo compatible.")
        if any(field in config and (not isinstance(config[field], str) or config[field] and not _entity(config[field], {"sensor"})) for field in optional):
            raise ValueError("Los datos adicionales deben ser entidades sensor.")


def validate_favorites(items, config=None):
    if not isinstance(items, list) or len(items) > 4:
        raise ValueError("Puedes marcar hasta 4 favoritos para el Home.")
    for item in items:
        if not isinstance(item, dict) or not {"entity", "icon", "action"} <= set(item) or set(item) - {"entity", "icon", "action", "entities", "entity_icons", "climate_types"}:
            raise ValueError("Cada acceso requiere entidad, icono y acción.")
        entity, icon, action = item["entity"], item["icon"], item["action"]
        if not _text(entity, 120) or not re.fullmatch(r"[a-z_]+\.[a-z0-9_]+", entity):
            raise ValueError("Entidad de acceso rápido incompatible.")
        domain = entity.split(".")[0]
        config = config or {}
        original_action = any(action == name and entity in bindings for name, bindings in (
            ("habbit.covers", (config.get("cover1"), config.get("cover2"))),
            ("habbit.printer", (config.get("printer"),)),
            ("habbit.temperature", (config.get("climate"), config.get("fan")))))
        if action in ("toggle", "detail") and domain not in DEVICE_DOMAINS:
            raise ValueError("Dominio de dispositivo no compatible.")
        validate_device_members(item)
        if not isinstance(action, str) or (action not in ("toggle", "detail") and not original_action and action not in {f"{domain}.{name}" for name in ACTIONS.get(domain, ())}):
            raise ValueError("Acción incompatible con la entidad seleccionada.")
        if not isinstance(icon, str) or (icon and icon not in MDI_ICONS and icon not in {
                "google:light", "google:blinds", "google:deployed_code", "google:mode_heat", "google:mode_fan", "habbit:temperature"}):
            raise ValueError("Icono MDI desconocido.")
        icons = item.get("entity_icons", {})
        members = item.get("entities", [entity])
        if (not isinstance(icons, dict) or set(icons) - set(members)
                or any(not isinstance(value, str) or value and value not in MDI_ICONS and value not in {
                    "google:light", "google:blinds", "google:deployed_code", "google:mode_heat", "google:mode_fan", "habbit:temperature"}
                       for value in icons.values())):
            raise ValueError("Indica iconos válidos solo para las entidades de este dispositivo o grupo.")
        types = item.get("climate_types", {})
        if (not isinstance(types, dict) or set(types) - set(members)
                or any(not entity.startswith("climate.") or value not in ("auto", "heating", "cooling")
                       for entity, value in types.items())):
            raise ValueError("El tipo de climatización solo admite Automático, Calefacción o Aire acondicionado por entidad climate.")


PRINTER_FIELDS = {
    "state_entity": {"sensor", "binary_sensor", "select", "input_select"},
    "progress_entity": {"sensor", "number", "input_number"},
    "file_entity": {"sensor"}, "finish_entity": {"sensor"},
    "bed_temperature_entity": {"sensor"}, "nozzle_temperature_entity": {"sensor"},
    "connection_entity": {"binary_sensor", "sensor", "switch"},
    "power_entity": {"switch", "input_boolean"},
    "pause_entity": {"button", "input_button", "script"},
    "resume_entity": {"button", "input_button", "script"},
    "stop_entity": {"button", "input_button", "script"},
}

VACUUM_FIELDS = {
    "battery_entity": {"sensor"},
    "progress_entity": {"sensor", "number", "input_number"},
    "room_entity": {"sensor", "select", "input_select"},
    "elapsed_entity": {"sensor"}, "last_clean_entity": {"sensor"},
    "water_entity": {"binary_sensor"}, "error_entity": {"sensor", "binary_sensor"},
}


def validate_devices(items, config=None):
    """Validate the menu independently of the four Home shortcuts."""
    if not isinstance(items, list):
        raise ValueError("Los dispositivos deben ser una lista.")
    used = set()
    for item in items:
        if (not isinstance(item, dict) or set(item) - {"entity", "icon", "action", "name", "favorite", "entities", "printer", "printer_model", "printer_name", "vacuum", "entity_icons", "climate_types"}
                or not {"entity", "icon", "action"} <= set(item)
                or not _text(item.get("name", ""), 80) or type(item.get("favorite", False)) is not bool):
            raise ValueError("Dispositivo incompatible: indica entidad, icono, acción y nombre.")
        validate_favorites([{key: item[key] for key in ("entity", "icon", "action", "entities", "entity_icons", "climate_types") if key in item}], config)
        if "printer" in item:
            printer = item["printer"]
            if (not isinstance(printer, dict) or set(printer) - PRINTER_FIELDS.keys()
                    or len(item.get("entities", [item["entity"]])) != 1
                    or any(not isinstance(value, str) or value and not _entity(value, PRINTER_FIELDS[key]) for key, value in printer.items())):
                raise ValueError("Configura una impresora individual con sensores y acciones compatibles.")
        if "printer_model" in item and ("printer" not in item or item["printer_model"] not in ("bambu_lab_p2s", "creality_sparkx_i8")):
            raise ValueError("Selecciona un modelo de impresora compatible.")
        if "printer_name" in item and ("printer" not in item or not _text(item["printer_name"], 80)):
            raise ValueError("Indica un nombre de impresora de hasta 80 caracteres.")
        members = item.get("entities", [item["entity"]])
        if "vacuum" in item:
            bindings = item["vacuum"]
            if (not isinstance(bindings, dict) or set(bindings) - VACUUM_FIELDS.keys()
                    or not any(entity.startswith("vacuum.") for entity in members)
                    or "printer" in item
                    or any(not isinstance(value, str) or value and not _entity(value, VACUUM_FIELDS[key]) for key, value in bindings.items())):
                raise ValueError("Configura los sensores del robot aspirador con entidades compatibles.")
        if used.intersection(members):
            raise ValueError("Cada entidad solo puede pertenecer a un dispositivo o grupo del menú.")
        used.update(members)
    if sum(item.get("favorite", False) for item in items) > 4:
        raise ValueError("Marca como máximo 4 favoritos para el Home.")


DEVICE_DOMAINS = set(ACTIONS) | {"vacuum", "lock", "humidifier"}

def validate_device_members(item):
    members = item.get("entities", [item["entity"]])
    if isinstance(members, list) and len(members) > 2:
        raise ValueError("Se pueden combinar como máximo 2 entidades por pantalla.")
    if (not isinstance(members, list) or not members or members[0] != item["entity"]
            or any(not _entity(entity, DEVICE_DOMAINS) for entity in members) or len(set(members)) != len(members)):
        raise ValueError("Un grupo requiere entidades compatibles y distintas, con la entidad principal en primer lugar.")
    if len({entity.split('.')[0] for entity in members}) > 1 and item["action"] not in ("toggle", "detail"):
        raise ValueError("Los grupos de distintos dominios requieren la acción Toggle o Detalle.")
