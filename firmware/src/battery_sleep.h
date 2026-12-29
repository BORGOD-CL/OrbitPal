#pragma once
#include "ble_transport.h"
#include "wifi_transport.h"
bool batteryNap(BleTransport&,WifiTransport&);
unsigned napCount();
unsigned napSeconds();
unsigned napErrors();
