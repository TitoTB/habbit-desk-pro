#include "pending_climate_mode.h"
#include <cassert>
#include <cstdio>

using esphome::habbit_runtime::PendingClimateMode;
int main(){
  PendingClimateMode heating,cooling;
  assert(heating.request("heat",100));
  assert(heating.waiting(true,101) && heating.mode=="heat");
  assert(!heating.request("heat",200)); // No duplicate service call or renewed timeout.
  assert(heating.requested_at==100);
  assert(!heating.confirm("off") && heating.active); // Old state is not confirmation.
  assert(heating.confirm("heat") && !heating.active);
  assert(!heating.waiting(true,300));
  assert(heating.request("off",400));
  assert(heating.waiting(true,8399));
  assert(!heating.waiting(true,8400)); // Back to authoritative state after eight seconds.
  assert(heating.request("heat",9000));
  assert(heating.request("off",9100)); // Latest tap wins, even if it cancels an outstanding command.
  assert(!heating.confirm("heat") && heating.mode=="off");
  assert(heating.confirm("off"));
  assert(heating.request("auto",10000));
  assert(!heating.waiting(false,10001)); // Unavailable device never retains provisional feedback.
  assert(heating.request("heat",11000));
  assert(cooling.request("cool",11001));
  assert(heating.confirm("heat"));
  assert(cooling.waiting(true,11002) && cooling.mode=="cool"); // Group members are independent.
  PendingClimateMode wrap;
  assert(wrap.request("heat",UINT32_MAX-100));
  assert(wrap.waiting(true,100));
  assert(!wrap.waiting(true,8000));
  std::puts("PASS pending climate mode: immediate feedback, confirmation, timeout, duplicate taps, cancellation, availability, grouped devices and clock wrap");
}
