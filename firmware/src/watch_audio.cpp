// v1 release path: the watch exposes CDC only. BOOT captures PCM locally.
#include <stdint.h>
bool watchStreaming(){return false;}
void watchStreamStart(int16_t*){}
void watchStreamPublish(unsigned){}
unsigned watchStreamPosition(){return 0;}
