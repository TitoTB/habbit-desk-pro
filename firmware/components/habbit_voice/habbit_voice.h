#pragma once
#include "voice_config.h"
#include "esphome/core/component.h"
#include "esphome/components/micro_wake_word/micro_wake_word.h"
#include "esphome/components/voice_assistant/voice_assistant.h"
#include "esphome/components/media_player/media_player.h"
#include <map>
#include <vector>

namespace esphome::habbit_voice {
class HabbitVoice : public Component {
 public:
  HabbitVoice();
  void setup() override;
  void loop() override;
  void set_assistant(voice_assistant::VoiceAssistant *value){assistant_=value;}
  void set_detector(micro_wake_word::MicroWakeWord *value){detector_=value;}
  void set_microphone_source(microphone::MicrophoneSource *value){microphone_=value;}
  void set_wake_microphone_source(microphone::MicrophoneSource *value){wake_microphone_=value;}
  void set_player(media_player::MediaPlayer *value){player_=value;}
  void configure(const std::string &payload);
  bool start_request(const std::string &word="");
  void cancel_request(){pending_start_=false;}
  void finish(){pending_start_=false;cooldown_at_=millis();}
  void listening(){listening_at_=millis();}
  void heard(){listening_at_=0;}
  std::string status() const{return status_;}
 protected:
  void request_chunk_();
  void fail_download_(const std::string &reason);
  void accept_chunk_(JsonObjectConst data);
  voice_assistant::VoiceAssistant *assistant_{nullptr};
  micro_wake_word::MicroWakeWord *detector_{nullptr};
  microphone::MicrophoneSource *microphone_{nullptr},*wake_microphone_{nullptr};
  media_player::MediaPlayer *player_{nullptr};
  std::vector<std::string> selected_;
  std::map<std::string,uint8_t> thresholds_;
  bool enabled_{false},muted_{false},pending_start_{false},reconcile_{false},was_announcing_{false};
  int sensitivity_{50},gain_{1};
  uint32_t request_id_{0},retry_at_{0},cooldown_at_{0},cooldown_ms_{2000},listening_at_{0},max_listening_ms_{60000},start_at_{0};
  std::string status_{"Activación por botón"},downloading_,hash_;
  size_t offset_{0};
  std::shared_ptr<micro_wake_word::ModelData> buffer_;
};
}
