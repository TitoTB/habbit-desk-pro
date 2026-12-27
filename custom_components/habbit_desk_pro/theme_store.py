"""Administrator-only theme library and per-screen restoration."""

import asyncio
from base64 import b64encode
from datetime import timedelta
import logging

import probatio
from homeassistant.components import websocket_api as ws
from homeassistant.core import Context
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import entity_registry
from homeassistant.helpers.event import async_track_time_interval
from homeassistant.helpers.storage import Store

from . import editor
from .firmware_update import FirmwareRequired, project_version, send_required, supports_firmware_offer
from .theme_package import MAX_ENCODED, read_package
from .theme_transfer import CHUNK_SIZE, FONTS, MASCOTS, customize_theme, make_payload

STORE_KEY = "habbit_desk_pro.themes"
ASSIGNMENTS_KEY = "habbit_desk_pro.theme_assignments"
RETRYABLE_THEME_STATES = {"error:assets", "error:storage", "error:memory", "error:timeout"}
_LOGGER = logging.getLogger(__name__)


def register(hass):
    hass.data[STORE_KEY] = (Store(hass, 1, STORE_KEY), asyncio.Lock())
    assignments = ThemeAssignments(hass)
    hass.data[ASSIGNMENTS_KEY] = assignments
    async_track_time_interval(hass, assignments.restore, timedelta(seconds=10))
    for command in (themes_list, themes_import, themes_get, theme_state, theme_active, theme_apply, theme_customize):
        ws.async_register_command(hass, command)


def summary(theme):
    return {key: theme[key] for key in ("id", "name", "version", "overrides") if key in theme}


@ws.websocket_command({"type": "habbit_desk_pro/themes/list"})
@ws.require_admin
@ws.async_response
async def themes_list(hass, connection, msg):
    store, lock = hass.data[STORE_KEY]
    async with lock:
        themes = await store.async_load() or {}
        result = sorted((summary(theme) for theme in themes.values()), key=lambda theme: theme["name"].casefold())
    connection.send_result(msg["id"], result)


@ws.websocket_command({"type": "habbit_desk_pro/themes/get", probatio.Required("theme_id"): str})
@ws.require_admin
@ws.async_response
async def themes_get(hass, connection, msg):
    store, lock = hass.data[STORE_KEY]
    async with lock:
        themes = await store.async_load() or {}
        theme = themes.get(msg["theme_id"])
    if theme is None:
        connection.send_error(msg["id"], "theme_missing", "El tema ya no está disponible.")
        return
    connection.send_result(msg["id"], theme)


@ws.websocket_command({"type": "habbit_desk_pro/themes/import",
                       probatio.Required("package"): probatio.All(str, probatio.Length(max=MAX_ENCODED))})
@ws.require_admin
@ws.async_response
async def themes_import(hass, connection, msg):
    try:
        theme = await hass.async_add_executor_job(read_package, msg["package"])
    except ValueError as error:
        connection.send_error(msg["id"], "invalid_theme", str(error))
        return
    store, lock = hass.data[STORE_KEY]
    async with lock:
        themes = await store.async_load() or {}
        if theme["id"] not in themes and len(themes) >= 12:
            connection.send_error(msg["id"], "theme_library_full", "La biblioteca local admite hasta 12 temas.")
            return
        await store.async_save({**themes, theme["id"]: theme})
    connection.send_result(msg["id"], theme)


def _theme_action(hass, screen):
    node_name = screen.action.removesuffix("_apply_layout")
    stored_action = node_name + "_store_theme_chunk"
    for suffix in ("_v4", "_v3", "_v2"):
        if hass.services.has_service("esphome", stored_action + suffix):
            stored_action += suffix
            break
    on_device = hass.services.has_service("esphome", stored_action)
    action = stored_action if on_device else node_name + "_preview_theme_chunk"
    if not hass.services.has_service("esphome", action):
        return None
    return action, on_device


def _target(hass, screen):
    """Associate the theme action with the same ESPHome device as the layout."""
    transport = _theme_action(hass, screen)
    if not transport:
        return None
    action, on_device = transport
    registry = entity_registry.async_get(hass)
    revision = registry.async_get(screen.revision_entity)
    if revision is None:
        return None
    entries = entity_registry.async_entries_for_config_entry(registry, revision.config_entry_id)
    for entry in entries:
        if (entry.device_id == revision.device_id and not entry.disabled
                and entry.original_name == "Estado del tema local"):
            return action, entry.entity_id, on_device
    return None


