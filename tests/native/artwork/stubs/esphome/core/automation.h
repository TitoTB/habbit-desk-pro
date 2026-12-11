#pragma once
#include <functional>
namespace esphome{template<class...Args>class Trigger{public:std::function<void()>callback;void trigger(){if(callback)callback();}};}
