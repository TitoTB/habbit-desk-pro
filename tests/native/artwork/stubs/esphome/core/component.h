#pragma once
#include <chrono>
#include <cstdint>
namespace esphome{
inline uint32_t millis(){return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();}
class Component{public:virtual ~Component()=default;virtual void setup(){}virtual void loop(){}virtual void on_shutdown(){}void mark_failed(){failed=true;}bool failed{false};};
}
