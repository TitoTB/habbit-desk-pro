#pragma once
#include "esphome/components/json/json_util.h"
#include <string>
namespace esphome::habbit_voice {
bool validate_settings(JsonObjectConst config,std::string &error);
void apply_settings(const std::string &payload);
}
