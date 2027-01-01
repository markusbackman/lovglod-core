// Rör vid allt i biblioteket, så att det kompileras och länkas.
#include <Arduino.h>
#include <WiFi.h>
#include <lovglod_core.h>
#include <netcheck.h>
#include <offlinelog.h>
#include <portal.h>
#include <request_guard.h>
#include <shl.h>
#include <telemetry.h>
#include <updater.h>

static CoreSettings settings("ci", "name", "markusbackman/lovglod");

void setup() {
    settings.load();
    LovGlodCore::begin({"CI", "ci", "CI-Setup", "CI/0.0.0", "0.0.0", "", "firmware.bin", "firmware.json", "example.com", "x", "ci"},
                       {}, settings, Serial);
    Portal::begin({});
    Portal::startAccessPoint();
    OfflineLog::begin(1, esp_reset_reason(), false);
    Telemetry::checkCrashedInSend();
}

void loop() {
    NextGame n; LastResult l; Standing t; LiveScore s; LiveEvent e;
    Shl::fetchNextGame(n); Shl::fetchLastResult(l); Shl::fetchOngoingGame(n); Shl::fetchStanding(t);
    Shl::pollLiveScore(n.uuid, s); Shl::sseStart(n.uuid, n.startUtc); Shl::ssePump(s); Shl::popEvent(e);
    Updater::checkAndApply("markusbackman/lovglod");
    NetCheck::run();
    Portal::loop();
    Portal::serialLoop();
    Telemetry::loop(false);
    OfflineLog::loop(false);
    Serial.println(Telemetry::preview() + Telemetry::supportCode("0") + OfflineLog::summary());
    RequestGuard::hostAllowed("x", "y", "z");
}
