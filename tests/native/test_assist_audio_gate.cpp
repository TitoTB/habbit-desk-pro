#include "assist_audio_gate.h"
#include <cassert>
#include <cstdio>

using esphome::habbit_runtime::AssistAudioGate;

int main() {
  AssistAudioGate gate;
  gate.record_output(960);  // Older playback must not release a new response.
  gate.arm();
  assert(!gate.started());
  for(int n=0;n<100;++n)assert(!gate.update(true)); // ANNOUNCING alone is insufficient.
  gate.record_output(0); // Startup DMA silence carries zero real frames.
  assert(!gate.update(true));
  gate.record_output(960);
  assert(!gate.update(false)); // Unrelated playback outside an announcement.
  assert(gate.update(true));
  assert(gate.started());
  assert(gate.update(true));
  gate.arm();
  assert(!gate.update(true)); // Cancellation/new response drops previous confirmation.
  gate.record_output(480);
  assert(gate.update(true));
  gate.arm();
  assert(!gate.update(true));
  std::puts("PASS Assist: announcement preparation, zero output, real output, previous audio and new sessions");
}
