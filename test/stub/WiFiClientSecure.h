#pragma once
#include <Arduino.h>
struct WiFiClientSecure : Print {
    void setInsecure() {}
    void setTimeout(int) {}
    void setHandshakeTimeout(unsigned long) {}
    int  connect(const char *, int, int = 0) { return 0; }
    bool connected() { return false; }
    int  available() { return 0; }
    int  read() { return -1; }
    int  read(uint8_t *, size_t) { return -1; }
    void stop() {}
};
