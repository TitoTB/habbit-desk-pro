"""Resolve robot readings from enabled entities on the same HA device."""
from copy import deepcopy
import re
import unicodedata

ROLES = {
    'progress_entity': ({'clean_percent', 'cleaning_progress'}, {'clean percent', 'cleaning progress', 'progreso de la limpieza', 'progreso de limpieza'}),
    'room_entity': ({'current_room'}, {'current room', 'habitacion actual'}),
    'elapsed_entity': ({'cleaning_time'}, {'cleaning time', 'tiempo de limpieza'}),
    'error_entity': ({'vacuum_error', 'error'}, {'vacuum error', 'error de aspirador', 'error del robot'}),
}

def _get(entry, key, default=None):
    return entry.get(key, default) if isinstance(entry, dict) else getattr(entry, key, default)

def _words(value):
    value=''.join(char for char in unicodedata.normalize('NFKD', str(value or '').lower()) if not unicodedata.combining(char))
    return ' '.join(re.findall(r'[a-z0-9]+', value))

def vacuum_bindings_for_registry(entries):
    entries=list(entries)
    result={}
    for robot in entries:
        entity=_get(robot,'entity_id','')
        device=_get(robot,'device_id')
        if not entity.startswith('vacuum.') or not device:continue
        bindings={}
        for role,(keys,names) in ROLES.items():
            candidates=[]
            for entry in entries:
                candidate=_get(entry,'entity_id','')
                domains=('sensor.','binary_sensor.') if role=='error_entity' else ('sensor.','select.') if role=='room_entity' else ('sensor.',)
                if (_get(entry,'device_id')!=device or _get(entry,'disabled',False) or _get(entry,'disabled_by')
                        or not candidate.startswith(domains)):continue
                translation=_get(entry,'translation_key','')
                name=_words(_get(entry,'original_name') or _get(entry,'name'))
                suffix=_words(candidate.split('.',1)[-1])
                if translation not in keys and set((name or suffix).split()) & {'total','remaining','restante','last','ultima','ultimo'}:continue
                score=100 if translation in keys else 50 if name in names else 25 if any(suffix==value or suffix.endswith(' '+value) for value in names) else 0
                if score:candidates.append((score,candidate))
            if candidates:
                best=max(score for score,_ in candidates)
                matches={candidate for score,candidate in candidates if score==best}
                if len(matches)==1:bindings[role]=matches.pop()
        if bindings:result[entity]=bindings
    return result

def bind_vacuum_layout(value, bindings):
    """Keep explicit/legacy bindings and both manual fields; fill absent readings."""
    result=deepcopy(value)
    favorites=result.get('favorites') or {}
    for key in ('devices','items'):
        for item in favorites.get(key,[]):
            if 'printer' in item:continue
            robot=next((entity for entity in item.get('entities') or [item.get('entity','')] if entity.startswith('vacuum.')),None)
            if robot not in bindings:continue
            config=item.setdefault('vacuum',{})
            for role,entity in bindings[robot].items():
                if not config.get(role):config[role]=entity
    return result
