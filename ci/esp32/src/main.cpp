// Rör vid allt i biblioteket, så att det kompileras och länkas.
#include <Arduino.h>
#include <WiFi.h>
#include <lovglod_core.h>
#include <netcheck.h>
#include <request_guard.h>
#include <shl.h>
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

void setup() {
    LovGlodCore::begin({"CI/0.0.0", "0.0.0", "", "firmware.bin", "firmware.json", nullptr}, {}, store, Serial);
}

void loop() {
    NextGame n; LastResult l; Standing t; LiveScore s; LiveEvent e;
    Shl::fetchNextGame(n); Shl::fetchLastResult(l); Shl::fetchOngoingGame(n); Shl::fetchStanding(t);
    Shl::pollLiveScore(n.uuid, s); Shl::sseStart(n.uuid, n.startUtc); Shl::ssePump(s); Shl::popEvent(e);
    Updater::checkAndApply("markusbackman/lovglod");
    NetCheck::run();
    RequestGuard::hostAllowed("x", "y", "z");
}
