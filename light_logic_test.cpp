#include <assert.h>
#include <stdio.h>
#include "../SmartHomeS3/LightLogic.h"
int main(){
 LightLogic l;
 l.sampleDigital(true,0);l.sampleDigital(true,4999);assert(l.sky==LightLogic::UNKNOWN);
 l.sampleDigital(true,5000);assert(l.on && !l.manual);
 l.command(false);l.sampleDigital(true,10000);assert(!l.on && l.manual);
 l.command(true);assert(l.on && l.manual);l.command(false);
 l.sampleDigital(false,11000);l.sampleDigital(false,15999);assert(l.manual);
 l.sampleDigital(false,16000);assert(!l.on && !l.manual && l.sky==LightLogic::DAY);
 l.command(true);l.sampleDigital(false,20000);assert(l.on && l.manual);
 l.sampleDigital(true,21000);l.sampleDigital(false,24000);
 l.sampleDigital(true,25000);l.sampleDigital(true,29999);assert(l.manual);
 l.sampleDigital(true,30000);assert(l.on && !l.manual);
 l.command(false);l.automatic();assert(l.on && !l.manual);
 LightLogic startup;startup.command(true);
 startup.sampleDigital(false,0);startup.sampleDigital(false,5000);assert(startup.on && startup.manual);
 startup.sampleDigital(true,6000);startup.sampleDigital(true,11000);assert(!startup.manual);
 LightLogic wrap;wrap.sampleDigital(true,0xfffffff0U);wrap.sampleDigital(true,0x1380U);assert(wrap.sky==LightLogic::NIGHT);
 LightLogic inverse;inverse.onWhenDark=false;
 inverse.sampleDigital(false,0);inverse.sampleDigital(false,5000);assert(inverse.on);
 inverse.command(false);inverse.sampleDigital(false,6000);assert(!inverse.on && inverse.manual);
 inverse.sampleDigital(true,7000);inverse.sampleDigital(true,12000);assert(!inverse.on && !inverse.manual);
 inverse.command(true);inverse.automatic();assert(!inverse.on);
 puts("PASS: digital LDR confirmation, manual priority, sky reset, auto, startup, rollover and DAY-on mode.");
}
