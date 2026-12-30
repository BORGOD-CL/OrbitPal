#pragma once
#include <ctime>
#ifdef ARDUINO
time_t savedClock();
void clockService();
void clockCheckpoint();
int clockProbe();
void clockHostSync();
bool clockManual(time_t now);
const char* clockLabel();
#else
inline time_t savedClock(){return 0;}
#endif
