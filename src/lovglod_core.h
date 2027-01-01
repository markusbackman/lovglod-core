#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Gemensam grund för LövGlöd och Hejaklack. Biblioteket vet inget om
// produkten det sitter i: namn, nyckel och version kommer in via Product, och
// det som ska synas eller sparas går ut via Hooks och OtaStore.
//
// begin() ska anropas i setup(), före första användningen av Shl, Updater,
// NetCheck eller Telemetry. Strängarna kopieras inte — använd literaler.
namespace LovGlodCore {

struct Product {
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

// Det uppdateringen behöver minnas mellan starter. Produkten sparar det i NVS.
class OtaStore {
public:
    virtual ~OtaStore() = default;
    virtual bool    beta() const = 0;
    virtual bool    blocked(const String &version) const = 0;
    virtual uint8_t failures() const = 0;
    virtual void    noteFailure(const String &version) = 0;
    virtual void    notePending(const String &version) = 0;
    virtual void    clearFailures() = 0;
};

// Det driftstatistiken behöver veta. Nivåerna väljer ägaren, se telemetry.h.
class StatsStore {
public:
    virtual ~StatsStore() = default;
    virtual bool     basic() const = 0;
    virtual bool     extended() const = 0;
    virtual String   id() const = 0;             // 16 hex, från Telemetry::newId()
    virtual String   name() const = 0;           // ägarens smeknamn, tomt = inget
    virtual uint32_t boots() const = 0;
    virtual uint32_t abnormalBoots() const = 0;  // i följd
};

// Alla krokar får vara nullptr. log är Serial eller något som speglar den.
void begin(const Product &product, const Hooks &hooks, OtaStore &store, Print &log,
           StatsStore *stats = nullptr);

// För biblioteket självt.
const Product &product();
const Hooks   &hooks();
OtaStore      *store();
StatsStore    *stats();
Print         &log();

}  // namespace LovGlodCore
