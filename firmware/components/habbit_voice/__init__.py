import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID
from esphome.components import voice_assistant, micro_wake_word, microphone, media_player

DEPENDENCIES = ['api', 'voice_assistant', 'micro_wake_word']
AUTO_LOAD = ['json']
ns = cg.esphome_ns.namespace('habbit_voice')
HabbitVoice = ns.class_('HabbitVoice', cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.GenerateID(): cv.declare_id(HabbitVoice),
    cv.Required('assistant'): cv.use_id(voice_assistant.VoiceAssistant),
    cv.Required('detector'): cv.use_id(micro_wake_word.MicroWakeWord),
    cv.Required('microphone_source'): cv.use_id(microphone.MicrophoneSource),
    cv.Required('wake_microphone_source'): cv.use_id(microphone.MicrophoneSource),
    cv.Required('player'): cv.use_id(media_player.MediaPlayer),
}).extend(cv.COMPONENT_SCHEMA)

async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    for key in ('assistant', 'detector', 'microphone_source', 'wake_microphone_source', 'player'):
        cg.add(getattr(var, 'set_' + key)(await cg.get_variable(config[key])))
