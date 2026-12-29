#pragma once
#include "frame_parse.h"
void standbyInit();
void standbySetState(QState s);
void standbyTick();
void standbyShow();
void standbyHide();
bool standbyActive();