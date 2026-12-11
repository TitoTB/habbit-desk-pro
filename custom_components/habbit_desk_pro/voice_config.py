"""Shared, bounded settings for the Tab5 voice controller."""
import re

PREDEFINED = {'okay_nabu': 'Okay Nabu', 'hey_jarvis': 'Hey Jarvis', 'hey_mycroft': 'Hey Mycroft'}
VOICE_DEFAULTS = {'wake_enabled': False, 'microphone_muted': False, 'wake_models': [],
                  'sensitivity': 50, 'microphone_gain': 1, 'noise_suppression': 0,
                  'auto_gain': 0, 'conversation_timeout': 300, 'max_listening_seconds': 60,
                  'wake_cooldown_seconds': 2}
LIMITS = {'sensitivity': (0, 100), 'microphone_gain': (1, 64), 'noise_suppression': (0, 4),
          'auto_gain': (0, 31), 'conversation_timeout': (1, 3600), 'max_listening_seconds': (5, 120),
          'wake_cooldown_seconds': (0, 10)}


def valid_model_id(value):
    return isinstance(value, str) and (value in PREDEFINED or bool(re.fullmatch(r'library:[A-Za-z0-9_-]{1,160}', value)))


def validate_voice(config):
    if not isinstance(config, dict) or set(config) - VOICE_DEFAULTS.keys():
        raise ValueError('Configuración del asistente incompatible.')
    for key, value in config.items():
        if key in ('wake_enabled', 'microphone_muted'):
            if type(value) is not bool:
                raise ValueError('La activación y el silencio del micrófono deben ser interruptores.')
        elif key == 'wake_models':
            if not isinstance(value, list) or len(value) > 3 or any(not valid_model_id(model) for model in value) or len(set(value)) != len(value):
                raise ValueError('Selecciona hasta tres modelos distintos y válidos de palabra de activación.')
        elif type(value) is not int or not LIMITS[key][0] <= value <= LIMITS[key][1]:
            raise ValueError('Valor fuera de rango en los ajustes de voz: ' + key)
    if config.get('wake_enabled') and not config.get('wake_models'):
        raise ValueError('Añade al menos una palabra de activación antes de activarla.')


def model_manifest_url(model_id):
    if not valid_model_id(model_id):
        raise ValueError('ID de modelo no válida.')
    if model_id in PREDEFINED:
        return f'https://raw.githubusercontent.com/esphome/micro-wake-word-models/main/models/v2/{model_id}.json'
    return f'https://microwakeword.com/api/models/{model_id[8:]}/manifest.json'
