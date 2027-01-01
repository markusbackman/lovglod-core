#pragma once
#include <Arduino.h>

// Gemensam grund för LövGlöd och Hejaklack. Biblioteket vet inget om
// produkten det sitter i: namn, nyckel och version kommer in via Product, och
// det som ska synas eller sparas går ut via Hooks och OtaStore.
//
// begin() ska anropas i setup(), före första användningen av Shl, Updater
// eller NetCheck. Strängarna kopieras inte — använd literaler.
namespace LovGlodCore {

struct Product {
    const char *userAgent;       // "LovGlod/1.2.3"
    const char *version;         // FW_VERSION
    const char *otaPublicKey;    // PEM, produktens egen nyckel
    const char *otaAsset;        // binärens namn i releasen
    const char *otaManifest;     // manifestets namn i releasen
    const char *statsHost;       // driftstatistikens värd, nullptr = ingen
};

struct Hooks {
    void (*otaProgress)(int pct);                // 0–100, -1 = installationen gav upp
    void (*flashBegin)();                        // runt varje flashskrivning under OTA
    void (*flashEnd)();
    void (*otaFailed)(const String &detail);     // till driftstatistiken
    void (*statsUnreachable)(bool dnsFailed);    // nätverkskollen nådde inte statsHost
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

// Alla krokar får vara nullptr. log är Serial eller något som speglar den.
void begin(const Product &product, const Hooks &hooks, OtaStore &store, Print &log);

// För biblioteket självt.
const Product &product();
const Hooks   &hooks();
OtaStore      *store();
Print         &log();

}  // namespace LovGlodCore
