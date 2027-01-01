#pragma once

#include <ArduinoJson.h>
#include <WiFi.h>
#include <esp_system.h>

// Minns ett WiFi-avbrott i NVS tills driftstatistiken fått kvittens på det:
// var anslutningen föll, omstarter och vad som gjordes i setup-läget. Nätet
// och routern sparas bara som korta hashar.
namespace OfflineLog {

enum class Stage : uint8_t { NoAp, Auth, NoIp, Dns, Server, Count };

// Korta koder ("poweron", "panic") i stället för text, så att servern kan
// gruppera på dem utan att tolka fritext.
const char *resetCode(uint8_t reason);

// I setup(), före WiFi. nightly = omstarten var planerad.
void begin(uint32_t boot, esp_reset_reason_t reset, bool nightly);
void beginConnect(const String &ssid, bool portalRetry);
void connectTimedOut();
void noteOnline();
void noteSetup();
void notePortalOpened();
void noteWifiChanged();
void noteScannedAp(const uint8_t *bssid, int32_t channel, int32_t rssi);
void noteFailure(Stage stage, int16_t reason = 0);
void noteFirstReport();
uint32_t recoverySequence();
void loop(bool inLiveWindow);

bool hasData();
void toJson(JsonObject out);
String summary();
void clear();

}  // namespace OfflineLog
