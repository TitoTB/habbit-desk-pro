"""Connect the editor to ESPHome actions and the design diagnostics."""

import asyncio
import math
import re
from dataclasses import dataclass
from datetime import timedelta

import probatio
from homeassistant.components import websocket_api as ws
from homeassistant.core import Context
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry, entity_registry
from homeassistant.util import dt as dt_util

from . import layout
from .firmware_update import FirmwareRequired, send_required
from .vacuum_bindings import vacuum_bindings_for_registry, bind_vacuum_layout
from .device_metadata import screen_level_entities, screen_assistant_state, validate_assistant_option, validate_speech_end_option
from .esphome_recovery import RECOVERY_KEY, incomplete_entries

DOMAIN = "habbit_desk_pro"
NODE = probatio.Match(r"^[a-z0-9_]+_apply_layout\Z")
REVISION = probatio.Match(r"^[0-9a-f]{8}\Z")


BUILT_IN_LAYOUTS = {
    layout.revision(payload): payload
    for payload in (layout.FACTORY_PAYLOAD, layout.LEGACY_FACTORY_PAYLOAD, layout.STARTER_PAYLOAD)
}


@dataclass(frozen=True)
class Screen:
    """ESPHome service and associated diagnostics for one Tab5."""

    name: str
    action: str
    revision_entity: str
    status_entity: str
    battery_entity: str | None = None
    brightness_entity: str | None = None
    volume_entity: str | None = None
    assistant_entity: str | None = None
    speech_end_entity: str | None = None
    voice_status_entity: str | None = None
    firmware_update_entity: str | None = None


def screens(hass):
    """Pair a node's published action with its registry entries."""
    entities = entity_registry.async_get(hass)
    registry = device_registry.async_get(hass)
    for entry in hass.config_entries.async_loaded_entries("esphome"):
        data = entry.runtime_data
        info = getattr(data, "device_info", None)
        if info is None:
            continue
        action = f"{info.name.replace('-', '_')}_apply_layout"
        if not hass.services.has_service("esphome", action):
            continue
        diagnostics = {
            entity.original_name: entity
            for entity in entity_registry.async_entries_for_config_entry(entities, entry.entry_id)
            if entity.domain == "sensor" and not entity.disabled
        }
        revision = diagnostics.get("Revision del diseno")
        status = diagnostics.get("Estado del diseno")
        if revision is None or status is None:
            continue
        battery = diagnostics.get("Batería de la Tab5")
        battery_entity = (
            battery.entity_id
            if battery is not None and revision.device_id and battery.device_id == revision.device_id
            else None
        )
        device = registry.async_get(revision.device_id) if revision.device_id else None
        name = (device.name_by_user or device.name) if device else entry.title
        levels = screen_level_entities(entity_registry.async_entries_for_config_entry(entities, entry.entry_id), revision.device_id)
        yield Screen(name or info.name, action, revision.entity_id, status.entity_id, battery_entity,
                     levels.get("brightness_entity"), levels.get("volume_entity"), levels.get("assistant_entity"),
                     levels.get("speech_end_entity"), levels.get("voice_status_entity"), levels.get("firmware_update_entity"))


def active_revision(hass, screen):
    state = hass.states.get(screen.revision_entity)
    if state is not None and re.fullmatch(r"[0-9a-f]{8}", state.state):
        return state.state
    return None


def select_screen(hass, action):
    for screen in screens(hass):
        if screen.action == action and (current := active_revision(hass, screen)):
            return screen, current
    raise ValueError("La Tab5 no está disponible o sus diagnósticos están desactivados.")


def remember(data, action, current, payload, previous=None):
    """Keep the active and staged versions so a reconnect can recover either."""
    records = data.get(action, {})
    kept = {previous: records[previous]} if previous in records else {}
    kept[current] = payload
    data[action] = kept


def stored_payload(data, action, current):
    payload = data.get(action, {}).get(current) or BUILT_IN_LAYOUTS.get(current)
    if payload is None and re.fullmatch(r"habbit_desk_pro_[0-9a-f]{6}_apply_layout", action):
        # A USB migration from the local profile can add the MAC suffix to the node name.
        legacy = data.get("habbit_desk_pro_apply_layout", {}).get(current)
        if legacy and layout.revision(legacy) == current:
            return legacy
    return payload


