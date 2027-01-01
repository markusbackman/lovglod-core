#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>
#include "core_settings.h"

// Gemensam grund för LövGlöd och Hejaklack. Biblioteket vet inget om
// produkten det sitter i: namn, nyckel och version kommer in via Product, och
// det som ska synas går ut via Hooks.
//
// begin() ska anropas i setup(), efter settings.load() och före resten av
// biblioteket. Strängarna kopieras inte — använd literaler.
namespace LovGlodCore {

struct Product {
    const char *title;           // "Hejaklack", som det står på adminsidan
    const char *hostname;        // "hejaklack" → http://hejaklack.local
    const char *apPrefix;        // setup-nätets namn, utan de fyra sista tecknen
    const char *userAgent;       // "LovGlod/1.2.3"
    const char *version;         // FW_VERSION
    const char *otaPublicKey;    // PEM, produktens egen nyckel
    const char *otaAsset;        // binärens namn i releasen
    const char *otaManifest;     // manifestets namn i releasen
    const char *statsHost;       // driftstatistikens värd, nullptr = ingen
    const char *statsKey;        // nyckeln servern kräver, inte hemlig
    const char *statsProduct;    // "lovglod" eller "hejaklack", så att flottan kan skilja dem åt
};

struct Hooks {
    void (*otaProgress)(int pct);                // 0–100, -1 = installationen gav upp
    void (*flashBegin)();                        // runt varje flashskrivning under OTA
    void (*flashEnd)();
    void (*statsFields)(JsonObject report);      // det som är unikt för produkten, bara i utökad rapport
    void (*statsSent)(bool ok, uint32_t ms);     // efter varje försök att skicka
};

// Alla krokar får vara nullptr. log är Serial eller något som speglar den.
void begin(const Product &product, const Hooks &hooks, CoreSettings &settings, Print &log);

// För biblioteket självt.
const Product &product();
const Hooks   &hooks();
CoreSettings  *settings();       // nullptr före begin()
Print         &log();

}  // namespace LovGlodCore
