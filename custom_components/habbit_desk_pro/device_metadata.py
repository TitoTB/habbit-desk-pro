"""Read device metadata without changing a state or executing an action."""
import re
import unicodedata


def humidifier_tank_binding(entries, entity_id, states):
    """Choose an unambiguous tank sensor belonging to the very same device."""
    entries = list(entries)
    source = next((entry for entry in entries if entry.entity_id == entity_id), None)
    if source is None or not source.device_id:
        return None
    state = states.get(entity_id)
    device_class = getattr(state, 'attributes', {}).get('device_class') or getattr(source, 'original_device_class', None)
    preferred = 'full' if device_class == 'dehumidifier' else 'empty' if device_class == 'humidifier' else None
    candidates = []
    for entry in entries:
        if entry.device_id != source.device_id or getattr(entry, 'disabled', False) or getattr(entry, 'disabled_by', None):
            continue
        name = ' '.join(str(value or '') for value in (entry.entity_id, getattr(entry, 'original_name', ''), getattr(entry, 'name', '')))
        name = ''.join(char for char in unicodedata.normalize('NFKD', name.lower()) if not unicodedata.combining(char))
        words = set(re.findall(r'[a-z0-9]+', name))
        if not (words & {'tank', 'deposito'} or 'water_level' in name):
            continue
        kind = None
        if entry.entity_id.startswith('binary_sensor.'):
            if words & {'full', 'lleno'}: kind = 'full'
            elif words & {'empty', 'vacio'}: kind = 'empty'
        elif entry.entity_id.startswith('sensor.'):
            sensor = states.get(entry.entity_id)
            if getattr(sensor, 'attributes', {}).get('unit_of_measurement') == '%': kind = 'level'
        if kind:
            candidates.append((3 if kind == preferred else 1 if kind == 'level' else 2, entry.entity_id, kind))
    if not candidates:
        return None
    best = max(item[0] for item in candidates)
    selected = [item for item in candidates if item[0] == best]
    return {'entity_id': selected[0][1], 'kind': selected[0][2]} if len(selected) == 1 else None

def device_metadata(hass, entity_id, entries=()):
    state=hass.states.get(entity_id)
    result = {"entity_id":entity_id,"last_updated":state.last_updated.timestamp() if state else None}
    if entity_id.startswith('humidifier.'):
        result['tank'] = humidifier_tank_binding(entries, entity_id, hass.states)
    return result


def screen_level_entities(entries, device_id):
    """Resolve the controls published by the physical screen."""
    result = {}
    for entry in entries:
        if not device_id or entry.device_id != device_id or entry.disabled:
            continue
        if entry.domain == "light" and entry.original_name == "Brillo de pantalla":
            result["brightness_entity"] = entry.entity_id
        elif entry.domain == "media_player" and entry.original_name == "Altavoz":
            result["volume_entity"] = entry.entity_id
        elif (entry.domain == "select" and getattr(entry, "platform", None) == "esphome"
              and getattr(entry, "unique_id", "").endswith("-pipeline")):
            result["assistant_entity"] = entry.entity_id
        elif (entry.domain == "select" and getattr(entry, "platform", None) == "esphome"
              and getattr(entry, "unique_id", "").endswith("-vad_sensitivity")):
            result["speech_end_entity"] = entry.entity_id
        elif entry.domain == 'sensor' and entry.original_name == 'Estado de voz':
            result['voice_status_entity'] = entry.entity_id
        elif entry.domain == "update" and entry.original_name == "Firmware Habbit Desk PRO":
            result["firmware_update_entity"] = entry.entity_id
    return result


def screen_assistant_state(hass, screen):
    """Use only the primary Assist pipeline selector of this physical Tab5."""
    entity_id = getattr(screen, 'assistant_entity', None)
    state = hass.states.get(entity_id) if entity_id else None
    available = state is not None and state.state not in ('unknown', 'unavailable')
    options = getattr(state, 'attributes', {}).get('options', [])
    options = [option for option in options if isinstance(option, str) and option] if isinstance(options, (list, tuple)) else []
    return {'entity_id': entity_id, 'available': available and state.state in options,
            'current': state.state if available else None, 'options': options}


def validate_assistant_option(hass, screen, config):
    if not isinstance(config, dict) or set(config) != {'option'} or not isinstance(config['option'], str):
        raise ValueError('Selecciona un asistente de voz válido.')
    state = screen_assistant_state(hass, screen)
    if not state['available'] or config['option'] not in state['options']:
        raise ValueError('El asistente de voz no está disponible en esta Tab5. Recarga sus ajustes.')
    return state['entity_id'], config['option']


def validate_speech_end_option(hass, screen, config):
    entity_id = getattr(screen, 'speech_end_entity', None)
    state = hass.states.get(entity_id) if entity_id else None
    options = getattr(state, 'attributes', {}).get('options', [])
    if not isinstance(config, dict) or set(config) != {'option'} or not isinstance(config['option'], str) or state is None or state.state in ('unknown', 'unavailable') or config['option'] not in options:
        raise ValueError('La detección de fin de habla no está disponible en esta Tab5. Recarga sus ajustes.')
    return entity_id, config['option']
