import importlib.util
from pathlib import Path
import unittest

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('voice_config', ROOT/'custom_components/habbit_desk_pro/voice_config.py')
voice = importlib.util.module_from_spec(spec); spec.loader.exec_module(voice)


class VoiceConfigTests(unittest.TestCase):
    def test_manual_default_has_no_models(self):
        voice.validate_voice(voice.VOICE_DEFAULTS)
        self.assertFalse(voice.VOICE_DEFAULTS['wake_enabled'])
        self.assertEqual(voice.VOICE_DEFAULTS['wake_models'], [])

    def test_selected_models_and_explicit_library_id(self):
        voice.validate_voice({**voice.VOICE_DEFAULTS,'wake_enabled':True,'wake_models':['okay_nabu','library:abc-123_X']})
        self.assertEqual(voice.model_manifest_url('library:abc-123_X'),'https://microwakeword.com/api/models/abc-123_X/manifest.json')
        self.assertTrue(voice.model_manifest_url('hey_jarvis').endswith('/models/v2/hey_jarvis.json'))

    def test_invalid_fields_models_and_numeric_bounds(self):
        for config in ({'wake_enabled':True},{'wake_models':['okay_nabu','okay_nabu']},{'wake_models':['library:../private']},
                       {'wake_models':['https://127.0.0.1/model.json']},{'wake_models':['library:a']*4},
                       {'microphone_muted':1},{'vad_threshold':0.5}):
            with self.subTest(config=config),self.assertRaises(ValueError):voice.validate_voice(config)
        for key,(low,high) in voice.LIMITS.items():
            voice.validate_voice({key:low});voice.validate_voice({key:high})
            for value in (low-1,high+1,True,'2',2.5):
                with self.subTest(key=key,value=value),self.assertRaises(ValueError):voice.validate_voice({key:value})


if __name__ == '__main__':unittest.main()
