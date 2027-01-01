#include "telemetry.h"
#include "lovglod_core.h"
#include "offlinelog.h"
#include "shl.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <ArduinoJson.h>
#include <Preferences.h>
#include <esp_attr.h>
#include <time.h>
#include <utility>

using LovGlodCore::product;
using LovGlodCore::settings;

namespace {

// Första rapporten skickas fem minuter efter uppkoppling: efter startens
// SHL-hämtning, och efter att en ny firmware hunnit kvitteras, så att "ota_ok"
// följer med redan i den.
constexpr uint32_t TELEMETRY_FIRST_MS          = 5UL * 60 * 1000;
constexpr uint32_t TELEMETRY_INTERVAL_MS       = 6UL * 60 * 60 * 1000;
constexpr uint32_t TELEMETRY_BASIC_INTERVAL_MS = 24UL * 60 * 60 * 1000;   // bara grunden
constexpr uint32_t TELEMETRY_RETRY_MS          = 30UL * 60 * 1000;        // efter ett misslyckat försök
constexpr uint32_t TELEMETRY_MIN_S             = 60UL * 60;               // golv för serverns intervall
constexpr uint32_t TELEMETRY_MAX_S             = 48UL * 60 * 60;          // ...och tak
// Händelser köas i RAM tills nästa rapport. Blir kön full slängs den äldsta.
constexpr uint8_t  TELEMETRY_QUEUE_MAX         = 16;

struct Event {
    uint32_t t;          // UTC epoch, 0 = klockan inte synkad när det hände
    uint32_t up;         // sekunder sedan start — går alltid att lita på
    String   type;
    String   detail;
};

Event    gQueue[TELEMETRY_QUEUE_MAX];
uint8_t  gCount     = 0;
uint32_t gDropped   = 0;              // händelser som föll ur en full kö
bool     gStarted   = false;
uint32_t gNextSend  = 0;
uint32_t gSeenRecovery = 0;
uint32_t gServerInterval = 0;         // ms, 0 = nivåns eget intervall
bool     gServerOff = false;          // Worker:n bad oss vila till nästa omstart
String   gStatus    = "Ingen rapport skickad än";
bool     gForce     = false;          // "Skicka nu" på /debug eller statussidan
bool     gForceFull = false;          // ...och då med hela rapporten, en gång
bool     gCrashOff  = false;          // förra försöket kraschade enheten
String   gLastCrash;                  // sparad i NVS, visas på /debug
String   gLastTrace;                  // stegen i senaste försöket, med tider

// ── Brödsmulor genom en krasch ──────────────────────────────────────────────
// En krasch mitt i rapporten syns annars bara som "panic", och en lampa hos
// någon annan har ingen seriell kabel att läsa backtracen från. RTC-minnet överlever en panic-omstart men inte ett
// strömavbrott, så där skriver send() vilket steg den är i innan varje steg
// som kan krascha. Hittar nästa start en smula vet vi var den dog.
enum Stage : uint8_t { ST_NONE, ST_DNS, ST_TCP, ST_TLS, ST_POST, ST_REPLY };

const char *stageName(uint8_t s) {
    switch (s) {
        case ST_DNS:   return "dns";
        case ST_TCP:   return "tcp";
        case ST_TLS:   return "tls";
        case ST_POST:  return "post";
        case ST_REPLY: return "svar";
        default:       return "okänt";
    }
}

struct Crumb {
    uint32_t magic;
    uint8_t  stage;
    uint32_t up;          // sekunder sedan start
    uint32_t heap;        // fritt heap när steget började
    uint32_t stack;       // loop-taskens minsta lediga stack hittills, byte (inte LED-taskens)
    uint32_t crashes;     // kraschar i send() sedan strömpåslag
};

constexpr uint32_t CRUMB_MAGIC = 0x7E1E5E4D;
RTC_NOINIT_ATTR Crumb rtcCrumb;

void crumb(Stage s) {
    rtcCrumb.stage = s;
    rtcCrumb.up    = millis() / 1000;
    rtcCrumb.heap  = ESP.getFreeHeap();
    rtcCrumb.stack = uxTaskGetStackHighWaterMark(nullptr);
    rtcCrumb.magic = s == ST_NONE ? 0 : CRUMB_MAGIC;
}

uint32_t nowUtc() {
    const time_t t = time(nullptr);
    return t > 1600000000 ? (uint32_t)t : 0;   // osynkad klocka står nära 1970
}

const char *resetCode() { return OfflineLog::resetCode(esp_reset_reason()); }

// Grunden räcker för att se att lampan lever och svara i telefon: version,
// kanal, upptid, omstarter och hur uppdateringarna gått. Resten — namn,
// signal, minne, inställningar, SHL-räknare och övriga händelser — följer
// bara med i den utökade rapporten.
bool isOtaEvent(const String &type) { return type.startsWith("ota_"); }

void build(JsonDocument &doc, bool full, bool support = false) {
    doc["v"]        = 2;                           // schemaversion
    doc["lvl"]      = full ? 2 : 1;                // 1 = grund, 2 = utökad
    if (support) doc["support"] = true;            // skickad med knappen för support
    doc["product"]  = product().statsProduct;
    doc["id"]       = settings()->deviceId;
    doc["fw"]       = product().version;
    doc["beta"]     = settings()->otaBeta;
    doc["t"]        = nowUtc();
    doc["up"]       = millis() / 1000;
    doc["boots"]    = settings()->bootCount;
    doc["badBoots"] = settings()->abnormalBoots;
    doc["reset"]    = resetCode();

    if (full) {
        const String &name = settings()->name;
        if (name.length()) doc["name"] = name;
        doc["heap"]     = ESP.getFreeHeap();
        doc["minHeap"]  = ESP.getMinFreeHeap();
        doc["rssi"]     = WiFi.RSSI();
        // Räknare sedan start, inte sedan förra rapporten: då tål de att en
        // rapport tappas, och servern räknar ut skillnaden själv.
        doc["shlErr"]   = Shl::httpErrors();
        doc["sseRe"]    = Shl::sseReconnects();
        if (gDropped) doc["dropped"] = gDropped;
        if (LovGlodCore::hooks().statsFields) LovGlodCore::hooks().statsFields(doc.as<JsonObject>());
    }

    JsonArray ev = doc["events"].to<JsonArray>();
    for (uint8_t i = 0; i < gCount; i++) {
        if (!full && !isOtaEvent(gQueue[i].type)) continue;
        JsonObject e = ev.add<JsonObject>();
        e["type"] = gQueue[i].type;
        e["t"]    = gQueue[i].t;
        e["up"]   = gQueue[i].up;
        if (gQueue[i].detail.length()) e["detail"] = gQueue[i].detail;
    }
}

void appendOffline(JsonDocument &doc, bool full) {
    if (full && OfflineLog::hasData()) OfflineLog::toJson(doc["offline"].to<JsonObject>());
}

// Worker:n kan svara {"interval": sekunder, "enabled": false}. Båda gäller bara
// till nästa omstart — det är en ventil, inte en inställning.
void applyReply(const String &body) {
    JsonDocument doc;
    if (deserializeJson(doc, body)) return;
    if (doc["enabled"].is<bool>() && !doc["enabled"].as<bool>()) gServerOff = true;
    if (doc["interval"].is<uint32_t>()) {
        const uint32_t s = constrain(doc["interval"].as<uint32_t>(),
                                     TELEMETRY_MIN_S, TELEMETRY_MAX_S);
        gServerInterval = s * 1000UL;
    }
}

// Stegvis förkontroll innan HTTPClient tar över: namnuppslag, ren TCP och
// ett TLS-handslag var för sig. Kraschar lampan säger smulorna vilket av
// stegen som tog den med sig.
bool preflight(uint32_t &t0) {
    auto lap = [&](const char *name) {
        gLastTrace += String(name) + " " + String(millis() - t0) + " ms, ";
        t0 = millis();
    };

    crumb(ST_DNS);
    IPAddress ip;
    if (!WiFi.hostByName(product().statsHost, ip)) {
        OfflineLog::noteFailure(OfflineLog::Stage::Dns);
        gLastTrace += "dns misslyckades";
        gStatus = "Misslyckades (namnuppslag)";
        return false;
    }
    lap("dns");

    crumb(ST_TCP);
    {
        WiFiClient tcp;
        const bool ok = tcp.connect(ip, 443, 6000) == 1;
        tcp.stop();
        if (!ok) {
            OfflineLog::noteFailure(OfflineLog::Stage::Server);
            gLastTrace += "tcp misslyckades";
            gStatus = "Misslyckades (TCP till " + ip.toString() + ")";
            return false;
        }
    }
    lap("tcp");

    crumb(ST_TLS);
    {
        WiFiClientSecure tls;
        tls.setInsecure();
        tls.setTimeout(10);
        const bool ok = tls.connect(product().statsHost, 443) == 1;
        char err[80] = "";
        if (!ok) tls.lastError(err, sizeof(err));
        tls.stop();
        if (!ok) {
            OfflineLog::noteFailure(OfflineLog::Stage::Server);
            gLastTrace += String("tls misslyckades: ") + err;
            gStatus = String("Misslyckades (TLS: ") + err + ")";
            return false;
        }
    }
    lap("tls");
    return true;
}

// Utökad var 6:e timme, grunden en gång per dygn. Worker:n kan sätta ett eget
// intervall för båda.
uint32_t interval() {
    if (gServerInterval) return gServerInterval;
    return settings()->statsExtended ? TELEMETRY_INTERVAL_MS : TELEMETRY_BASIC_INTERVAL_MS;
}

bool send(bool full, bool support = false) {
    String body;
    bool includedOffline;
    uint32_t t0;
    {
        JsonDocument doc;
        build(doc, full, support);
        gLastTrace = "";
        t0 = millis();
        if (!preflight(t0)) {
            crumb(ST_NONE);
            return false;
        }
        if (full) OfflineLog::noteFirstReport();
        appendOffline(doc, full);
        includedOffline = doc["offline"].is<JsonObject>();
        const size_t bytes = measureJson(doc);
        if (doc.overflowed() || !body.reserve(bytes) || serializeJson(doc, body) != bytes) {
            crumb(ST_NONE);
            gStatus = "Kunde inte bygga rapporten";
            return false;
        }
    }

    // Samma avvägning som mot SHL: innehållet är inte känsligt, och en
    // hårdkodad rot-CA gör bara lampan tyst den dag Cloudflare byter kedja.
    WiFiClientSecure secure;
    secure.setInsecure();
    secure.setTimeout(10);

    HTTPClient http;
    http.setTimeout(8000);
    http.setConnectTimeout(6000);
    http.setReuse(false);
    if (!http.begin(secure, "https://" + String(product().statsHost) + "/v1/rapport")) {
        OfflineLog::noteFailure(OfflineLog::Stage::Server);
        crumb(ST_NONE);
        gStatus = "Kunde inte starta anropet";
        return false;
    }
    http.addHeader("Content-Type", "application/json");
    http.addHeader("X-LovGlod-Key", product().statsKey);
    http.addHeader("User-Agent", product().userAgent);

    crumb(ST_POST);
    const size_t bodyBytes = body.length();
    const int code = http.POST(std::move(body));
    gLastTrace += "post " + String(millis() - t0) + " ms, ";
    t0 = millis();
    crumb(ST_REPLY);
    const String reply = code > 0 ? http.getString() : String();
    http.end();
    crumb(ST_NONE);
    gLastTrace += "svar " + String(millis() - t0) + " ms (" + String(code) + ")";

    if (code != 200 && code != 204) {
        // Servern är nåbar när den ber oss vänta, så detta är inget avbrott.
        if (code != 429) OfflineLog::noteFailure(OfflineLog::Stage::Server, code);
        gStatus = "Misslyckades (" + (code > 0 ? "HTTP " + String(code)
                                                 : String(HTTPClient::errorToString(code))) + ")";
        return false;
    }

    applyReply(reply);
    if (full && includedOffline) OfflineLog::clear();
    if (full && gLastCrash.length()) {
        // Kraschen följde med som händelse i den här rapporten.
        Preferences p;
        p.begin("tele", false);
        p.remove("crash");
        p.end();
    }
    gCount   = 0;
    gDropped = 0;
    gStatus  = "Senast skickad efter " + String(millis() / 60000) + " min upptid, " +
               String(bodyBytes) + " byte";
    return true;
}

}  // namespace