def _theme_features(action):
    return (action.endswith(("_store_theme_chunk_v2", "_store_theme_chunk_v3", "_store_theme_chunk_v4")),
            action.endswith(("_store_theme_chunk_v3", "_store_theme_chunk_v4")),
            action.endswith("_store_theme_chunk_v4"))


class ThemeAssignments:
    def __init__(self, hass):
        self.hass = hass
        self.store = Store(hass, 1, ASSIGNMENTS_KEY)
        self.assignment_lock = asyncio.Lock()
        self.device_locks = {}
        self.retry_after = {}

    def state(self, entity):
        state = self.hass.states.get(entity)
        return state.state if state else None

    async def transport(self, target, digest, payload, context=None):
        action, entity, on_device = target
        expected = f"active:{digest}" if payload else "original"
        if self.state(entity) == expected:
            return
        if self.state(entity) in (None, "unknown", "unavailable"):
            raise HomeAssistantError("El diagnóstico de temas de la Tab5 no está disponible.")
        async with asyncio.timeout(90):
            if payload:
                for offset in range(0, len(payload), CHUNK_SIZE):
                    data = b64encode(payload[offset:offset + CHUNK_SIZE]).decode("ascii")
                    params = {"offset": offset, "sha256": digest, "data": data}
                    if on_device:
                        params["size"] = len(payload)
                    await self.hass.services.async_call("esphome", action, params, blocking=True, context=context)
                    await asyncio.sleep(.035)
            else:
                params = {"offset": -1, "sha256": "", "data": ""}
                if on_device:
                    params["size"] = 0
                await self.hass.services.async_call("esphome", action, params, blocking=True, context=context)
            if on_device:
                # The ESPHome diagnostic publishes once per second.
                await asyncio.sleep(1.05)
            while self.state(entity) != expected:
                status = self.state(entity)
                if status == "error:assets":
                    raise HomeAssistantError("La Tab5 no pudo abrir las imágenes del tema.")
                if status == "error:storage":
                    raise HomeAssistantError("La Tab5 no pudo guardar el tema en su memoria.")
                await asyncio.sleep(.25)

    async def apply(self, node, target, theme, context):
        lock = self.device_locks.setdefault(node, asyncio.Lock())
        async with lock:
            return await self._apply_locked(node, target, theme, context)

    async def _apply_locked(self, node, target, theme, context, base_theme=None):
        digest, payload = (await self.hass.async_add_executor_job(
                               make_payload, theme, target[2], *_theme_features(target[0]))
                           if theme else ("", b""))
        await self.transport(target, digest, payload, context)
        assignment = {"theme": theme, "digest": digest, "on_device": target[2]}
        if base_theme is not None:
            assignment["base_theme"] = base_theme
        async with self.assignment_lock:
            records = await self.store.async_load() or {}
            await self.store.async_save({**records, node: assignment})
        return assignment

    async def customize(self, node, target, expected, changes, context):
        lock = self.device_locks.setdefault(node, asyncio.Lock())
        async with lock:
            status, theme, assignment = await _active_theme(self.hass, self, node, target)
            retrying = status in RETRYABLE_THEME_STATES and expected == f"active:{assignment.get('digest')}"
            if not theme or (status != expected and not retrying):
                raise ValueError("El tema activo ha cambiado. Revisa las opciones de la Tab5.")
            if not _can_customize(target, status, theme, assignment):
                raise ValueError("La Tab5 debe estar conectada y admitir temas guardados.")
            base = assignment.get("base_theme") if theme is assignment.get("theme") else None
            base = base or theme
            overrides = {**theme.get("overrides", {}), **changes}
            overrides = {key: value for key, value in overrides.items() if value}
            effective = await self.hass.async_add_executor_job(customize_theme, base, overrides)
            saved = await self._apply_locked(node, target, effective, context, base if overrides else None)
            return {"entity": target[1], "status": "active:" + saved["digest"],
                    "theme": effective, "customizable": True,
                    "defaults": _customization_defaults(effective, saved)}

    async def restore(self, now):
        async with self.assignment_lock:
            records = await self.store.async_load() or {}
        if not records:
            return
        for screen in editor.screens(self.hass):
            node = screen.action
            lock = self.device_locks.setdefault(node, asyncio.Lock())
            if node not in records or lock.locked() or self.retry_after.get(node, 0) > now.timestamp():
                continue
            target = _target(self.hass, screen)
            if not target:
                continue
            async with lock:
                async with self.assignment_lock:
                    assignment = (await self.store.async_load() or {}).get(node)
                if assignment is None:
                    continue
                if target[2] and assignment.get("on_device"):
                    continue
                theme, digest = assignment["theme"], assignment["digest"]
                expected = f"active:{digest}" if theme else "original"
                if self.state(target[1]) in (None, "unknown", "unavailable"):
                    continue
                if self.state(target[1]) == expected and not target[2]:
                    continue
                try:
                    new_digest, payload = (await self.hass.async_add_executor_job(
                                                make_payload, theme, target[2], *_theme_features(target[0]))
                                           if theme else ("", b""))
                    await self.transport(target, new_digest, payload)
                    if new_digest != digest or target[2]:
                        async with self.assignment_lock:
                            latest = await self.store.async_load() or {}
                            await self.store.async_save({
                                **latest, node: {**assignment, "digest": new_digest, "on_device": target[2]}
                            })
                except (HomeAssistantError, OSError, ValueError, TimeoutError) as error:
                    self.retry_after[node] = now.timestamp() + 120
                    _LOGGER.warning("Theme restore for %s will be retried: %s", node, type(error).__name__)


