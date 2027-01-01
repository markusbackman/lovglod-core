#include "portal.h"
#include "admin_assets.h"
#include "lovglod_core.h"
#include "netcheck.h"
#include "offlinelog.h"
#include "request_guard.h"
#include "shl.h"
#include "shl_config.h"
#include "telemetry.h"
#include "updater.h"
#include <DNSServer.h>
#include <WebServer.h>
#include <WiFi.h>
#include <esp_wifi.h>
#include <time.h>
#include <vector>

StatusInfo status;

using LovGlodCore::product;

namespace {

WebServer server(80);
DNSServer dns;
Portal::Extension gExt = {};
bool   gApMode = false;
bool   gRunning = false;
bool   gRoutesRegistered = false;    // WebServer kan inte ta bort en handler: registrera en gång
bool   gSubmitted = false;
bool   gRefresh = false;
bool   gNetCheck = false;
String gScanCache;
uint32_t gScanAt = 0;

// Serieterminalen kör samma handlers som webbservern. Under ett sådant
// kommando kommer kroppen från raden och svaret går ut över USB.
bool   gSerialReq = false;
String gSerialBody;

struct Route { const char *path; Portal::Side side; void (*handler)(); };
std::vector<Route> gRoutes;

CoreSettings &cfg() { return *LovGlodCore::settings(); }

// ── setup-sidan ─────────────────────────────────────────────────────────────
// Ritas i C++ och utan skript: inloggningsrutan som telefonen öppnar är enkel,
// och det finns inget internet att hämta typsnitt från.
const char SETUP_CSS[] PROGMEM = R"CSS(
:root{--g8:#0C2A1F;--g7:#124734;--gold:#FFD000;--edge:#B5B5B5;--mut:#484848}
*{box-sizing:border-box}body{margin:0;background:#F7F7F7;font:16px/1.5 -apple-system,BlinkMacSystemFont,"Segoe UI",Roboto,Arial,sans-serif}
.bar{background:var(--g8);color:#fff;height:50px;display:flex;align-items:center;gap:10px;padding:0 16px}
.bar i{width:7px;height:26px;background:var(--gold)}.bar b{font:700 22px "Arial Narrow",Impact,sans-serif;text-transform:uppercase}
.hero{background:var(--g7);color:#fff;padding:24px 16px}
.hero p{margin:0 0 6px;font-size:13px;font-weight:700;letter-spacing:.12em;text-transform:uppercase;color:var(--gold)}
h1{margin:0;font:700 40px/.95 "Arial Narrow",Impact,sans-serif;text-transform:uppercase}
main{max-width:520px;margin:0 auto;padding:20px 16px 40px}
.card{background:#fff;padding:20px;margin-bottom:16px}
label{display:block;margin:16px 0 6px;font-size:13px;font-weight:600;letter-spacing:.04em;text-transform:uppercase;color:var(--mut)}
label:first-child{margin-top:0}
input,select{width:100%;min-height:48px;padding:10px 12px;border:1px solid var(--edge);border-radius:0;font:16px inherit;background:#fff}
button{width:100%;min-height:48px;margin-top:20px;border:0;background:var(--g7);color:#fff;font:700 15px inherit;letter-spacing:.06em;text-transform:uppercase}
.check{display:flex;gap:12px;align-items:flex-start;text-transform:none;letter-spacing:0;font-size:15px;font-weight:400}
.check input{flex:none;width:22px;min-height:22px;height:22px;margin:0}
.note{font-size:14px;color:var(--mut)}
pre{white-space:pre-wrap;font-size:13px;margin:0}
)CSS";

String htmlEscape(const String &s) {
    String o;
    o.reserve(s.length() + 8);
    for (char c : s) {
        switch (c) {
            case '&':  o += F("&amp;");  break;
            case '<':  o += F("&lt;");   break;
            case '>':  o += F("&gt;");   break;
            case '"':  o += F("&quot;"); break;
            case '\'': o += F("&#39;");  break;
            default:   o += c;
        }
    }
    return o;
}

String page(const char *eyebrow, const char *title, const String &body) {
    String h = F("<!doctype html><html lang=sv><head><meta charset=utf-8>"
                 "<meta name=viewport content='width=device-width,initial-scale=1'><title>");
    h += product().title;
    h += F("</title><style>");
    h += FPSTR(SETUP_CSS);
    h += F("</style></head><body><div class=bar><i></i><b>");
    h += product().title;
    h += F("</b></div><div class=hero><p>");
    h += eyebrow;
    h += F("</p><h1>");
    h += title;
    h += F("</h1></div><main>");
    h += body;
    h += F("</main></body></html>");
    return h;
}

void sendPage(const String &html) { server.send(200, "text/html; charset=utf-8", html); }

String adminUrl() { return "http://" + String(product().hostname) + ".local"; }

// En sökning tar ~2 s och blockerar servern, så den sparas en stund.
String scanOptions() {
    if (gScanCache.length() && millis() - gScanAt < 30000) return gScanCache;
    const int n = WiFi.scanNetworks(/*async=*/false, /*hidden=*/false);
    String o = F("<option value=''>— välj nätverk —</option>");
    int saved = -1;                  // starkaste sändaren för det sparade nätet
    for (int i = 0; i < n; i++) {
        const String ssid = WiFi.SSID(i);
        if (!ssid.length()) continue;
        if (ssid == cfg().wifiSsid && (saved < 0 || WiFi.RSSI(i) > WiFi.RSSI(saved))) saved = i;
        if (i >= 20) continue;
        o += "<option value='" + htmlEscape(ssid) + "'>" + htmlEscape(ssid) + "  (" + String(WiFi.RSSI(i)) + " dBm)</option>";
    }
    if (saved >= 0) OfflineLog::noteScannedAp(WiFi.BSSID(saved), WiFi.channel(saved), WiFi.RSSI(saved));
    WiFi.scanDelete();
    gScanCache = o;
    gScanAt = millis();
    return o;
}

void handleSetup() {
    OfflineLog::notePortalOpened();
    const String title = product().title;
    String b = F("<form class=card method=post action=/save><label for=pick>Ditt WiFi</label><select id=pick name=pick>");
    b += scanOptions();
    b += F("</select><label for=ssid>…eller skriv namnet</label><input id=ssid name=ssid autocapitalize=none autocomplete=off>"
           "<label for=pass>Lösenord</label><input id=pass name=pass type=password autocomplete=current-password>");
    if (Telemetry::available()) {
        // Det dolda fältet skiljer "urkryssad" från ett formulär utan rutan.
        b += F("<input type=hidden name=telef value=1><label class=check><input type=checkbox name=tele value=1");
        if (cfg().statsExtended) b += F(" checked");
        b += "><span>Skicka utökad driftstatistik till den som byggt " + title +
             ": WiFi-signal, minne och inställningar. Inget om ditt nät eller hem.</span></label>";
    }
    b += "<button>Anslut</button><p class=note>" + title + " behöver 2,4 GHz-WiFi. När den är ansluten når du "
         "inställningarna på <b>" + adminUrl() + "</b>.</p></form>";
    if (OfflineLog::hasData()) b += "<div class=card><pre>" + htmlEscape(OfflineLog::summary()) + "</pre></div>";
    sendPage(page("Välkommen", "Anslut till WiFi", b));
}

void saveWifi(const String &ssid, const String &pass) {
    if (ssid != cfg().wifiSsid || pass != cfg().wifiPass) OfflineLog::noteWifiChanged();
    cfg().wifiSsid = ssid;
    cfg().wifiPass = pass;
    cfg().save();
    gSubmitted = true;
}

void handleSave() {
    String ssid = server.arg("ssid");
    ssid.trim();
    if (!ssid.length()) ssid = server.arg("pick");
    if (!ssid.length()) { handleSetup(); return; }
    if (server.hasArg("telef")) cfg().statsExtended = server.hasArg("tele");
    saveWifi(ssid, server.arg("pass"));
    sendPage(page("Ansluter", "Nu kör vi",
                  "<div class=card><p>" + String(product().title) + " ansluter till <b>" + htmlEscape(ssid) +
                  "</b>. Gå tillbaka till ditt vanliga WiFi och öppna <b>" + adminUrl() + "</b>.</p>"
                  "<p class=note>Går det inte startar setup-nätet igen om en stund.</p></div>"));
}

// ── filer ───────────────────────────────────────────────────────────────────
bool serveFrom(const WebAsset *assets, size_t count, const String &url) {
    for (size_t i = 0; i < count; i++) {
        const WebAsset &a = assets[i];
        if (url != a.url) continue;
        server.sendHeader("ETag", a.etag);
        server.sendHeader("Cache-Control", "no-cache");
        if (server.header("If-None-Match") == a.etag) { server.send(304); return true; }
        server.sendHeader("Content-Encoding", "gzip");
        server.send_P(200, a.type, (PGM_P)a.gz, a.len);
        return true;
    }
    return false;
}
bool serveAsset(const String &url) {
    return serveFrom(gExt.assets, gExt.assetCount, url) || serveFrom(ADMIN_ASSETS, ADMIN_ASSET_COUNT, url);
}

// ── API ─────────────────────────────────────────────────────────────────────
void reply(int code, const char *type, const String &body) {
    if (!gSerialReq) { server.send(code, type, body); return; }
    Serial.printf("@%d ", code);
    Serial.println(body);
}

void handleState() {
    const CoreSettings &s = cfg();
    JsonDocument doc;
    JsonObject d = doc.to<JsonObject>();
    d["title"]       = product().title;
    d["host"]        = String(product().hostname) + ".local";
    d["fw"]          = product().version;
    d["name"]        = s.name;
    d["ssid"]        = WiFi.SSID();
    d["ip"]          = WiFi.localIP().toString();
    d["rssi"]        = WiFi.RSSI();
    d["uptime"]      = millis() / 1000;
    d["heap"]        = ESP.getFreeHeap();
    d["time"]        = (uint32_t)time(nullptr);
    d["timeSynced"]  = status.timeSynced;
    d["state"]       = status.state;
    d["push"]        = status.pushMode;
    d["resetReason"] = status.resetReason;
    d["boots"]       = s.bootCount;
    d["badBoots"]    = s.abnormalBoots;

    JsonObject match = d["match"].to<JsonObject>();
    JsonObject set   = d["settings"].to<JsonObject>();
    set["name"]       = s.name;
    set["goalDelayS"] = s.goalDelayS;
    set["otaSource"]  = s.otaSource;
    set["otaBeta"]    = s.otaBeta;
    set["debugPush"]  = s.debugPush;
    set["statsLevel"] = !s.statsBasic ? 0 : s.statsExtended ? 2 : 1;
    d["goalDelayMax"] = GOAL_DELAY_MAX_S;

    JsonObject o = d["ota"].to<JsonObject>();
    o["result"]    = Updater::lastResult();
    o["checkedAt"] = (uint32_t)Updater::checkedAt();
    o["nextInMin"] = Updater::msUntilCheck() / 60000;
    o["onTrial"]   = status.otaOnTrial;

    JsonObject t = d["stats"].to<JsonObject>();
    t["available"] = Telemetry::available();
    t["code"]      = Telemetry::supportCode(s.deviceId);
    t["result"]    = Telemetry::statusText();

    JsonObject sh = d["shl"].to<JsonObject>();
    sh["sse"]        = status.sseLive;
    sh["frames"]     = Shl::sseFrames();
    sh["reconnects"] = Shl::sseReconnects();
    sh["httpErrors"] = Shl::httpErrors();
    sh["error"]      = Shl::lastError();

    if (gExt.state) gExt.state(d, match, set);
    Portal::sendJson(doc);
}

void handleSettings() {
    JsonDocument b;
    if (!Portal::readBody(b)) return;
    CoreSettings &s = cfg();
    if (b["name"].is<const char *>()) {
        s.name = b["name"].as<const char *>();
        s.name.trim();
        // 32 byte, som servern; klipp inte mitt i ett å, ä eller ö.
        size_t end = min<size_t>(s.name.length(), 32);
        while (end < s.name.length() && end && ((uint8_t)s.name[end] & 0xC0) == 0x80) end--;
        s.name = s.name.substring(0, end);
    }
    if (b["goalDelayS"].is<int>()) s.goalDelayS = constrain(b["goalDelayS"].as<int>(), 0, GOAL_DELAY_MAX_S);
    if (b["otaSource"].is<const char *>()) {
        String src = b["otaSource"].as<const char *>();
        src.trim();
        if (src != s.otaSource) {                // ny källa får börja om
            s.otaSource = src;
            s.clearOtaFailures();
            Updater::scheduleCheckIn(5000);
        }
    }
    if (b["otaBeta"].is<bool>() && b["otaBeta"].as<bool>() != s.otaBeta) {
        s.otaBeta = b["otaBeta"];
        Updater::scheduleCheckIn(5000);          // titta i den nya kanalen direkt
    }
    if (b["statsLevel"].is<int>()) {
        const int level = constrain(b["statsLevel"].as<int>(), 0, 2);
        s.statsBasic    = level >= 1;
        s.statsExtended = level >= 2;
    }
    if (b["debugPush"].is<bool>()) {
        const bool on = b["debugPush"];
        if (!on && s.debugPush) {                // tillbaka till SHL på en gång
            s.debugPush = false;
            if (gExt.push) {
                JsonDocument end;
                end["end"] = true;
                gExt.push(end.as<JsonObjectConst>());
            }
            gRefresh = true;
        }
        s.debugPush = on;
    }
    if (gExt.settings) gExt.settings(b.as<JsonObjectConst>());
    s.save();
    if (gExt.settingsSaved) gExt.settingsSaved();
    Portal::sendOk("Sparat");
}

// Testläget är porten: är det av finns adressen inte.
void handlePush() {
    if (!cfg().debugPush || !gExt.push) { Portal::sendErr(404, "Testläget är av"); return; }
    JsonDocument b;
    if (!Portal::readBody(b)) return;
    gExt.push(b.as<JsonObjectConst>());
    Portal::sendOk();
}

void handleRefresh()   { gRefresh = true; Portal::sendOk("Hämtar matchdata"); }
void handleOtaCheck()  { Updater::requestCheck(); Portal::sendOk("Söker efter uppdatering"); }
void handleNetCheck()  { gNetCheck = true; Portal::sendOk("Testar nätet, det tar upp till en halv minut"); }
// En hel rapport nu, vad inställningen än säger: ägaren har bett om hjälp.
void handleStatsSend() { Telemetry::requestSend(/*full=*/true); Portal::sendOk("Skickar status till support"); }
void handleRestart()   { Portal::sendOk("Startar om"); delay(300); ESP.restart(); }
void handleForget() {
    cfg().clearWifi();
    Portal::sendOk("WiFi glömt, startar om");
    delay(300);
    ESP.restart();
}

void handleDebug() {
    const CoreSettings &s = cfg();
    const auto orDash = [](const String &v) { return v.length() ? v : String("—"); };
    String t = String(product().title) + " " + product().version + "\n";
    t += "Upptid " + String(millis() / 1000) + " s · heap " + String(ESP.getFreeHeap()) + " (min " + String(ESP.getMinFreeHeap()) + ")\n";
    t += "Omstart: " + status.resetReason + " · start nr " + String(s.bootCount) + " · onormala i rad " + String(s.abnormalBoots) + "\n";
    if (gExt.debug) gExt.debug(t);
    t += "\nSHL: " + Shl::apiBaseUrl() + " · live " + Shl::liveBaseUrl() + "\n";
    t += String("Live-ström ") + (status.sseLive ? "ansluten" : "nere") + " · ramar " + String(Shl::sseFrames()) +
         " · återanslutningar " + String(Shl::sseReconnects()) + " · HTTP-fel " + String(Shl::httpErrors()) + "\n";
    t += "Senaste fel: " + orDash(Shl::lastError()) + "\n";
    t += "Senaste ram: " + orDash(Shl::lastRawFrame()) + "\n";
    t += "\nUppdatering: " + orDash(s.otaSource) + (s.otaBeta ? " (beta)" : "") + " · " + orDash(Updater::lastResult()) + "\n";
    if (s.otaBadCount) t += "Misslyckad version: " + s.otaBadVersion + " (" + String(s.otaBadCount) + " försök)\n";
    t += "\n" + (NetCheck::report().length() ? NetCheck::report() : String("Nätverkstestet har inte körts.\n"));
    t += "\n" + OfflineLog::summary() + "\n";
    if (Telemetry::available()) {
        t += "\nDriftstatistik: " + Telemetry::statusText() + "\n";
        if (Telemetry::lastTrace().length()) t += "Senaste försöket: " + Telemetry::lastTrace() + "\n";
        if (Telemetry::lastCrash().length()) t += "Senaste kraschen: " + Telemetry::lastCrash() + "\n";
        t += "Nästa rapport, tecken för tecken:\n" + Telemetry::preview() + "\n";
    }
    reply(200, "text/plain; charset=utf-8", t);
}

// Bara över USB: setup-sidans jobb för en enhet ingen kan nå över WiFi.
void serialWifi() {
    JsonDocument b;
    if (!Portal::readBody(b)) return;
    String ssid = b["ssid"] | "";
    ssid.trim();
    if (!ssid.length()) { Portal::sendErr(400, "ssid saknas"); return; }
    saveWifi(ssid, b["pass"] | "");
    Portal::sendOk("Ansluter");
}

// En sida på en annan webbplats ska inte kunna styra enheten genom besökarens
// webbläsare. Host måste vara vår egen (stoppar DNS-rebinding), och en POST
// måste komma från vår egen sida.
bool requestAllowed() {
    const std::string host = server.hostHeader().c_str();
    bool ok = gApMode || RequestGuard::hostAllowed(host, WiFi.localIP().toString().c_str(), product().hostname);
    if (ok && server.method() != HTTP_GET && server.method() != HTTP_HEAD)
        ok = RequestGuard::sameOrigin(host, server.header("Origin").c_str(), server.header("Referer").c_str());
    if (!ok) {
        LovGlodCore::log().printf("[portal] Avvisad: %s, Host %s\n", server.uri().c_str(), host.c_str());
        server.send(403, "text/plain", "403");
    }
    return ok;
}

bool onThisSide(Portal::Side side) {
    return side == Portal::Side::Both || (side == Portal::Side::Setup) == gApMode;
}

void registerRoutes() {
    if (gRoutesRegistered) return;
    gRoutesRegistered = true;
    static const char *hdrs[] = {"If-None-Match", "Origin", "Referer"};
    server.collectHeaders(hdrs, 3);

    using Portal::Side;
    // Systemens "finns internet?"-adresser. Setup-sidan som svar är det som får
    // inloggningsrutan att dyka upp.
    for (const char *probe : {"/hotspot-detect.html", "/library/test/success.html", "/generate_204", "/gen_204",
                              "/ncsi.txt", "/connecttest.txt", "/redirect", "/canonical.html"})
        Portal::on(probe, false, Side::Setup, handleSetup);
    Portal::on("/save",           true,  Side::Setup,   handleSave);
    Portal::on("/api/state",      false, Side::Station, handleState);
    Portal::on("/api/debug",      false, Side::Station, handleDebug);
    Portal::on("/api/settings",   true,  Side::Station, handleSettings);
    Portal::on("/api/push",       true,  Side::Station, handlePush);
    Portal::on("/api/refresh",    true,  Side::Station, handleRefresh);
    Portal::on("/api/ota/check",  true,  Side::Station, handleOtaCheck);
    Portal::on("/api/netcheck",   true,  Side::Station, handleNetCheck);
    Portal::on("/api/stats/send", true,  Side::Station, handleStatsSend);
    Portal::on("/api/restart",    true,  Side::Station, handleRestart);
    Portal::on("/api/forget",     true,  Side::Station, handleForget);
    if (gExt.routes) gExt.routes();

    server.onNotFound([] {
        if (!requestAllowed()) return;
        if (gApMode) {
            if (server.uri() == "/") { handleSetup(); return; }
            server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/", true);
            server.send(302, "text/plain", "");
            return;
        }
        if (server.method() != HTTP_GET || !serveAsset(server.uri())) server.send(404, "text/plain", "404");
    });
}

}  // namespace

namespace Portal {

void begin(const Extension &ext) { gExt = ext; }

void on(const char *path, bool post, Side side, void (*handler)()) {
    if (!strncmp(path, "/api/", 5)) gRoutes.push_back({path, side, handler});
    server.on(path, post ? HTTP_POST : HTTP_GET, [side, handler] {
        if (!requestAllowed()) return;
        if (!onThisSide(side)) { server.send(404, "text/plain", "404"); return; }
        handler();
    });
}

bool readBody(JsonDocument &doc) {
    if (!deserializeJson(doc, gSerialReq ? gSerialBody : server.arg("plain"))) return true;
    sendErr(400, "Trasig JSON");
    return false;
}
void sendJson(JsonDocument &doc, int code) {
    String out;
    serializeJson(doc, out);
    reply(code, "application/json", out);
}
void sendOk(const char *msg) {
    JsonDocument d;
    d["ok"] = true;
    if (msg) d["msg"] = msg;
    sendJson(d);
}
void sendErr(int code, const String &msg) { reply(code, "text/plain; charset=utf-8", msg); }

void startAccessPoint() {
    stop();
    gApMode = true;
    gSubmitted = false;
    WiFi.mode(WIFI_AP_STA);          // STA också, så att setup-sidan kan söka efter nät
    uint8_t mac[6];
    esp_wifi_get_mac(WIFI_IF_AP, mac);
    char ssid[40];
    snprintf(ssid, sizeof(ssid), "%s-%02X%02X", product().apPrefix, mac[4], mac[5]);
    const IPAddress ip(192, 168, 4, 1);
    WiFi.softAPConfig(ip, ip, IPAddress(255, 255, 255, 0));
    WiFi.softAP(ssid);               // öppet nät, enklast för inloggningsrutan
    dns.setErrorReplyCode(DNSReplyCode::NoError);
    dns.start(53, "*", WiFi.softAPIP());
    registerRoutes();
    server.begin();
    gRunning = true;
    LovGlodCore::log().printf("[portal] setup-nät %s, http://%s/\n", ssid, WiFi.softAPIP().toString().c_str());
}

void startStationServer() {
    stop();
    gApMode = false;
    registerRoutes();
    server.begin();
    gRunning = true;
    LovGlodCore::log().printf("[portal] adminsida: http://%s/ och %s\n", WiFi.localIP().toString().c_str(), adminUrl().c_str());
}

void stop() {
    if (!gRunning) return;
    server.stop();
    dns.stop();
    gRunning = false;
}

void loop() {
    if (!gRunning) return;
    if (gApMode) dns.processNextRequest();
    server.handleClient();
    if (gNetCheck) { gNetCheck = false; NetCheck::run(); }
}

void serialLoop() {
    static String line;
    while (Serial.available()) {
        const char c = Serial.read();
        if (c == '\r') continue;
        if (c != '\n') { if (line.length() < 1024) line += c; continue; }
        line.trim();
        if (!line.startsWith("/api/")) { line = ""; continue; }
        const int sp = line.indexOf(' ');
        const String path = sp < 0 ? line : line.substring(0, sp);
        gSerialBody = sp < 0 ? String("{}") : line.substring(sp + 1);
        line = "";
        registerRoutes();
        gSerialReq = true;
        void (*handler)() = path == "/api/wifi" ? serialWifi : nullptr;
        for (const Route &r : gRoutes) if (path == r.path) handler = r.handler;
        if (handler) handler(); else sendErr(404, "404");
        gSerialReq = false;
    }
}

bool isAccessPoint()        { return gApMode; }
bool credentialsSubmitted() { return gSubmitted; }
bool refreshRequested()     { return gRefresh; }
void clearRefresh()         { gRefresh = false; }

}  // namespace Portal