@ws.websocket_command({"type": f"{DOMAIN}/starter"})
@ws.require_admin
def starter(hass, connection, msg):
    """Start a draft independently of any screen."""
    connection.send_result(msg["id"], layout.parse(layout.STARTER_PAYLOAD))


@ws.websocket_command({"type": f"{DOMAIN}/devices"})
@ws.require_admin
@ws.async_response
async def devices(hass, connection, msg):
    """List known screens and repair an incomplete ESPHome entry once."""
    def screen_ready(action):
        return any(screen.action == action and active_revision(hass, screen) for screen in screens(hass))

    await hass.data[RECOVERY_KEY].async_recover(screen_ready)
    results = [
        {"name": screen.name, "action": screen.action, "revision": active_revision(hass, screen)}
        for screen in screens(hass)
    ]
    results.extend(
        {"name": screen.name, "action": screen.action, "revision": None, "diagnostics_missing": True}
        for screen in incomplete_entries(hass)
    )
    connection.send_result(msg["id"], results)


@ws.websocket_command({"type": f"{DOMAIN}/load", probatio.Required("node"): NODE})
@ws.require_admin
@ws.async_response
async def load(hass, connection, msg):
    """Load a previously verified snapshot."""
    store, lock = hass.data[DOMAIN]
    try:
        async with lock:
            screen, current = select_screen(hass, msg["node"])
            data = await store.async_load() or {}
            payload = stored_payload(data, screen.action, current)
            parsed = layout.parse(payload) if payload else None
            if payload and current not in BUILT_IN_LAYOUTS and current not in data.get(screen.action, {}):
                # Keep the recovered snapshot under the current node for subsequent loads.
                data.setdefault(screen.action, {})[current] = payload
                await store.async_save(data)
        connection.send_result(msg["id"], {
            "revision": current,
            "layout": parsed,
            "vacuum_bindings": vacuum_bindings_for_registry(entity_registry.async_get(hass).entities.values()),
            "battery_entity": screen.battery_entity,
            "brightness_entity": screen.brightness_entity,
            "volume_entity": screen.volume_entity,
            "assistant_entity": screen.assistant_entity,
            "speech_end_entity": screen.speech_end_entity,
            "voice_status_entity": screen.voice_status_entity,
            "firmware_update_entity": screen.firmware_update_entity,
        })
    except ValueError as error:
        connection.send_error(msg["id"], "layout_unavailable", str(error))


@ws.websocket_command({
    "type": f"{DOMAIN}/voice_model_info",
    probatio.Required("model_id"): probatio.Match(r"^(okay_nabu|hey_jarvis|hey_mycroft|library:[A-Za-z0-9_-]{1,160})\Z"),
})
@ws.require_admin
@ws.async_response
async def voice_model_info(hass, connection, msg):
    """Read the wake phrase represented by a selected library model."""
    from .voice_models import async_model_info
    try:
        connection.send_result(msg["id"], await async_model_info(hass, msg["model_id"]))
    except (ValueError, HomeAssistantError) as error:
        connection.send_error(msg["id"], "voice_model_unavailable", str(error))


@ws.websocket_command({
    "type": f"{DOMAIN}/forecast",
    probatio.Required("entity_id"): probatio.Match(r"^weather\.[a-z0-9_]+\Z"),
})
@ws.require_admin
@ws.async_response
async def forecast(hass, connection, msg):
    """Read the same daily forecast requested by the Tab5 weather page."""
    entity_id = msg["entity_id"]
    state = hass.states.get(entity_id)
    if state is None or state.state in ("unavailable", "unknown"):
        connection.send_error(msg["id"], "forecast_unavailable", "La entidad meteorológica no está disponible.")
        return
    try:
        response = await asyncio.wait_for(hass.services.async_call(
            "weather", "get_forecasts", {"entity_id": entity_id, "type": "daily"},
            blocking=True, return_response=True, context=Context(user_id=connection.user.id),
        ), timeout=10)
        data = response.get(entity_id, {}) if isinstance(response, dict) else {}
        rows = data.get("forecast", []) if isinstance(data, dict) else []
        if not isinstance(rows, list):
            raise ValueError("La entidad no ha devuelto una previsión diaria válida.")
        connection.send_result(msg["id"], {
            "entity_id": entity_id,
            "forecast": [{key: row[key] for key in (
                "datetime", "condition", "temperature", "templow", "precipitation_probability"
            ) if key in row} for row in rows if isinstance(row, dict)],
        })
    except asyncio.TimeoutError:
        connection.send_error(msg["id"], "forecast_timeout", "La consulta de previsión ha tardado demasiado.")
    except (HomeAssistantError, ValueError):
        connection.send_error(msg["id"], "forecast_unavailable", "No se pudo obtener la previsión diaria de esta entidad.")


