#include "habbit_artwork.h"
#include <cassert>
#include <set>
#include <mutex>
#include <condition_variable>
#include <chrono>
#include <cstdio>
using namespace esphome::habbit_artwork;
namespace esphome::habbit_artwork{
DecodedArtwork::DecodedArtwork(int size):RuntimeImage(runtime_image::AUTO,image::IMAGE_TYPE_RGB,image::TRANSPARENCY_OPAQUE,nullptr,false,size,size){}
std::unique_ptr<HabbitArtwork::Result> HabbitArtwork::load_(const Request &){return {};}
}
class Loader:public HabbitArtwork{
 public:
  Loader():HabbitArtwork(2){}
  std::mutex mutex;std::condition_variable cv;std::set<std::string>started,allowed;
  bool wait_started(const std::string &url){std::unique_lock lock(mutex);return cv.wait_for(lock,std::chrono::seconds(10),[&]{return started.count(url);});}
  void allow(const std::string &url){std::lock_guard lock(mutex);allowed.insert(url);cv.notify_all();}
 protected:
  std::unique_ptr<Result>load_(const Request &request)override{
    std::unique_lock lock(mutex);started.insert(request.url);cv.notify_all();
    const bool ready=cv.wait_for(lock,std::chrono::seconds(10),[&]{return allowed.count(request.url);});assert(ready);
    auto result=std::make_unique<Result>();result->generation=request.generation;
    if(request.url.back()=='E')result->error="test network error";
    else{result->image=std::make_unique<DecodedArtwork>(2);result->image->pixels[0]=request.url.back();}
    return result;
  }
};
int main(){
  const auto main=std::this_thread::get_id();int finished=0,errors=0;
  Loader loader;loader.setup();assert(!loader.failed);
  loader.get_finished_trigger()->callback=[&]{assert(std::this_thread::get_id()==main);++finished;};
  loader.get_error_trigger()->callback=[&]{assert(std::this_thread::get_id()==main);++errors;};
  const auto publish=[&](int count){const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);while(finished+errors<count && std::chrono::steady_clock::now()<deadline){loader.loop();vTaskDelay(1);}assert(finished+errors==count);};
  loader.set_url("http://test/A");loader.update();assert(loader.wait_started("http://test/A"));
  // The fake network is still blocked, but main-loop release/update must return.
  loader.release();loader.set_url("http://test/B");loader.update();loader.set_url("http://test/C");loader.update();
  loader.allow("http://test/A");assert(loader.wait_started("http://test/C"));
  loader.loop();assert(finished==0 && errors==0 && loader.get_data_start()==nullptr);
  loader.allow("http://test/C");publish(1);
  assert(finished==1 && loader.get_data_start()[0]=='C');
  assert(!loader.started.count("http://test/B"));
  loader.release();assert(loader.get_data_start()==nullptr);
  loader.set_url("http://test/D");loader.update();assert(loader.wait_started("http://test/D"));loader.release();loader.allow("http://test/D");
  loader.set_url("http://test/E");loader.update();assert(loader.wait_started("http://test/E"));loader.allow("http://test/E");publish(2);
  assert(finished==1 && errors==1 && loader.get_data_start()==nullptr);
  loader.on_shutdown();test_task->join();delete test_task;loader.release();
  assert(esphome::runtime_image::live_images==0);
  for(auto *q:test_queues)if(q)delete q;
  puts("PASS actual worker lifecycle: nonblocking handoff, latest wins, stale cancellation, main-thread callbacks, errors and image ownership");
}
