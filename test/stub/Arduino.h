// Precis så mycket Arduino att shl.cpp går att bygga på datorn. Nätet är
// alltid nere här: testerna matar in ramar med Shl::injectFrame().
#pragma once
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <string>

inline uint32_t gMillis = 1000;
inline uint32_t millis() { return gMillis; }
inline void delay(uint32_t) {}

class String : public std::string {
public:
    String() = default;
    String(const char *s) : std::string(s ? s : "") {}
    String(const std::string &s) : std::string(s) {}
    explicit String(int v) : std::string(std::to_string(v)) {}
    explicit String(long v) : std::string(std::to_string(v)) {}
    explicit String(unsigned v) : std::string(std::to_string(v)) {}
    explicit String(unsigned long v) : std::string(std::to_string(v)) {}
    int    indexOf(const char *s) const { const size_t p = find(s); return p == npos ? -1 : (int)p; }
    int    indexOf(const String &s) const { return indexOf(s.c_str()); }
    int    indexOf(char c, size_t from = 0) const { const size_t p = find(c, from); return p == npos ? -1 : (int)p; }
    String substring(size_t a) const { return a >= size() ? String() : String(substr(a)); }
    String substring(size_t a, size_t b) const { return a >= size() ? String() : String(substr(a, b - a)); }
    bool   startsWith(const char *s) const { return rfind(s, 0) == 0; }
    bool   endsWith(const char *s) const { const size_t n = strlen(s); return size() >= n && !compare(size() - n, n, s); }
    void   remove(size_t i, size_t n = npos) { if (i < size()) erase(i, n); }
    void   trim() {
        while (size() && isspace((unsigned char)back())) pop_back();
        while (size() && isspace((unsigned char)front())) erase(0, 1);
    }
    void   toLowerCase() { for (char &c : *this) c = (char)tolower(c); }
};
inline String operator+(const String &a, const String &b) { return String(static_cast<const std::string &>(a) + static_cast<const std::string &>(b)); }
inline String operator+(const String &a, const char *b) { return a + String(b); }
inline String operator+(const char *a, const String &b) { return String(a) + b; }

class Print {
public:
    virtual ~Print() = default;
    size_t print(const String &) { return 0; }
    size_t println(const String & = String()) { return 0; }
    size_t printf(const char *, ...) { return 0; }
};
inline Print Serial;
