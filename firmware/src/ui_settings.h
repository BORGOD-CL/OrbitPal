#pragma once
void settingsInit();
void settingsShow();
void settingsHide();
bool settingsActive();
void settingsSetLink(const char* link);
void settingsRefreshValues();
void settingsScrollBottom();
void settingsScrollTo(int y);
void settingsSetWifiPortalCb(void (*cb)());
void settingsToggleLanguage();

void settingsEditClock();

void settingsSounds();

void settingsExternal();
