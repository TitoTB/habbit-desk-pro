"""Fetch only selected wake models and serve bounded chunks over the ESPHome API."""
import asyncio
import base64
from collections import OrderedDict
import hashlib
import json
import aiohttp
from urllib.parse import urljoin, urlsplit

from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers.aiohttp_client import async_get_clientsession
from .voice_config import PREDEFINED, model_manifest_url, validate_voice

MAX_MODEL_SIZE = 1024 * 1024
CHUNK_SIZE = 4096


async def async_model_info(hass, model_id):
    """Resolve a display name without downloading weights or enabling listening."""
    url = model_manifest_url(model_id)
    if model_id in PREDEFINED:
        return {'id': model_id, 'wake_word': PREDEFINED[model_id]}
    state = hass.data.setdefault('habbit_desk_pro_voice_labels', {'cache': OrderedDict(), 'lock': asyncio.Lock()})
    async with state['lock']:
        cache = state['cache']
        if model_id in cache:
            cache.move_to_end(model_id)
            return cache[model_id]
        try:
            manifest = json.loads(await read_bounded(hass, url, 32768))
            word = manifest.get('wake_word') if isinstance(manifest, dict) else None
            if not isinstance(word, str) or not 1 <= len(word.strip()) <= 120:
                raise ValueError('El manifiesto no indica una palabra de activación válida.')
        except (ValueError, OSError, asyncio.TimeoutError, aiohttp.ClientError) as error:
            raise HomeAssistantError(str(error)) from error
        info = {'id': model_id, 'wake_word': word.strip()}
        cache[model_id] = info
        while len(cache) > 6:
            cache.popitem(last=False)
        return info


def checked_url(url):
    parts = urlsplit(url)
    if parts.scheme != 'https' or parts.username or parts.password or parts.port not in (None, 443) or parts.hostname not in ('microwakeword.com', 'www.microwakeword.com', 'raw.githubusercontent.com'):
        raise ValueError('El modelo debe proceder de microWakeWord o del repositorio oficial de ESPHome.')
    return url


async def read_bounded(hass, url, maximum):
    session = async_get_clientsession(hass)
    for _ in range(5):
        async with session.get(checked_url(url), allow_redirects=False, timeout=30) as response:
            if response.status in (301, 302, 303, 307, 308):
                url = urljoin(url, response.headers.get('Location', ''))
                continue
            if response.status != 200:
                raise ValueError(f'No se puede descargar el modelo (HTTP {response.status}). Comprueba la ID y su disponibilidad en la biblioteca.')
            data = bytearray()
            async for chunk in response.content.iter_chunked(16384):
                data.extend(chunk)
                if len(data) > maximum:
                    raise ValueError('El modelo supera el tamaño admitido por la Tab5.')
            return bytes(data)
    raise ValueError('Demasiadas redirecciones al descargar el modelo.')


def model_metadata(manifest, data):
    if not isinstance(manifest, dict) or manifest.get('type') != 'micro' or manifest.get('version') != 2 or len(data) < 8 or data[4:8] != b'TFL3':
        raise ValueError('El archivo no es un modelo microWakeWord v2 compatible.')
    params = manifest.get('micro', {})
    if not isinstance(params, dict):
        raise ValueError('El manifiesto no contiene parámetros microWakeWord válidos.')
    cutoff, window, arena = params.get('probability_cutoff'), params.get('sliding_window_size'), params.get('tensor_arena_size')
    word, languages = manifest.get('wake_word'), manifest.get('trained_languages', [])
    if (type(cutoff) not in (int, float) or not 0 < cutoff <= 1 or type(window) is not int or not 1 <= window <= 20 or type(arena) is not int or not 1 <= arena <= 2 * MAX_MODEL_SIZE or params.get('feature_step_size') != 10 or not isinstance(word, str) or not 1 <= len(word) <= 120 or not isinstance(languages, list) or len(languages) > 20 or any(not isinstance(lang, str) or len(lang) > 20 for lang in languages)):
        raise ValueError('El modelo requiere parámetros que no admite esta Tab5 (paso de características: 10 ms).')
    return {'size': len(data), 'sha256': hashlib.sha256(data).hexdigest(), 'threshold': round(cutoff * 255),
            'window': window, 'arena': arena, 'word': word, 'languages': languages}


async def async_model(hass, model_id):
    state = hass.data.setdefault('habbit_desk_pro_voice_models', {'cache': OrderedDict(), 'lock': asyncio.Lock()})
    async with state['lock']:
        cache = state['cache']
        if model_id in cache:
            cache.move_to_end(model_id)
            return cache[model_id]
        try:
            url = model_manifest_url(model_id)
            manifest = json.loads(await read_bounded(hass, url, 32768))
            if not isinstance(manifest, dict) or not isinstance(manifest.get('model'), str):
                raise ValueError('La ID no devuelve un manifiesto con un modelo válido.')
            data = await read_bounded(hass, urljoin(url, manifest['model']), MAX_MODEL_SIZE)
            metadata = model_metadata(manifest, data)
        except (ValueError, OSError, asyncio.TimeoutError, aiohttp.ClientError) as error:
            raise HomeAssistantError(str(error)) from error
        cache[model_id] = (metadata, data)
        while len(cache) > 6:
            cache.popitem(last=False)
        return cache[model_id]


async def async_preflight(hass, config):
    validate_voice(config)
    if config.get('wake_enabled'):
        for model_id in config['wake_models']:
            await async_model(hass, model_id)


async def async_model_chunk(hass, node, model_id, offset, expected_hash=''):
    # A node can fetch only a model selected in its confirmed, active design.
    from . import editor, layout
    screen, current = editor.select_screen(hass, node)
    store, _ = hass.data[editor.DOMAIN]
    payload = editor.stored_payload(await store.async_load() or {}, screen.action, current)
    config = layout.parse(payload).get('settings', {}).get('voice', {}) if payload else {}
    if not config.get('wake_enabled') or model_id not in config.get('wake_models', []):
        raise HomeAssistantError('Este modelo no está seleccionado en el diseño activo de esta Tab5.')
    metadata, data = await async_model(hass, model_id)
    if type(offset) is not int or not 0 <= offset < len(data) or expected_hash and expected_hash != metadata['sha256']:
        raise HomeAssistantError('La descarga del modelo ha cambiado. Vuelve a intentarlo.')
    chunk = data[offset:offset + CHUNK_SIZE]
    return {**metadata, 'id': model_id, 'offset': offset, 'data': base64.b64encode(chunk).decode('ascii')}
