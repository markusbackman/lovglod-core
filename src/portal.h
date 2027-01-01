#pragma once
#include <Arduino.h>
#include <ArduinoJson.h>

// Setup-portalen för WiFi, adminsidan och dess JSON-API, lika för båda
// produkterna. Sidan ligger i web/. Det som är unikt för produkten kommer in
// via Extension: egna filer (minst /product.js), egna fält och egna adresser.

// Det sidan visar som bara produktens main.cpp vet.
struct StatusInfo {
    String state        = "Startar";
    String resetReason  = "okänd";
    bool   timeSynced   = false;    // utan klocka är matchläget tyst avstängt
    bool   otaOnTrial   = false;    // nyss installerad, inte kvitterad än
    bool   pushMode     = false;    // matchläget kommer från testläget
    bool   sseLive      = false;
};
extern StatusInfo status;

struct WebAsset {
    const char    *url;
    const char    *type;
    const uint8_t *gz;
    size_t         len;
    const char    *etag;            // med citattecken
};

namespace Portal {

enum class Side { Setup, Station, Both };   // i vilket läge en adress finns

// Alla krokar får vara nullptr.
struct Extension {
    const WebAsset *assets;
    size_t          assetCount;
    // Lägger till i GET /api/state. Fyll match med live, next, last och table
    // (formatet står i web/admin.js), settings med egna inställningar och
    // doc med allt annat som product.js behöver.
    void (*state)(JsonObject doc, JsonObject match, JsonObject settings);
    // Egna fält ur POST /api/settings. Sparas efteråt av biblioteket.
    void (*settings)(JsonObjectConst in);
    void (*settingsSaved)();
    // Ett matchläge från testläget: {"live":{…}} eller {"end":true}. Kommer
    // bara när testläget är på. Spela inte upp det här inne, köa det.
    void (*push)(JsonObjectConst in);
    // Egna rader överst på felsökningen.
    void (*debug)(String &out);
    void (*routes)();               // egna adresser, med on() nedan
};

void begin(const Extension &ext);   // före start..., efter LovGlodCore::begin()

void startAccessPoint();            // nät + DNS + setup-sida. Blockerar inte
void startStationServer();          // adminsidan och API:t
void stop();
void loop();
// Samma API över USB: "<adress> [json]" per rad, svaret är "@<status> <kropp>".
void serialLoop();
bool isAccessPoint();

// Det som tar tid görs i produktens loop, inte inne i ett anrop.
bool credentialsSubmitted();        // nya WiFi-uppgifter sparade
bool refreshRequested();            // "Hämta matchdata nu"
void clearRefresh();

// För produktens egna adresser. De når också fram över USB.
void on(const char *path, bool post, Side side, void (*handler)());
bool readBody(JsonDocument &doc);   // false = felet är redan besvarat
void sendJson(JsonDocument &doc, int code = 200);
void sendOk(const char *msg = nullptr);
void sendErr(int code, const String &msg);

}  // namespace Portal