@ws.websocket_command(
    {"type": f"{DOMAIN}/import", probatio.Required("node"): NODE, probatio.Required("backup"): str}
)
@ws.require_admin
@ws.async_response
async def import_backup(hass, connection, msg):
    """Import the existing Tab5 configuration without sending anything to it."""
    store, lock = hass.data[DOMAIN]
    try:
        async with lock:
            screen, current = select_screen(hass, msg["node"])
            payload = layout.import_payload(msg["backup"], current)
            data = await store.async_load() or {}
            remember(data, screen.action, current, payload)
            await store.async_save(data)
        connection.send_result(msg["id"], {"revision": current, "layout": layout.parse(payload)})
    except ValueError as error:
        connection.send_error(msg["id"], "invalid_backup", str(error))


async def wait_for_save(hass, screen, previous, expected, started):
    """Wait for the Tab5's confirmation of both acceptance and persistence."""
    # A saved design may restart the device to clear obsolete API imports.
    for _ in range(120):
        current = active_revision(hass, screen)
        status = hass.states.get(screen.status_entity)
        # A subscription refresh may restart the Tab5 after persisting the design.
        # The matching revision loaded from flash also confirms that save.
        if current == expected and status is not None and status.state in ("Aplicado y guardado", "Diseno cargado"):
            return
        if status is not None and status.last_updated >= started and status.state.startswith(("Rechazado:", "Error")):
            raise ValueError(status.state)
        if current is not None and current not in (previous, expected):
            raise ValueError("La revisión de la Tab5 ha cambiado. Vuelve a cargar el diseño.")
        await asyncio.sleep(0.25)
    # Repeated identical ESPHome errors may retain their old last_updated time.
    # Report the device's actual rejection instead of hiding it behind a timeout.
    current = active_revision(hass, screen)
    status = hass.states.get(screen.status_entity)
    if current == previous and status is not None and status.state.startswith(("Rechazado:", "Error")):
        raise ValueError(status.state)
    raise ValueError("La Tab5 no ha confirmado el guardado. Recarga para consultar la revisión activa.")


