#pragma once
#include <Arduino.h>
struct WiFiClientSecure : Print {
    void setInsecure() {}
    void setTimeout(int) {}
    int  connect(const char *, int) { return 0; }
    bool connected() { return false; }
    int  available() { return 0; }
    int  read() { return -1; }
    int  read(uint8_t *, size_t) { return -1; }
    void stop() {}
};
