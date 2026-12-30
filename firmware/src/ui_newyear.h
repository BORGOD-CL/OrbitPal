#pragma once
void newyearInit();
void newyearShow();
void newyearHide();
bool newyearActive();
bool newyearScreenActive();
void newyearTick();
void newyearPreviewStart();
bool newyearPreviewActive();
void newyearPreviewEnd();
void newyearExitToDial();
void calendarWeather(const char*);
void calendarTap(int y);
bool calendarCelebrating();
int calendarSavedDay();

int calendarCity();
const char* calendarPlace();
bool calendarSetPlace(const char*);
const char* calendarCityLabel();
bool calendarSelectCity(int city);
bool calendarGift(const char* packet);