@ws.websocket_command(
    {
        "type": f"{DOMAIN}/save",
        probatio.Required("node"): NODE,
        probatio.Required("revision"): REVISION,
        probatio.Required("changes"): dict,
        probatio.Optional("replace", default=False): bool,
    }
)
@ws.require_admin
@ws.async_response
async def save(hass, connection, msg):
    """Save a new design or edit the active one, then confirm on the screen."""
    store, lock = hass.data[DOMAIN]
    try:
        async with lock:
            screen, current = select_screen(hass, msg["node"])
            if current != msg["revision"]:
                raise ValueError("El diseño activo ha cambiado. Vuelve a cargarlo.")
            assistant = validate_assistant_option(hass, screen, msg['changes']['assistant']) if 'assistant' in msg['changes'] else None
            speech_end = validate_speech_end_option(hass, screen, msg['changes']['speech_end']) if 'speech_end' in msg['changes'] else None
            settings_changes = msg['changes'].get('settings', {})
            if not isinstance(settings_changes, dict):
                raise ValueError('Los ajustes deben ser un objeto.')
            if 'voice' in settings_changes and not screen.voice_status_entity:
                raise FirmwareRequired()
            data = await store.async_load() or {}
            baseline = stored_payload(data, screen.action, current)
            if msg["replace"]:
                source = layout.STARTER_PAYLOAD
            elif baseline is not None:
                source = baseline
            else:
                raise ValueError("El diseño activo no está disponible para editar. Empieza un diseño nuevo.")
            payload = layout.edit(source, {key: value for key, value in msg["changes"].items() if key not in ('assistant', 'speech_end')})
            payload = layout.serialize(bind_vacuum_layout(layout.parse(payload),
                vacuum_bindings_for_registry(entity_registry.async_get(hass).entities.values())))
            if 'voice' in settings_changes:
                from .voice_models import async_preflight
                await async_preflight(hass, layout.parse(payload).get('settings', {}).get('voice', {}))
            expected = layout.revision(payload)
            if payload != baseline:
                if expected == current:
                    raise ValueError("El cambio produce la misma revisión. Modifica otra opción y vuelve a intentarlo.")
                remember(data, screen.action, expected, payload, previous=current)
                await store.async_save(data)
                if active_revision(hass, screen) != current:
                    raise ValueError("El diseño activo ha cambiado. Vuelve a cargarlo.")
                started = dt_util.utcnow()
                await hass.services.async_call(
                    "esphome", screen.action, {"layout": payload}, blocking=True,
                    context=Context(user_id=connection.user.id),
                )
                await wait_for_save(hass, screen, current, expected, started)
            # Reapplying a saved level must work even when its JSON value did
            # not change, e.g. after the physical control was adjusted locally.
            levels = settings_changes
            if "brightness" in levels and screen.brightness_entity:
                await hass.services.async_call("light", "turn_on", {"entity_id": screen.brightness_entity,
                    "brightness_pct": levels["brightness"]}, blocking=True, context=Context(user_id=connection.user.id))
            if "volume" in levels and screen.volume_entity:
                await hass.services.async_call("media_player", "volume_set", {"entity_id": screen.volume_entity,
                    "volume_level": levels["volume"] / 100}, blocking=True, context=Context(user_id=connection.user.id))
            if assistant:
                await hass.services.async_call('select', 'select_option', {'entity_id': assistant[0], 'option': assistant[1]},
                    blocking=True, context=Context(user_id=connection.user.id))
            if speech_end:
                await hass.services.async_call('select', 'select_option', {'entity_id': speech_end[0], 'option': speech_end[1]},
                    blocking=True, context=Context(user_id=connection.user.id))
        connection.send_result(msg["id"], {"revision": expected, "layout": layout.parse(payload)})
    except FirmwareRequired as error:
        send_required(connection, msg, error)
    except (HomeAssistantError, ValueError) as error:
        if str(error) == "Rechazado: Mascota no disponible":
            send_required(connection, msg, FirmwareRequired())
        else:
            connection.send_error(msg["id"], "layout_not_saved", str(error))


@ws.websocket_command({
    "type": f"{DOMAIN}/history",
    probatio.Required("entity_id"): probatio.Match(r"^sensor\.[a-z0-9_]+\Z"),
    probatio.Required("period"): probatio.Match(r"^(today|yesterday|week|month)\Z"),
})
@ws.require_admin
@ws.async_response
async def history(hass, connection, msg):
    """Read the same numeric Recorder statistics as the badge detail page."""
    entity_id, period = msg["entity_id"], msg["period"]
    now = dt_util.now()
    midnight = now.replace(hour=0, minute=0, second=0, microsecond=0)
    start = midnight
    end = now
    if period == "yesterday": start, end = midnight - timedelta(days=1), midnight
    elif period == "week": start = midnight - timedelta(days=now.weekday())
    elif period == "month": start = midnight.replace(day=1)
    aggregation = {"today": "5minute", "yesterday": "5minute", "week": "hour", "month": "day"}[period]
    try:
        response = await asyncio.wait_for(hass.services.async_call(
            "recorder", "get_statistics", {
                "statistic_ids": [entity_id], "start_time": dt_util.as_utc(start).isoformat(),
                "end_time": dt_util.as_utc(end).isoformat(), "period": aggregation, "types": ["mean", "state"],
            }, blocking=True, return_response=True, context=Context(user_id=connection.user.id),
        ), timeout=12)
        statistics = response.get("statistics", {}) if isinstance(response, dict) else {}
        rows = statistics.get(entity_id, []) if isinstance(statistics, dict) else []
        points = {}
        for row in rows if isinstance(rows, list) else []:
            if not isinstance(row, dict): continue
            stamp, value = row.get("start"), row.get("mean")
            if value is None: value = row.get("state")
            if isinstance(stamp, str):
                date = dt_util.parse_datetime(stamp)
                stamp = date.timestamp() if date is not None else None
            if (isinstance(stamp, (int, float)) and not isinstance(stamp, bool) and math.isfinite(stamp)
                    and isinstance(value, (int, float)) and not isinstance(value, bool) and math.isfinite(value)
                    and abs(value) <= 1e30 and start.timestamp() <= stamp < end.timestamp()):
                points.setdefault(stamp, value)
        state = hass.states.get(entity_id)
        attrs = state.attributes if state is not None else {}
        connection.send_result(msg["id"], {
            "entity_id": entity_id, "period": period, "start": start.timestamp(), "end": end.timestamp(),
            "points": sorted(points.items())[:300], "name": attrs.get("friendly_name", entity_id),
            "unit": attrs.get("unit_of_measurement", ""),
        })
    except asyncio.TimeoutError:
        connection.send_error(msg["id"], "history_timeout", "La consulta del histórico ha tardado demasiado.")
    except (HomeAssistantError, ValueError):
        connection.send_error(msg["id"], "history_unavailable", "No se pudo consultar el histórico de este sensor.")


