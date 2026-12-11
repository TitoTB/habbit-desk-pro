#include "diagnostic_counters.h"
#include <cassert>
#include <cstdio>
using namespace esphome::habbit_runtime;
int main(){
  InteractionDiagnostic tap;
  tap.observe(DiagnosticTouch::PRESS,100);
  tap.observe(DiagnosticTouch::RELEASE,140);
  tap.observe(DiagnosticTouch::CLICK,141);
  assert(tap.presses==1 && tap.releases==1 && tap.clicks==1 && tap.max_hold_ms==40 && !tap.active);
  tap.observe(DiagnosticTouch::PRESS,200);tap.observe(DiagnosticTouch::LOST,205);
  assert(tap.lost==1 && tap.clicks==1 && !tap.active);
  tap.observe(DiagnosticTouch::PRESS,0xfffffff0);
  tap.clear_window();assert(tap.presses==0 && tap.active);
  tap.observe(DiagnosticTouch::LONG,5);tap.observe(DiagnosticTouch::SCROLL,6);
  tap.observe(DiagnosticTouch::RELEASE,20);
  assert(tap.releases==1 && tap.clicks==0 && tap.max_hold_ms==36 && tap.long_presses==1 && tap.scrolls==1);
  // Independent targets and an orphan release cannot invent clicks/hold time.
  InteractionDiagnostic other;other.observe(DiagnosticTouch::RELEASE,999);
  assert(other.clicks==0 && other.max_hold_ms==0 && tap.clicks==0);
  DrawDiagnostic draw;
  draw.add(100,9,1000,1);draw.add(50,9,300,2);draw.add(300,10,2000,1);
  assert(draw.tasks==3 && draw.frames==2 && draw.total_us==450 && draw.max_us==300 && draw.pixels==3300);
  assert(draw.kinds[1]==400 && draw.kinds[2]==50);
  draw={};draw.add(10,0,1,7);assert(draw.frames==1 && draw.tasks==1);
  puts("PASS diagnostic counters: click/cancel, cross-window hold, clock wrap, independent targets and per-frame draw totals");
}
