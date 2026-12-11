#include "layout_storage.h"
#include "esp_heap_caps.h"
#include "nvs.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

using namespace esphome::habbit_runtime;
static unsigned char flash[60012], pending[60012];
static size_t flash_size=0,pending_size=0,last_allocation=0,live_allocations=0,allocation_limit=60012;
static unsigned open_handles=0;
static bool fail_open=false,fail_get=false,fail_set=false,fail_commit=false,fail_psram=false,fail_all=false;

void *heap_caps_malloc(size_t bytes,unsigned caps){
  last_allocation=bytes;
  if(fail_all || bytes>allocation_limit || (fail_psram && (caps&MALLOC_CAP_SPIRAM)))return nullptr;
  void *p=malloc(bytes);if(p)++live_allocations;return p;
}
void heap_caps_free(void *ptr){if(ptr){assert(live_allocations);--live_allocations;free(ptr);}}
esp_err_t nvs_open(const char *ns,int mode,nvs_handle_t *handle){
  assert(strcmp(ns,"habbit_layout")==0); // Never open or overwrite legacy ESPHome preferences.
  if(fail_open || (mode==NVS_READONLY && !flash_size))return 1;
  ++open_handles;*handle=1;return ESP_OK;
}
void nvs_close(nvs_handle_t){assert(open_handles);--open_handles;}
esp_err_t nvs_get_blob(nvs_handle_t,const char *key,void *data,size_t *size){
  assert(strcmp(key,"design")==0);
  if(fail_get || !flash_size)return 1;
  if(!data){*size=flash_size;return ESP_OK;}
  if(*size<flash_size)return 1;
  memcpy(data,flash,flash_size);*size=flash_size;return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t,const char *key,const void *data,size_t size){
  assert(strcmp(key,"design")==0 && size<=sizeof(pending));
  if(fail_set)return 1;
  memcpy(pending,data,size);pending_size=size;return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t){if(fail_commit)return 1;memcpy(flash,pending,pending_size);flash_size=pending_size;return ESP_OK;}
const char *esp_err_to_name(esp_err_t){return "injected error";}
static uint32_t hash(const char *text,size_t size){uint32_t h=2166136261u;for(size_t i=0;i<size;i++)h=(h^(unsigned char)text[i])*16777619u;return h;}

int main(){
  {
    PersistedLayout record;
    assert(!load_layout_record(record));
    static char payload[60000];memset(payload,'x',sizeof(payload));
    const size_t size=5394;const uint32_t checksum=hash(payload,size);
    allocation_limit=8192; // The old fixed 65,548-byte path cannot fit here.
    assert(save_layout_record(payload,size,checksum));
    assert(flash_size==size+12 && last_allocation==size+12);
    assert(load_layout_record(record));
    assert(record.size()==size && record.checksum()==checksum && !memcmp(record.data(),payload,size));
    assert(live_allocations==1 && open_handles==0);
    for(int i=0;i<4;i++){payload[0]='a'+i;assert(save_layout_record(payload,size,hash(payload,size)));assert(load_layout_record(record));assert(!memcmp(record.data(),payload,size));assert(live_allocations==1);}
    fail_psram=true;assert(save_layout_record(payload,size,hash(payload,size)));assert(load_layout_record(record));fail_psram=false;
    bool *failures[]={&fail_open,&fail_set,&fail_commit,&fail_all};
    for(bool *failure:failures){
      *failure=true;assert(!save_layout_record(payload,size,hash(payload,size)));*failure=false;
      assert(open_handles==0 && live_allocations==1);
    }
    fail_get=true;assert(!load_layout_record(record));fail_get=false;
    fail_all=true;assert(!load_layout_record(record));fail_all=false;
    assert(record.size()==size && live_allocations==1 && open_handles==0);
    unsigned char original=flash[12];flash[12]^=1;assert(!load_layout_record(record));flash[12]=original;
    unsigned char version=flash[0];flash[0]=99;assert(!load_layout_record(record));flash[0]=version;
    unsigned char length=flash[4];flash[4]^=1;assert(!load_layout_record(record));flash[4]=length;
    assert(live_allocations==1 && open_handles==0);
    assert(!save_layout_record(payload,0,0));assert(!save_layout_record(payload,60001,0));assert(!save_layout_record(nullptr,size,0));
    allocation_limit=60012;assert(save_layout_record(payload,sizeof(payload),hash(payload,sizeof(payload))));assert(load_layout_record(record));assert(record.size()==60000);
    assert(live_allocations==1 && open_handles==0);
  }
  assert(live_allocations==0 && open_handles==0);
  puts("PASS compact layout: 5394-byte reproduction under 8 KB allocation limit, repeated saves, PSRAM fallback, 60000-byte payload, corrupted records and storage/allocation failures");
}