@ws.websocket_command({
    "type": f"{DOMAIN}/agenda",
    probatio.Required("entities"): [probatio.Match(r"^calendar\.[a-z0-9_]+\Z")],
})
@ws.require_admin
@ws.async_response
async def agenda(hass, connection, msg):
    """Read the same fourteen-day calendar window as the Tab5."""
    entities = list(dict.fromkeys(msg["entities"]))
    if not entities:
        connection.send_result(msg["id"], {"events": []})
        return
    start = dt_util.now().replace(hour=0, minute=0, second=0, microsecond=0)
    end = start + timedelta(days=14)
    now = dt_util.now().timestamp()
    def clean(value, limit, ellipsis=False):
        text = re.sub(r"<[^>]*>", "", str(value or ""))
        text = re.sub(r"[\U0001F000-\U0001FAFF\u2600-\u27BF\uFE0F\u200D]", "", text).strip()
        return text[:limit-3] + "..." if ellipsis and len(text)>limit else text[:limit]
    try:
        response = await asyncio.wait_for(hass.services.async_call(
            "calendar", "get_events", {"entity_id": entities, "start_date_time": dt_util.as_utc(start).isoformat(),
                "end_date_time": dt_util.as_utc(end).isoformat()},
            blocking=True, return_response=True, context=Context(user_id=connection.user.id),
        ), timeout=12)
        events, seen = [], set()
        for entity in entities:
            calendar = response.get(entity, {}) if isinstance(response, dict) else {}
            state = hass.states.get(entity)
            source = clean(state.attributes.get("friendly_name", entity) if state else entity, 60)
            rows = calendar.get("events", []) if isinstance(calendar, dict) else []
            for row in rows if isinstance(rows, list) else []:
                if not isinstance(row, dict): continue
                dates = []
                for key in ("start", "end"):
                    value = row.get(key)
                    date = dt_util.parse_datetime(value + "T00:00:00" if isinstance(value,str) and len(value)==10 else value) if isinstance(value,str) else None
                    if date is not None and date.tzinfo is None: date = date.replace(tzinfo=start.tzinfo)
                    dates.append(date.timestamp() if date is not None else None)
                first, last = dates
                if first is None or last is None or last<=now or first>=end.timestamp() or first>=last: continue
                title = clean(row.get("summary"),100)
                identity = (entity,first,last,title)
                if identity in seen: continue
                seen.add(identity)
                events.append({"start":first,"end":last,"title":title,"source":source,"entity":entity,
                    "all_day":len(row["start"])==10,"location":clean(row.get("location"),80),
                    "description":clean(row.get("description"),120,True)})
        connection.send_result(msg["id"], {"events":sorted(events,key=lambda event:event["start"])[:20]})
    except asyncio.TimeoutError:
        connection.send_error(msg["id"], "agenda_timeout", "La consulta de la agenda ha tardado demasiado.")
    except (HomeAssistantError, ValueError):
        connection.send_error(msg["id"], "agenda_unavailable", "No se pudo consultar la agenda de los calendarios seleccionados.")
