#pragma once
#include <WiFiClientSecure.h>

// Inställningar för varje TLS-anslutning. Arduino-kärnan ger handslaget 120 s
// när servern tar emot anslutningen men sedan inte svarar, oavsett setTimeout().
// Allt nätverk går i loop(), så under tiden svarar varken adminsidan eller
// seriekabeln. Ett vanligt handslag tar en till två sekunder.
constexpr uint32_t TLS_HANDSHAKE_S = 10;

inline void setupTls(WiFiClientSecure &c, uint32_t timeoutS) {
    c.setInsecure();                          // bara publik data, se shl.cpp och updater.cpp
    c.setTimeout(timeoutS);                   // sekunder i kärna 2; kärna 3 går på HTTPClients gränser
    c.setHandshakeTimeout(TLS_HANDSHAKE_S);   // sekunder i båda
}
