// UFG_MODIFIED_NOTICE: Modified for UFG Football Android, 2026-10-16; see MODIFICATIONS.md and NOTICE-UFG.md.
#pragma once
#include <algorithm>
#include <cmath>
// The clock keeps running during on-field interruptions; pauses/replays do not tick.
// Added time is announced once before the end, so it cannot chase itself forever.
struct PeriodClock {
  double elapsed=0,lost=0,additionalLost=0;unsigned long base=0,duration=2700000,allowance=0;
  bool running=false,announced=false;
  void Reset(unsigned long start,unsigned long length){base=start;duration=length;elapsed=lost=additionalLost=0;allowance=0;running=announced=false;}
  void Tick(double delta,bool live,bool stopped){
    if(live)running=true;if(!running||delta<=0)return;
    elapsed+=delta;if(stopped){if(announced)additionalLost+=delta;else lost+=delta;}
    if(!announced&&elapsed>=duration){
      allowance=static_cast<unsigned long>(std::clamp(std::ceil(lost/60000.0),0.0,10.0))*60000;announced=true;
    }
  }
  unsigned long Time()const{return base+static_cast<unsigned long>(elapsed);}
  unsigned long End()const{return base+duration+allowance+static_cast<unsigned long>(additionalLost);}
  int AddedMinutes()const{return announced?int(allowance/60000):0;}
};
