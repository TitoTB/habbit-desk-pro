#pragma once
#include "FreeRTOS.h"
#include <thread>
#include <chrono>
using TaskHandle_t=std::thread *;
inline TaskHandle_t test_task=nullptr;
inline int xPortGetCoreID(){return 0;}
inline int xTaskCreatePinnedToCore(void(*function)(void *),const char *,unsigned,void *arg,unsigned,TaskHandle_t *out,int){
 test_task=new std::thread([=]{function(arg);});*out=test_task;return pdPASS;
}
inline void vTaskDelay(uint32_t value){std::this_thread::sleep_for(std::chrono::milliseconds(value));}
inline void vTaskDelete(void *){}
