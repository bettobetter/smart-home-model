#include <assert.h>
#include <stdio.h>
#include "../SmartHomeS3/DeviceLogic.h"
int main(){
  DoorLogic d;d.closeOnNoEcho=true;
  d.sample(5,0);assert(d.open);d.sample(4,5000);assert(d.open);
  d.sample(6,6000);d.sample(6,6999);assert(d.open);d.sample(6,7000);assert(!d.open);
  d.sample(3,8000);d.sample(10,9000);d.sample(5,9500);d.sample(10,10000);
  d.sample(10,10999);assert(d.open);d.sample(10,11000);assert(!d.open);
  d.sample(4,12000);d.sample(NAN,13000);d.sample(NAN,14000);assert(!d.open);
  d.closeOnNoEcho=false;d.sample(4,15000);d.sample(NAN,16000);d.sample(NAN,20000);assert(d.open);
  d.holdOpen();d.sample(100,22000);d.sample(100,25000);assert(d.open);
  d.automatic();d.sample(100,26000);d.sample(100,27000);assert(!d.open);
  GasLogic g;
  GasFanLogic f;
  f.sample(800,800);assert(!f.on);
  f.sample(801,800);assert(f.on);
  f.sample(800,800);assert(f.on);
  f.sample(799,800);assert(!f.on);
  f.sample(4095,800);assert(f.on);
  f.sample(-1,800);assert(!f.on);
  g.sample(2000,800,false,0);assert(!g.beeping);
  g.sample(799,800,true,0);assert(!g.beeping);
  g.sample(800,800,true,0);assert(!g.beeping);
  g.sample(801,800,true,100);assert(g.beeping && g.exceeded);
  g.sample(1000,800,true,5099);assert(g.beeping);
  g.sample(1000,800,true,5100);assert(!g.beeping && g.exceeded);
  g.sample(1000,800,true,7099);assert(!g.beeping);
  g.sample(1000,800,true,7100);assert(g.beeping);
  g.sample(1000,800,true,12100);assert(!g.beeping);
  g.sample(1000,800,true,14100);assert(g.beeping);
  g.sample(800,800,true,14500);assert(!g.beeping && !g.exceeded);
  g.sample(801,800,true,14600);assert(g.beeping);
  g.sample(-1,800,true,14601);assert(!g.beeping);
  g.sample(4096,800,true,14602);assert(!g.beeping);
  GasLogic invalid;invalid.sample(2000,-1,true,0);assert(!invalid.beeping);
  GasLogic zero;zero.beepMs=0;zero.sample(2000,800,true,0);assert(!zero.beeping);
  GasLogic wrap;wrap.sample(801,800,true,0xfffffff0U);
  wrap.sample(801,800,true,0x1378U);assert(!wrap.beeping);
  puts("PASS: door 5cm/1s; gas strict >800, immediate startup, repeating 5s/2s, immediate stop, invalid input, rollover.");
}