@ws.websocket_command({"type": "habbit_desk_pro/themes/state", probatio.Required("node"): editor.NODE})
@ws.require_admin
@ws.async_response
async def theme_state(hass, connection, msg):
    node = msg["node"]
    screen = next((screen for screen in editor.screens(hass) if screen.action == node), None)
    assignments = hass.data[ASSIGNMENTS_KEY]
    async with assignments.assignment_lock:
        assignment = (await assignments.store.async_load() or {}).get(node)
    theme = assignment["theme"] if assignment else None
    target = _target(hass, screen) if screen else None
    connection.send_result(msg["id"], {"supported": target is not None,
                                       "firmware_required": bool(screen and not target and not _theme_action(hass, screen)),
                                       "saved": assignment is not None,
                                       "on_device": bool(target and target[2] and assignment and assignment.get("on_device")),
                                       "theme": summary(theme) if theme else None})


def _find_theme_by_digest(candidates, digest, on_device, progress_cards=False, screen_colors=False, progress_scale=False):
    """Resolve themes installed outside the panel by comparing the actual payload."""
    for theme in candidates:
        try:
            candidate, _ = make_payload(theme, on_device, progress_cards, screen_colors, progress_scale)
            if candidate != digest and progress_scale and "fill_scale" in theme["appearance"].get("progress_cards", {}):
                candidate, _ = make_payload(theme, on_device, progress_cards, screen_colors)
            if candidate != digest and screen_colors and {"devices", "screensaver"} & theme["appearance"].keys():
                candidate, _ = make_payload(theme, on_device, progress_cards)
            if candidate != digest and progress_cards and theme["appearance"].get("progress_cards"):
                candidate, _ = make_payload(theme, on_device)
        except (ValueError, OSError):
            continue
        if candidate == digest:
            return theme
    return None


async def _active_theme(hass, assignments, node, target):
    async with assignments.assignment_lock:
        assignment = (await assignments.store.async_load() or {}).get(node, {})
    theme = assignment.get("theme")
    entity = target[1] if target else None
    status = assignments.state(entity) if entity else None
    if status == "original":
        theme = None
    elif status and status.startswith("active:"):
        digest = status.removeprefix("active:")
        if not theme or assignment.get("digest") != digest:
            store, lock = hass.data[STORE_KEY]
            async with lock:
                imported = list((await store.async_load() or {}).values())
            candidates = ([theme] if theme else []) + [item for item in imported if item != theme]
            theme = await hass.async_add_executor_job(
                _find_theme_by_digest, candidates, digest, target[2], *_theme_features(target[0]))
    return status, theme, assignment


def _can_customize(target, status, theme, assignment):
    return bool(target and target[2] and theme and status
                and (status.startswith("active:") or
                     (status in RETRYABLE_THEME_STATES and assignment.get("on_device"))))


def _customization_defaults(theme, assignment):
    base = assignment.get("base_theme") if theme is assignment.get("theme") else None
    if base is None:
        return None
    defaults = {"font": base["appearance"].get("typography", {}).get("family", "outfit")}
    if theme.get("overrides", {}).get("mascot"):
        mascot = base["appearance"]["mascot"]
        defaults["mascot"] = mascot
        defaults["images"] = {mascot[key]: base["images"][mascot[key]] for key in ("primary", "secondary")}
    return defaults


