#pragma once
#include <cstdlib>
#include <cstddef>
constexpr unsigned MALLOC_CAP_SPIRAM=1,MALLOC_CAP_8BIT=2;
inline bool fail_allocation=false;
inline size_t live_bytes=0,allocation_calls=0,last_flags=0;
inline void *heap_caps_malloc(size_t size,unsigned flags){
  ++allocation_calls;last_flags=flags;if(fail_allocation)return nullptr;
  auto *raw=static_cast<size_t *>(std::malloc(size+sizeof(size_t)));if(!raw)return nullptr;
  *raw=size;live_bytes+=size;return raw+1;
}
inline void heap_caps_free(void *memory){
  if(!memory)return;auto *raw=static_cast<size_t *>(memory)-1;live_bytes-=*raw;std::free(raw);
}
