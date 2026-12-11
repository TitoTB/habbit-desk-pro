#pragma once
#include "FreeRTOS.h"
#include <mutex>
#include <condition_variable>
#include <cstring>
#include <vector>
struct TestQueue{std::mutex mutex;std::condition_variable cv;void *item{};bool full{false};};
using QueueHandle_t=TestQueue *;
inline std::vector<QueueHandle_t> test_queues;
inline QueueHandle_t xQueueCreate(unsigned,unsigned){auto *q=new TestQueue;test_queues.push_back(q);return q;}
inline void vQueueDelete(QueueHandle_t q){delete q;for(auto &entry:test_queues)if(entry==q)entry=nullptr;}
inline int xQueueSend(QueueHandle_t q,const void *item,uint32_t){
 std::lock_guard lock(q->mutex);if(q->full)return pdFALSE;
 std::memcpy(&q->item,item,sizeof(void *));q->full=true;q->cv.notify_all();return pdTRUE;
}
inline int xQueueReceive(QueueHandle_t q,void *item,uint32_t wait){
 std::unique_lock lock(q->mutex);
 if(wait==portMAX_DELAY)q->cv.wait(lock,[&]{return q->full;});
 if(!q->full)return pdFALSE;std::memcpy(item,&q->item,sizeof(void *));q->full=false;return pdTRUE;
}
