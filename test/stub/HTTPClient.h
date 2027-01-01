#pragma once
#include <Arduino.h>
#include <WiFiClientSecure.h>
#define HTTP_CODE_OK 200
struct HTTPClient {
    void   setTimeout(int) {}
    void   setConnectTimeout(int) {}
    void   setReuse(bool) {}
    bool   begin(WiFiClientSecure &, const String &) { return false; }
    void   addHeader(const char *, const String &) {}
    int    GET() { return -1; }
    String getString() { return String(); }
    void   end() {}
};
