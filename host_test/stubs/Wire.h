#pragma once
#include "Arduino.h"
struct TwoWire { bool begin(int=0,int=0){return true;} void end(){} void setClock(uint32_t){} void beginTransmission(int){} void write(uint8_t){} int endTransmission(bool=true){return 0;} int requestFrom(uint8_t,uint8_t){return 2;} int read(){return 0;} };
extern TwoWire Wire, Wire1;
