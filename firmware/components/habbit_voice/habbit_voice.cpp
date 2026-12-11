#include "habbit_voice.h"
#include "esphome/components/api/homeassistant_service.h"
#include "esphome/core/application.h"
#include "esphome/core/log.h"
#include "mbedtls/sha256.h"
#include "tensorflow/lite/schema/schema_generated.h"
#include <algorithm>
#include <cstring>
#include <cstdio>

namespace esphome::habbit_voice {
static HabbitVoice *controller=nullptr;
HabbitVoice::HabbitVoice(){controller=this;}
bool validate_settings(JsonObjectConst config,std::string &error){
  if(config.isNull()){error="voice debe ser un objeto";return false;}
  const std::map<std::string,std::pair<int,int>> limits{{"sensitivity",{0,100}},{"microphone_gain",{1,64}},{"noise_suppression",{0,4}},{"auto_gain",{0,31}},{"conversation_timeout",{1,3600}},{"max_listening_seconds",{5,120}},{"wake_cooldown_seconds",{0,10}}};
  for(JsonPairConst item:config){
    const std::string key=item.key().c_str();const auto value=item.value();
    if(key=="wake_enabled" || key=="microphone_muted"){if(value.is<bool>())continue;}
    else if(key=="wake_models"){
      if(value.is<JsonArrayConst>() && value.size()<=3){std::vector<std::string> ids;bool valid=true;
        for(JsonVariantConst id:value.as<JsonArrayConst>()){
          if(!id.is<const char *>()){valid=false;break;}const std::string name=id.as<std::string>();
          const bool builtin=name=="okay_nabu" || name=="hey_jarvis" || name=="hey_mycroft";
          if((!builtin && (name.rfind("library:",0)!=0 || name.size()<9 || name.size()>168 || name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-",8)!=std::string::npos)) || std::find(ids.begin(),ids.end(),name)!=ids.end()){valid=false;break;}ids.push_back(name);
        }if(valid)continue;
      }
    }else if(auto range=limits.find(key);range!=limits.end() && value.is<int>() && value.as<int>()>=range->second.first && value.as<int>()<=range->second.second)continue;
    error="Ajuste de voz incompatible: "+key;return false;
  }
  if((config["wake_enabled"]|false) && config["wake_models"].size()==0){error="Selecciona una palabra de activación";return false;}
  return true;
}
void apply_settings(const std::string &payload){if(controller)controller->configure(payload);}
void HabbitVoice::setup(){cooldown_at_=millis();}
void HabbitVoice::configure(const std::string &payload){
  json::parse_json(payload,[this](JsonObject doc){
    std::string error;if(!validate_settings(doc,error)){status_=error;return false;}
    enabled_=doc["wake_enabled"]|false;muted_=doc["microphone_muted"]|false;sensitivity_=doc["sensitivity"]|50;gain_=doc["microphone_gain"]|1;
    cooldown_ms_=(doc["wake_cooldown_seconds"]|2U)*1000;max_listening_ms_=(doc["max_listening_seconds"]|60U)*1000;
    assistant_->set_noise_suppression_level(doc["noise_suppression"]|0);assistant_->set_auto_gain(doc["auto_gain"]|0);
    assistant_->set_conversation_timeout((doc["conversation_timeout"]|300U)*1000);assistant_->set_volume_multiplier(1);
    microphone_->set_gain_factor(gain_);wake_microphone_->set_gain_factor(gain_);
    selected_.clear();const auto models=doc["wake_models"].as<JsonArray>();
    for(JsonVariant id:models)selected_.push_back(id.as<std::string>());
    detector_->stop();wake_microphone_->stop();
    if(muted_){pending_start_=false;assistant_->request_stop();microphone_->stop();}
    if(request_id_){const auto id=request_id_;request_id_=0;cancel_timeout(id);api::global_api_server->handle_action_response(id,false,StringRef());}
    buffer_.reset();downloading_.clear();offset_=0;hash_.clear();retry_at_=0;reconcile_=true;cooldown_at_=millis();
    return true;
  });
}
bool HabbitVoice::start_request(const std::string &word){
  if(muted_){status_="Micrófono silenciado";return false;}
  if(!assistant_->get_api_connection()){status_="Assist sin conexión";return false;}
  if(assistant_->is_running() || pending_start_)return true;
  detector_->stop();wake_microphone_->stop();assistant_->set_wake_word(word);
  pending_start_=true;start_at_=millis();status_="Preparando micrófono";
  return true;
}
void HabbitVoice::loop(){
  const uint32_t now=millis();
  const bool announcing=player_->state==media_player::MEDIA_PLAYER_STATE_ANNOUNCING;
  if(announcing || was_announcing_)cooldown_at_=now;
  was_announcing_=announcing;
  if(pending_start_){
    if(now-start_at_>5000){pending_start_=false;status_="No se pudo preparar el micrófono";return;}
    if(!detector_->is_running() && !announcing && assistant_->get_api_connection()){pending_start_=false;assistant_->request_start(false,true);}
    return;
  }
  if(listening_at_ && now-listening_at_>=max_listening_ms_){assistant_->request_stop();microphone_->stop();listening_at_=0;cooldown_at_=now;status_="Escucha finalizada";}
  if(assistant_->is_running() || announcing || !assistant_->get_api_connection()){
    if(detector_->is_running()){detector_->stop();wake_microphone_->stop();}return;
  }
  if(reconcile_){
    if(detector_->is_running())return;
    for(const auto &id:detector_->get_runtime_model_ids())if(!enabled_ || std::find(selected_.begin(),selected_.end(),id)==selected_.end()){
      if(!detector_->remove_runtime_model(id))return;
      thresholds_.erase(id);
    }
    for(const auto &[id,threshold]:thresholds_)if(auto *model=detector_->get_model_by_id(id)){
      model->set_probability_cutoff(std::clamp<int>(threshold+(50-sensitivity_)*.51f,13,255));if(!model->is_enabled())model->enable();
    }
    reconcile_=false;
  }
  if(!enabled_ || muted_){status_=muted_?"Micrófono silenciado":"Activación por botón";return;}
  if(retry_at_ && static_cast<int32_t>(now-retry_at_)<0)return;
  for(const auto &id:selected_)if(!detector_->get_model_by_id(id)){
    if(detector_->is_running()){detector_->stop();wake_microphone_->stop();return;}
    if(!request_id_) {if(downloading_!=id){downloading_=id;offset_=0;buffer_.reset();hash_.clear();}request_chunk_();}return;
  }
  if(now-cooldown_at_>=cooldown_ms_ && !detector_->is_running()){status_="Esperando palabra de activación";detector_->start();}
}
void HabbitVoice::fail_download_(const std::string &reason){
  status_="Error de modelo: "+reason;buffer_.reset();offset_=0;hash_.clear();downloading_.clear();retry_at_=millis()+30000;
  ESP_LOGW("habbit.voice","Wake model unavailable; retry in 30 seconds");
}
void HabbitVoice::request_chunk_(){
  static uint32_t next=0x57000000;const uint32_t id=request_id_=++next;
  status_="Cargando modelo seleccionado";
  api::global_api_server->register_action_response_callback(id,[this,id](const api::ActionResponse &response){
    if(request_id_!=id)return;
    request_id_=0;cancel_timeout(id);
    if(!response.is_success()){fail_download_("No disponible en Home Assistant");return;}
    accept_chunk_(response.get_json()["response"]);
  });
  std::string node=App.get_name().str();std::replace(node.begin(),node.end(),'-','_');node+="_apply_layout";
  const std::string offset=std::to_string(offset_);
  api::HomeassistantActionRequest call;call.service=StringRef("habbit_desk_pro.voice_model_chunk");call.call_id=id;call.wants_response=true;
  call.data.init(4);
  const std::pair<const char *,std::string> fields[]={{"node",node},{"model_id",downloading_},{"offset",offset},{"sha256",hash_}};
  for(const auto &[key,value]:fields){auto &entry=call.data.emplace_back();entry.key=StringRef(key);entry.value=StringRef(value);}
  api::global_api_server->send_homeassistant_action(call);
  set_timeout(id,15000,[id](){api::global_api_server->handle_action_response(id,false,StringRef());});
}
void HabbitVoice::accept_chunk_(JsonObjectConst data){
  const std::string id=data["id"]|"",hash=data["sha256"]|"",word=data["word"]|"";
  const size_t size=data["size"]|0U,offset=data["offset"]|0U,window=data["window"]|0U,arena=data["arena"]|0U;
  const int threshold=data["threshold"]|0;
  if(id!=downloading_ || offset!=offset_ || size<8 || size>1048576 || hash.size()!=64 || hash.find_first_not_of("0123456789abcdef")!=std::string::npos || window<1 || window>20 || arena<1 || arena>2097152 || threshold<1 || threshold>255 || word.empty() || word.size()>120 || (offset_ && hash_!=hash)){fail_download_("Metadatos incompatibles");return;}
  if(!buffer_){buffer_=std::make_shared<micro_wake_word::ModelData>();if(!buffer_->allocate(size)){fail_download_("Memoria insuficiente");return;}hash_=hash;}
  if(size!=buffer_->size()){fail_download_("Tamaño inconsistente");return;}
  const std::string encoded=data["data"]|"";uint8_t decoded[4096];
  if(encoded.size()>5464 || encoded.empty()){fail_download_("Fragmento inválido");return;}
  const size_t bytes=base64_decode(encoded,decoded,sizeof(decoded));
  if(!bytes || offset_+bytes>size){fail_download_("Fragmento fuera de rango");return;}
  std::memcpy(buffer_->get_write_pointer()+offset_,decoded,bytes);offset_+=bytes;
  if(offset_<size)return;
  unsigned char digest[32];mbedtls_sha256(buffer_->get_write_pointer(),size,digest,0);char hex[65];for(int i=0;i<32;++i)std::snprintf(hex+i*2,3,"%02x",digest[i]);
  flatbuffers::Verifier verifier(buffer_->get_write_pointer(),size);
  if(hash_!=hex || !tflite::VerifyModelBuffer(verifier) || !buffer_->validate_and_mark_ready()){fail_download_("Integridad o formato incorrecto");return;}
  std::vector<std::string> languages;for(JsonVariantConst lang:data["languages"].as<JsonArrayConst>())if(lang.is<const char *>() && languages.size()<20)languages.push_back(lang.as<std::string>());
  // Never construct a duplicate: each model constructor reserves an NVS preference.
  if(detector_->get_model_by_id(id)){fail_download_("Modelo duplicado");return;}
  auto model=std::make_unique<micro_wake_word::WakeWordModel>(id,buffer_,threshold,window,word,languages,arena);
  model->set_probability_cutoff(std::clamp<int>(threshold+(50-sensitivity_)*.51f,13,255));model->enable();
  if(!detector_->add_runtime_model(std::move(model))){fail_download_("No se pudo cargar");return;}
  thresholds_[id]=threshold;buffer_.reset();downloading_.clear();offset_=0;hash_.clear();retry_at_=0;cooldown_at_=millis();
}
}