namespace Telemetry {

bool available() { return product().statsHost && settings(); }

void checkCrashedInSend() {
    const bool powerOn = esp_reset_reason() == ESP_RST_POWERON;
    if (powerOn || rtcCrumb.magic != CRUMB_MAGIC) {
        // Efter strömpåslag är RTC-minnet skräp. Räknaren börjar om, men den
        // senaste kraschen ligger kvar i NVS tills en rapport gått fram.
        if (powerOn) rtcCrumb.crashes = 0;
    } else {
        rtcCrumb.crashes++;
        gCrashOff  = true;             // tyst till nästa strömpåslag
        gLastCrash = String("kraschade i steget ") + stageName(rtcCrumb.stage) +
                     " efter " + String(rtcCrumb.up) + " s upptid, heap " +
                     String(rtcCrumb.heap) + " B, minsta lediga stack " +
                     String(rtcCrumb.stack) + " B, omstart: " + resetCode() +
                     ", " + String(rtcCrumb.crashes) + " gånger sedan strömpåslag";
        LovGlodCore::log().printf("[tele] förra rapporten %s\n", gLastCrash.c_str());
        event("tele_crash", String(stageName(rtcCrumb.stage)) + " heap=" +
                            String(rtcCrumb.heap) + " stack=" + String(rtcCrumb.stack));
        Preferences p;
        p.begin("tele", false);
        p.putString("crash", gLastCrash);
        p.end();
    }
    rtcCrumb.magic = 0;

    if (gLastCrash.isEmpty()) {
        Preferences p;
        p.begin("tele", true);
        gLastCrash = p.getString("crash", "");
        p.end();
        if (gLastCrash.length()) event("tele_crash_tidigare", gLastCrash);
    }
}

void requestSend(bool full) {
    gForce     = true;
    gForceFull = gForceFull || full;
}

void event(const char *type, const String &detail) {
    if (gCount == TELEMETRY_QUEUE_MAX) {
        for (uint8_t i = 1; i < gCount; i++) gQueue[i - 1] = gQueue[i];
        gCount--;
        gDropped++;
    }
    gQueue[gCount++] = Event{nowUtc(), millis() / 1000, type, detail.substring(0, 80)};
}

void loop(bool inLiveWindow) {
    if (!available()) return;
    const uint32_t recovery = OfflineLog::recoverySequence();
    if (settings()->statsExtended && recovery != gSeenRecovery) {
        gSeenRecovery = recovery;
        gStarted = true;
        gNextSend = millis();
    }

    // Knapparna går före allt annat: matchfönster, serverns paus, avstängningen
    // efter en krasch och inställningen. Den som trycker på "Skicka till
    // support" har sagt ja till just den rapporten, hel, även om statistiken
    // annars är av eller bara grunden.
    if (gForce) {
        const bool full    = gForceFull || settings()->statsExtended;
        const bool support = gForceFull;
        gForce     = false;
        gForceFull = false;
        if (!support && !settings()->statsBasic) return;
        gStarted   = true;
        gCrashOff  = false;
        const uint32_t s0 = millis();
        const bool ok = send(full, support);
        if (LovGlodCore::hooks().statsSent) LovGlodCore::hooks().statsSent(ok, millis() - s0);
        gNextSend  = millis() + (ok ? interval() : TELEMETRY_RETRY_MS);
        LovGlodCore::log().printf("[tele] %s — %s\n", gStatus.c_str(), gLastTrace.c_str());
        return;
    }

    if (!settings()->statsBasic) return;
    if (gServerOff || gCrashOff) return;

    if (!gStarted) {
        gStarted  = true;
        gNextSend = millis() + TELEMETRY_FIRST_MS;
        return;
    }
    if ((int32_t)(millis() - gNextSend) < 0) return;
    if (inLiveWindow) return;         // väntar in slutsignalen, och tar då kön med sig

    const uint32_t s0 = millis();
    const bool ok = send(settings()->statsExtended);
    if (LovGlodCore::hooks().statsSent) LovGlodCore::hooks().statsSent(ok, millis() - s0);
    gNextSend = millis() + (ok ? interval() : TELEMETRY_RETRY_MS);
    LovGlodCore::log().printf("[tele] %s — %s\n", gStatus.c_str(), gLastTrace.c_str());
}

String newId() {
    char buf[17];
    snprintf(buf, sizeof(buf), "%08lx%08lx", (unsigned long)esp_random(), (unsigned long)esp_random());
    return buf;
}

String supportCode(const String &id) {
    const uint64_t n = strtoull(id.c_str(), nullptr, 16) % 100000000ULL;
    char buf[10];
    snprintf(buf, sizeof(buf), "%04lu-%04lu", (unsigned long)(n / 10000), (unsigned long)(n % 10000));
    return buf;
}

String preview() {
    if (!available()) return "";
    JsonDocument doc;
    build(doc, settings()->statsExtended);
    appendOffline(doc, settings()->statsExtended);
    String out;
    serializeJsonPretty(doc, out);
    return out;
}

const String &statusText() {
    static const String off     = "Avstängd i inställningarna";
    static const String none    = "Ingen mottagare inbyggd i den här firmwaren";
    static const String paused  = "Pausad av servern till nästa omstart";
    if (!available())       return none;
    if (!settings()->statsBasic) return off;
    if (gServerOff)          return paused;
    if (gCrashOff) {
        static String crashed;
        crashed = "Avstängd till nästa strömpåslag: förra försöket " + gLastCrash;
        return crashed;
    }
    return gStatus;
}

const String &lastTrace() { return gLastTrace; }
const String &lastCrash() { return gLastCrash; }

}  // namespace Telemetry
