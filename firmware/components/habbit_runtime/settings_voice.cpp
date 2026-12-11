#include "habbit_runtime.h"
#include "page_ui.h"
#include "esphome/core/application.h"
#include "esphome/components/api/homeassistant_service.h"
#include <algorithm>

namespace esphome::habbit_runtime {

void HabbitRuntime::refresh_assistant_selector_() {
  if(!settings_assistant_)return;
  const auto *state=!settings_assistant_entity_.empty()?find_(settings_assistant_entity_,""):nullptr;
  const auto &current=state && state->fresh?state->state:settings_assistant_current_;
  const auto selected=std::find(settings_assistant_options_.begin(),settings_assistant_options_.end(),current);
  const bool available=!settings_assistant_entity_.empty() && selected!=settings_assistant_options_.end();
  lv_obj_set_state(settings_assistant_,LV_STATE_DISABLED,!available);
  lv_obj_set_style_opa(settings_assistant_,available?255:120,0);
  if(lv_dropdown_is_open(settings_assistant_))return;
  std::string options;
  for(auto name:settings_assistant_options_) {
    if(!options.empty())options+='\n';
    if(name=="preferred")name=header_.language=="es"?"Predeterminado de Home Assistant":"Home Assistant default";
    std::replace(name.begin(),name.end(),'\n',' ');std::replace(name.begin(),name.end(),'\r',' ');
    options+=name;
  }
  if(options.empty())options=header_.language=="es"?"Assist no disponible":"Assist unavailable";
  if(options!=lv_dropdown_get_options(settings_assistant_))lv_dropdown_set_options(settings_assistant_,options.c_str());
  if(selected!=settings_assistant_options_.end())lv_dropdown_set_selected(settings_assistant_,selected-settings_assistant_options_.begin());
}

void HabbitRuntime::request_assistant_options_() {
  if(!settings_page_visible_() || settings_assistant_call_ || connection_screen_!=ConnectionScreen::ONLINE || lv_dropdown_is_open(settings_assistant_))return;
  settings_assistant_requested_=millis();
  static uint32_t next=0x56000000;const uint32_t id=settings_assistant_call_=++next;
  auto *server=api::global_api_server;
  server->register_action_response_callback(id,[this,id](const api::ActionResponse &response){
    if(settings_assistant_call_!=id)return;
    settings_assistant_call_=0;cancel_timeout(id);
    if(!settings_page_visible_())return;
    lv_dropdown_close(settings_assistant_);
    settings_assistant_entity_.clear();settings_assistant_current_.clear();settings_assistant_options_.clear();
    if(response.is_success()) {
      const auto data=response.get_json()["response"];
      const std::string entity=data["entity_id"]|"";
      if((data["available"]|false) && entity.rfind("select.",0)==0 && entity.size()<=120 &&
         entity.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_",7)==std::string::npos) {
        settings_assistant_entity_=entity;settings_assistant_current_=data["current"]|"";
        JsonArrayConst options=data["options"].as<JsonArrayConst>();
        for(JsonVariantConst option:options)
          if(option.is<const char *>() && *option.as<const char *>())settings_assistant_options_.push_back(option.as<std::string>());
        watch_(entity,"");
      }
    }
    refresh_assistant_selector_();dirty_=true;
  });
  std::string node=App.get_name().str();std::replace(node.begin(),node.end(),'-','_');node+="_apply_layout";
  api::HomeassistantActionRequest call;call.service=StringRef("habbit_desk_pro.assistant_options");call.call_id=id;call.wants_response=true;
  call.data.init(1);auto &value=call.data.emplace_back();value.key=StringRef("node");value.value=StringRef(node);
  server->send_homeassistant_action(call);
  set_timeout(id,8000,[id](){api::global_api_server->handle_action_response(id,false,StringRef());});
}

void HabbitRuntime::cancel_assistant_options_() {
  if(!settings_assistant_call_)return;
  const uint32_t id=settings_assistant_call_;settings_assistant_call_=0;cancel_timeout(id);
  api::global_api_server->handle_action_response(id,false,StringRef());
}

void HabbitRuntime::settings_assistant_event_(lv_event_t *event) {
  auto *self=static_cast<HabbitRuntime *>(lv_event_get_user_data(event));
  if(!self->settings_page_visible_() || self->connection_screen_!=ConnectionScreen::ONLINE ||
     lv_obj_has_state(self->settings_assistant_,LV_STATE_DISABLED))return;
  const auto index=lv_dropdown_get_selected(self->settings_assistant_);
  if(index>=self->settings_assistant_options_.size() || self->settings_assistant_entity_.empty())return;
  const auto &option=self->settings_assistant_options_[index];
  self->call_homeassistant_service("select.select_option",{{"entity_id",self->settings_assistant_entity_},{"option",option}});
}
}  // namespace esphome::habbit_runtime
