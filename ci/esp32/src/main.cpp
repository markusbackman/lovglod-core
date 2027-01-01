// Rör vid allt i biblioteket, så att det kompileras och länkas.
#include <Arduino.h>
#include <WiFi.h>
#include <lovglod_core.h>
#include <netcheck.h>
#include <offlinelog.h>
#include <request_guard.h>
#include <shl.h>
#include <telemetry.h>
#include <updater.h>

class Store : public LovGlodCore::OtaStore {
    bool    beta() const override { return false; }
    bool    blocked(const String &) const override { return false; }
    uint8_t failures() const override { return 0; }
    void    noteFailure(const String &) override {}
    void    notePending(const String &) override {}
    void    clearFailures() override {}
};
static Store store;

class Stats : public LovGlodCore::StatsStore {
    bool     basic() const override { return true; }
    bool     extended() const override { return true; }
    String   id() const override { return Telemetry::newId(); }
    String   name() const override { return ""; }
    uint32_t boots() const override { return 1; }
    uint32_t abnormalBoots() const override { return 0; }
};
static Stats stats;

void setup() {
    LovGlodCore::begin({"CI/0.0.0", "0.0.0", "", "firmware.bin", "firmware.json", "example.com", "x", "ci"},
                       {}, store, Serial, &stats);
    OfflineLog::begin(1, esp_reset_reason(), false);
    Telemetry::checkCrashedInSend();
}

void loop() {
    NextGame n; LastResult l; Standing t; LiveScore s; LiveEvent e;
    Shl::fetchNextGame(n); Shl::fetchLastResult(l); Shl::fetchOngoingGame(n); Shl::fetchStanding(t);
    Shl::pollLiveScore(n.uuid, s); Shl::sseStart(n.uuid, n.startUtc); Shl::ssePump(s); Shl::popEvent(e);
    Updater::checkAndApply("markusbackman/lovglod");
    NetCheck::run();
    Telemetry::loop(false);
    OfflineLog::loop(false);
    Serial.println(Telemetry::preview() + Telemetry::supportCode("0") + OfflineLog::summary());
    RequestGuard::hostAllowed("x", "y", "z");
}
