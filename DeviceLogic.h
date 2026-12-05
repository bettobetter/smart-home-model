#pragma once
#include <stdint.h>
#include <math.h>

class DoorLogic {
public:
  bool open=false, manual=false;
  float thresholdCm=5;
  uint32_t holdMs=1000;
  bool closeOnNoEcho=false;
  void holdOpen(){manual=true;open=true;pending=false;}
  void automatic(){manual=false;pending=false;}
  void sample(float cm,uint32_t now){
    if(manual)return;
    if(!isfinite(cm) && !closeOnNoEcho){pending=false;return;}
    if(isfinite(cm) && cm<=thresholdCm){open=true;pending=false;return;}
    if(!open){pending=false;return;}
    if(!pending){pending=true;since=now;return;}
    if((uint32_t)(now-since)>=holdMs){open=false;pending=false;}
  }
private:
  bool pending=false;
  uint32_t since=0;
};

// Demo ventilation only; not a gas-safety controller.
class GasFanLogic {
public:
  bool on=false;
  void sample(int raw,int threshold){
    if(raw<0 || raw>4095 || threshold<0 || threshold>=4095){on=false;return;}
    if(raw>threshold)on=true;
    else if(raw<threshold)on=false;
    // Exactly at threshold: keep previous state as requested.
  }
};

class GasLogic {
public:
  bool beeping=false, exceeded=false;
  uint32_t beepMs=5000,pauseMs=2000;
  void sample(int raw,int threshold,bool ready,uint32_t now){
    if(!ready || raw<0 || raw>4095 || threshold<0 || threshold>=4095 || raw<=threshold){
      beeping=false;exceeded=false;tracking=false;return;
    }
    exceeded=true;
    if(!tracking){tracking=true;started=now;}
    if(beepMs==0){beeping=false;return;}
    uint64_t period=(uint64_t)beepMs+pauseMs;
    uint32_t elapsed=(uint32_t)(now-started);
    beeping=((uint64_t)elapsed%period)<beepMs;
  }
private:
  bool tracking=false;
  uint32_t started=0;
};
