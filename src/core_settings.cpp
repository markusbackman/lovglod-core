#include "core_settings.h"
#include "shl_config.h"
#include "telemetry.h"

void CoreSettings::openWrite(Preferences &p) {
    _writes++;
    p.begin(_ns, /*readOnly=*/false);
}

void CoreSettings::load() {
    Preferences p;
    p.begin(_ns, /*readOnly=*/true);
    wifiSsid          = p.getString("ssid", "");
    wifiPass          = p.getString("pass", "");
    name              = p.getString(_nameKey, "");
    goalDelayS        = p.getUChar("goaldly", GOAL_DELAY_DEFAULT_S);
    const bool arena  = p.getBool("goaldlyarena", false);
    otaSource         = p.getString("otasrc", _otaDefault);
    otaBeta           = p.getBool("otabeta", false);
    otaBadVersion     = p.getString("otabadv", "");
    otaBadCount       = p.getUChar("otabadc", 0);
    otaPendingVersion = p.getString("otapend", "");
    debugPush         = p.getBool("dbgpush", false);
    statsBasic        = p.getBool("telebas", true);
    statsExtended     = p.getBool("tele", true);
    deviceId          = p.getString("lampid", "");
    liveUuid          = p.getString("liveuuid", "");
    liveStart         = p.getULong("livestart", 0);
    liveHome          = p.getString("livehome", "");
    liveAway          = p.getString("liveaway", "");
    liveScoreHome     = p.getChar("livesh", -1);
    liveScoreAway     = p.getChar("livesa", -1);
    bootCount         = p.getULong("boots", 0);
    abnormalBoots     = p.getULong("badboots", 0);
    const bool own    = loadOwn(p);
    p.end();

    if (goalDelayS > GOAL_DELAY_MAX_S) goalDelayS = GOAL_DELAY_MAX_S;
    // Fördröjningen räknades förr från när SHL rapporterade målet, nu från när
    // det gjordes. En gammal siffra är för låg och lyfts en gång; sänker någon
    // den efteråt får det stå.
    if (!arena && goalDelayS < GOAL_DELAY_DEFAULT_S) goalDelayS = GOAL_DELAY_DEFAULT_S;
    const bool newId = deviceId.length() != 16;
    if (newId) deviceId = Telemetry::newId();
    if (own || newId || !arena) save();
}

void CoreSettings::save() {
    Preferences p;
    openWrite(p);
    p.putString("ssid", wifiSsid);
    p.putString("pass", wifiPass);
    p.putString(_nameKey, name);
    p.putUChar("goaldly", goalDelayS);
    p.putBool("goaldlyarena", true);       // se load()
    p.putString("otasrc", otaSource);
    p.putBool("otabeta", otaBeta);
    p.putString("otabadv", otaBadVersion);
    p.putUChar("otabadc", otaBadCount);
    p.putString("otapend", otaPendingVersion);
    p.putBool("dbgpush", debugPush);
    p.putBool("telebas", statsBasic);
    p.putBool("tele", statsExtended);
    p.putString("lampid", deviceId);
    saveOwn(p);
    p.end();
}

void CoreSettings::clearWifi() {
    wifiSsid = "";
    wifiPass = "";
    save();
}

// Bara räknarna: det här körs vid varje start, även i en omstartsloop.
void CoreSettings::noteBoot(bool poweredOn, bool abnormal) {
    bootCount++;
    if (poweredOn)     abnormalBoots = 0;
    else if (abnormal) abnormalBoots++;
    Preferences p;
    openWrite(p);
    p.putULong("boots", bootCount);
    p.putULong("badboots", abnormalBoots);
    p.end();
}

void CoreSettings::noteLiveGame(const String &uuid, uint32_t startUtc, const String &home, const String &away) {
    if (uuid == liveUuid && startUtc == liveStart) return;
    liveUuid = uuid; liveStart = startUtc; liveHome = home; liveAway = away;
    liveScoreHome = liveScoreAway = -1;
    Preferences p;
    openWrite(p);
    // Ställningen först: går strömmen mitt i ska den nya matchen inte ärva den.
    p.putChar("livesh", -1);
    p.putChar("livesa", -1);
    p.putString("liveuuid", liveUuid);
    p.putULong("livestart", liveStart);
    p.putString("livehome", liveHome);
    p.putString("liveaway", liveAway);
    p.end();
}

void CoreSettings::noteLiveScore(int home, int away) {
    if (home == liveScoreHome && away == liveScoreAway) return;
    liveScoreHome = home; liveScoreAway = away;
    Preferences p;
    openWrite(p);
    p.putChar("livesh", liveScoreHome);
    p.putChar("livesa", liveScoreAway);
    p.end();
}

// Räknaren börjar om för varje version, så att en ny får ett ärligt försök.
void CoreSettings::noteOtaFailure(const String &version) {
    if (otaBadVersion != version) { otaBadVersion = version; otaBadCount = 0; }
    if (otaBadCount < 255) otaBadCount++;
    save();
}

void CoreSettings::noteOtaRollback(const String &version) {
    otaBadVersion     = version;
    otaBadCount       = kOtaMaxFailures;
    otaPendingVersion = "";
    save();
}

void CoreSettings::noteOtaPending(const String &version) { otaPendingVersion = version; save(); }

void CoreSettings::clearOtaPending() {
    if (!otaPendingVersion.length()) return;
    otaPendingVersion = "";
    save();
}

void CoreSettings::clearOtaFailures() {
    if (!otaBadVersion.length() && !otaBadCount) return;
    otaBadVersion = "";
    otaBadCount   = 0;
    save();
}

bool CoreSettings::otaBlocked(const String &version) const {
    return otaBadVersion == version && otaBadCount >= kOtaMaxFailures;
}
