#pragma once
#include <Arduino.h>
#include <Preferences.h>

// Inställningarna som båda produkterna har, sparade i NVS. Produkten ärver och
// lägger till sina egna i loadOwn() och saveOwn(). Överlever omstart och OTA.
//
// Nycklarna i NVS ligger på enheter ute i fält: byt aldrig namn på dem.
class CoreSettings {
public:
    // ns = NVS-namnrymden, nameKey = nyckeln för enhetens namn.
    CoreSettings(const char *ns, const char *nameKey, const char *defaultOtaSource)
        : _ns(ns), _nameKey(nameKey), _otaDefault(defaultOtaSource) {}
    virtual ~CoreSettings() = default;

    String   wifiSsid;
    String   wifiPass;
    String   name;                 // ägarens smeknamn, tomt = inget
    uint8_t  goalDelayS = 0;       // tv-fördröjning, se shl_config.h

    String   otaSource;            // "owner/repo" eller manifest-URL. Tom = av
    bool     otaBeta = false;
    String   otaBadVersion;        // versionen som inte gick att installera
    uint8_t  otaBadCount = 0;
    String   otaPendingVersion;    // installerad men inte kvitterad än

    bool     debugPush = false;    // testläget: ta emot matchläge på /api/push

    // Driftstatistiken, se telemetry.h. deviceId slumpas vid första starten och
    // är det enda som identifierar enheten utåt. "Glöm WiFi" rör det inte.
    bool     statsBasic = true;
    bool     statsExtended = true;
    String   deviceId;             // 16 hex

    // Matchen som pågår. En match som startat finns varken bland kommande eller
    // spelade, så utan den här tappar en omstart den.
    String   liveUuid;
    uint32_t liveStart = 0;        // UTC epoch, 0 = ingen
    String   liveHome, liveAway;
    int8_t   liveScoreHome = -1;   // högsta ställning vi sett, -1 = ingen
    int8_t   liveScoreAway = -1;

    uint32_t bootCount = 0;        // alla starter
    uint32_t abnormalBoots = 0;    // onormala i följd sedan strömpåslag

    void load();
    void save();
    // Antal skrivningar till flashen sedan start. Testriggen håller koll.
    uint32_t nvsWrites() const { return _writes; }

    bool hasWifi() const { return wifiSsid.length() > 0; }
    void clearWifi();
    void noteBoot(bool poweredOn, bool abnormal);
    void noteLiveGame(const String &uuid, uint32_t startUtc, const String &home, const String &away);
    void noteLiveScore(int home, int away);

    void noteOtaFailure(const String &version);
    // Startade och rullades tillbaka: blockeras direkt, till skillnad från en
    // nedladdning som misslyckats och gärna får försökas om.
    void noteOtaRollback(const String &version);
    void noteOtaPending(const String &version);
    void clearOtaPending();
    void clearOtaFailures();
    bool otaBlocked(const String &version) const;

protected:
    // Körs när de gemensamma fälten är lästa. true = spara direkt efteråt.
    virtual bool loadOwn(Preferences &) { return false; }
    virtual void saveOwn(Preferences &) {}

private:
    static constexpr uint8_t kOtaMaxFailures = 3;
    const char *_ns, *_nameKey, *_otaDefault;
    uint32_t    _writes = 0;

    void openWrite(Preferences &p);
};