@ws.websocket_command({"type": "habbit_desk_pro/themes/active", probatio.Required("node"): editor.NODE})
@ws.require_admin
@ws.async_response
async def theme_active(hass, connection, msg):
    """Return the theme that belongs to the selected screen and current diagnostic."""
    node = msg["node"]
    screen = next((screen for screen in editor.screens(hass) if screen.action == node), None)
    target = _target(hass, screen) if screen else None
    status, theme, assignment = await _active_theme(hass, hass.data[ASSIGNMENTS_KEY], node, target)
    connection.send_result(msg["id"], {
        "entity": target[1] if target else None, "status": status, "theme": theme,
        "customizable": _can_customize(target, status, theme, assignment),
        "defaults": _customization_defaults(theme, assignment),
    })


@ws.websocket_command({"type": "habbit_desk_pro/themes/customize",
                       probatio.Required("node"): editor.NODE,
                       probatio.Required("status"): probatio.Match(
                           r"^(?:active:[a-f0-9]{64}|error:(?:assets|storage|memory|timeout))\Z"),
                       probatio.Required("changes"): dict})
@ws.require_admin
@ws.async_response
async def theme_customize(hass, connection, msg):
    try:
        changes = msg["changes"]
        allowed = {"font": (*FONTS, ""), "mascot": (*MASCOTS, "")}
        if not changes or any(key not in allowed or value not in allowed[key] for key, value in changes.items()):
            raise ValueError("Selecciona una tipografía o una mascota disponible.")
        screen, _ = editor.select_screen(hass, msg["node"])
        target = _target(hass, screen)
        if not target or not target[2]:
            raise ValueError("Esta Tab5 todavía no admite temas guardados.")
        result = await hass.data[ASSIGNMENTS_KEY].customize(
            screen.action, target, msg["status"], changes, Context(user_id=connection.user.id))
    except TimeoutError:
        connection.send_error(msg["id"], "theme_timeout", "La Tab5 no ha confirmado la personalización.")
        return
    except (ValueError, HomeAssistantError, OSError) as error:
        connection.send_error(msg["id"], "theme_unavailable", str(error))
        return
    connection.send_result(msg["id"], result)


@ws.websocket_command({"type": "habbit_desk_pro/themes/apply", probatio.Required("node"): editor.NODE,
                       probatio.Required("theme_id"): str})
@ws.require_admin
@ws.async_response
async def theme_apply(hass, connection, msg):
    try:
        screen, _ = editor.select_screen(hass, msg["node"])
        target = _target(hass, screen)
        if target is None:
            if not _theme_action(hass, screen):
                raise FirmwareRequired()
            raise ValueError("El diagnóstico de temas de la Tab5 no está disponible.")
        theme = None
        if msg["theme_id"]:
            store, lock = hass.data[STORE_KEY]
            async with lock:
                theme = (await store.async_load() or {}).get(msg["theme_id"])
            if theme is None:
                raise ValueError("El tema ya no está disponible.")
            appearance = theme["appearance"]
            if not target[2] and appearance.get("mascot", {}).get("animation") in ("crossfade", "projection"):
                raise FirmwareRequired("theme_projection" if appearance["mascot"]["animation"] == "projection" else "")
            if appearance.get("mascot", {}).get("animation") == "projection" and not _theme_features(target[0])[2]:
                if not supports_firmware_offer(project_version(hass, screen), "theme_projection"):
                    raise FirmwareRequired("theme_projection")
            if "fill_scale" in appearance.get("progress_cards", {}) and not _theme_features(target[0])[2]:
                raise FirmwareRequired("theme_progress_scale")
        assignment = await hass.data[ASSIGNMENTS_KEY].apply(
            screen.action, target, theme, Context(user_id=connection.user.id)
        )
    except FirmwareRequired as error:
        send_required(connection, msg, error)
        return
    except TimeoutError:
        connection.send_error(msg["id"], "theme_timeout", "La Tab5 no ha confirmado el cambio de tema.")
        return
    except (ValueError, HomeAssistantError, OSError) as error:
        connection.send_error(msg["id"], "theme_unavailable", str(error))
        return
    connection.send_result(msg["id"], {"saved": True, "supported": True, "on_device": assignment["on_device"],
                                       "theme": summary(theme) if theme else None})
