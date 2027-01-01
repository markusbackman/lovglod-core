#pragma once
#include <Arduino.h>
#define WL_CONNECTED 3
struct WiFiStub { int status() { return 0; } };
inline WiFiStub WiFi;
