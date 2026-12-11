import asyncio
import base64
import importlib.util
import json
from pathlib import Path
import sys
from types import ModuleType, SimpleNamespace
import unittest
from unittest.mock import patch

ROOT=Path(__file__).resolve().parents[1]
package=ModuleType('_habbit_voice_test');package.__path__=[str(ROOT/'custom_components/habbit_desk_pro')]
exceptions=ModuleType('homeassistant.exceptions');exceptions.HomeAssistantError=RuntimeError
client=ModuleType('homeassistant.helpers.aiohttp_client');client.async_get_clientsession=lambda _:None
http=ModuleType('aiohttp');http.ClientError=type('ClientError',(Exception,),{})
with patch.dict(sys.modules,{'_habbit_voice_test':package,'homeassistant.exceptions':exceptions,'homeassistant.helpers.aiohttp_client':client,'aiohttp':http}):
    import importlib
    models=importlib.import_module('_habbit_voice_test.voice_models')
    layout=importlib.import_module('_habbit_voice_test.layout')
    voice=importlib.import_module('_habbit_voice_test.voice_config')

MANIFEST={'type':'micro','version':2,'wake_word':'Test word','model':'test.tflite','trained_languages':['en'],
          'micro':{'probability_cutoff':0.97,'sliding_window_size':5,'feature_step_size':10,'tensor_arena_size':26080}}
DATA=b'\x08\x00\x00\x00TFL3'+bytes(9992)


class VoiceModelsTests(unittest.IsolatedAsyncioTestCase):
    async def test_library_name_reads_only_manifest_and_reuses_cache(self):
        calls=[]
        async def read(hass,url,maximum):
            calls.append((url,maximum))
            return json.dumps({**MANIFEST,'wake_word':'Hola Habbit'}).encode()
        hass=SimpleNamespace(data={})
        with patch.object(models,'read_bounded',read):
            info=await models.async_model_info(hass,'library:3941')
            self.assertEqual(info,{'id':'library:3941','wake_word':'Hola Habbit'})
            self.assertEqual(await models.async_model_info(hass,'library:3941'),info)
            self.assertEqual(calls,[(voice.model_manifest_url('library:3941'),32768)])
            self.assertEqual(await models.async_model_info(hass,'hey_jarvis'),{'id':'hey_jarvis','wake_word':'Hey Jarvis'})
            self.assertEqual(len(calls),1)

    async def test_missing_word_is_not_cached_and_can_be_retried(self):
        hass=SimpleNamespace(data={})
        async def invalid(*_):return json.dumps({'wake_word':'   '}).encode()
        async def valid(*_):return json.dumps(MANIFEST).encode()
        with patch.object(models,'read_bounded',invalid):
            with self.assertRaises(RuntimeError):await models.async_model_info(hass,'library:3941')
        with patch.object(models,'read_bounded',valid):
            self.assertEqual((await models.async_model_info(hass,'library:3941'))['wake_word'],'Test word')

    async def test_only_selected_models_are_downloaded_and_cached(self):
        calls=[]
        async def read(hass,url,maximum):
            calls.append(url)
            return json.dumps(MANIFEST).encode() if url.endswith('.json') else DATA
        hass=SimpleNamespace(data={})
        with patch.object(models,'read_bounded',read):
            await models.async_preflight(hass,{'wake_enabled':False,'wake_models':['hey_jarvis']})
            self.assertEqual(calls,[])
            await models.async_preflight(hass,{'wake_enabled':True,'wake_models':['hey_jarvis']})
            self.assertEqual(len(calls),2)
            self.assertIn('hey_jarvis',calls[0]);self.assertNotIn('okay_nabu',' '.join(calls))
            await models.async_preflight(hass,{'wake_enabled':True,'wake_models':['hey_jarvis']})
            self.assertEqual(len(calls),2)

    async def test_chunks_are_scoped_to_active_design_and_hash(self):
        config={'settings':{'voice':{'wake_enabled':True,'wake_models':['hey_jarvis']}}}
        async def load():return {}
        editor=ModuleType('_habbit_voice_test.editor');editor.DOMAIN='habbit_desk_pro'
        editor.select_screen=lambda *_:(SimpleNamespace(action='tab5_apply_layout'),'12345678')
        editor.stored_payload=lambda *_:json.dumps({'version':1,'blocks':[],**config})
        hass=SimpleNamespace(data={'habbit_desk_pro':(SimpleNamespace(async_load=load),None)})
        async def model(*_):return models.model_metadata(MANIFEST,DATA),DATA
        with patch.dict(sys.modules,{'_habbit_voice_test':package,'_habbit_voice_test.editor':editor}),patch.object(models,'async_model',model):
            package.editor=editor;package.layout=layout
            first=await models.async_model_chunk(hass,'tab5_apply_layout','hey_jarvis',0)
            self.assertEqual(base64.b64decode(first['data']),DATA[:4096])
            second=await models.async_model_chunk(hass,'tab5_apply_layout','hey_jarvis',4096,first['sha256'])
            self.assertEqual(base64.b64decode(second['data']),DATA[4096:8192])
            for model_id,offset,checksum in [('okay_nabu',0,''),('hey_jarvis',-1,''),('hey_jarvis',len(DATA),''),('hey_jarvis',0,'bad')]:
                with self.assertRaises(RuntimeError):await models.async_model_chunk(hass,'tab5_apply_layout',model_id,offset,checksum)
            config['settings']['voice']['wake_enabled']=False
            with self.assertRaises(RuntimeError):await models.async_model_chunk(hass,'tab5_apply_layout','hey_jarvis',0)

    async def test_manifest_validation_and_source_boundaries(self):
        self.assertEqual(models.model_metadata(MANIFEST,DATA)['size'],len(DATA))
        for manifest,data in [({},DATA),(MANIFEST,b'html'),({**MANIFEST,'micro':{**MANIFEST['micro'],'feature_step_size':20}},DATA),({**MANIFEST,'micro':{**MANIFEST['micro'],'tensor_arena_size':3000000}},DATA)]:
            with self.assertRaises(ValueError):models.model_metadata(manifest,data)
        for url in ['http://microwakeword.com/model','https://127.0.0.1/file','https://microwakeword.com.evil/model','https://user@microwakeword.com/file','https://raw.githubusercontent.com:8443/file']:
            with self.assertRaises(ValueError):models.checked_url(url)

    async def test_layout_voice_roundtrip_and_rejection(self):
        with patch.dict(sys.modules,{'_habbit_voice_test':package,'_habbit_voice_test.voice_config':voice}):
            value={**voice.VOICE_DEFAULTS,'wake_enabled':True,'wake_models':['okay_nabu','library:custom-1']}
            result=layout.parse(layout.edit(layout.STARTER_PAYLOAD,{'settings':{'voice':value}}))
            self.assertEqual(result['settings']['voice'],value)
            with self.assertRaises(ValueError):layout.edit(layout.STARTER_PAYLOAD,{'settings':{'voice':{'wake_enabled':True}}})


if __name__=='__main__':unittest.main()
