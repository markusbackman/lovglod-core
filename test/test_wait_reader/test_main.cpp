// Ett svar som kommer i bitar ska läsas helt, med väntan emellan.
#include <unity.h>

#include <ArduinoJson.h>
#include <string>
#include <vector>
#include <wait_reader.h>

void setUp() {}
void tearDown() {}

// Beter sig som NetworkClientSecure på kärna 3: read() ger -1 när inget finns.
struct FakeClient {
    std::vector<std::string> parts;      // bitarna, med ett glapp före varje
    uint32_t gapMs = 300;
    bool     staysOpen = false;
    size_t   i = 0, pos = 0;
    uint32_t readyAt = 0;

    bool arrived() {
        gMillis++;                       // klockan går medan läsaren väntar
        if (i >= parts.size()) return false;
        if (!readyAt) readyAt = gMillis + gapMs;
        return gMillis >= readyAt;
    }
    int  available() { return arrived() ? (int)(parts[i].size() - pos) : 0; }
    bool connected() { return staysOpen || i < parts.size(); }
    int  read(uint8_t *out, size_t n) {
        if (!arrived()) return -1;
        const size_t k = std::min(n, parts[i].size() - pos);
        memcpy(out, parts[i].data() + pos, k);
        pos += k;
        if (pos == parts[i].size()) { i++; pos = 0; readyAt = 0; }
        return (int)k;
    }
};

static std::string bigJson() {
    return "{\"pad\":\"" + std::string(18000, 'x') + "\",\"tag_name\":\"v1.0.0\"}";
}

static DeserializationError parse(FakeClient &c, int size, JsonDocument &doc) {
    JsonDocument filter;
    filter["tag_name"] = true;
    WaitReader<FakeClient> r(c, size, 15000);
    return deserializeJson(doc, r, DeserializationOption::Filter(filter));
}

static void glapp_mellan_bitarna() {
    const std::string j = bigJson();
    FakeClient c;
    c.parts = {j.substr(0, 100), j.substr(100, 16284), j.substr(16384)};
    JsonDocument doc;
    TEST_ASSERT_TRUE(parse(c, (int)j.size(), doc) == DeserializationError::Ok);
    TEST_ASSERT_EQUAL_STRING("v1.0.0", doc["tag_name"].as<const char *>());
}

static void utan_langd_till_stangning() {
    const std::string j = bigJson();
    FakeClient c;
    c.parts = {j.substr(0, 16384), j.substr(16384)};
    JsonDocument doc;
    TEST_ASSERT_TRUE(parse(c, -1, doc) == DeserializationError::Ok);
}

static void avbruten_ger_fel_direkt() {
    FakeClient c;
    c.parts = {bigJson().substr(0, 5000)};
    JsonDocument doc;
    const uint32_t t0 = gMillis;
    TEST_ASSERT_TRUE(parse(c, 18030, doc) == DeserializationError::IncompleteInput);
    TEST_ASSERT_TRUE(gMillis - t0 < 5000);
}

static void tyst_server_ger_upp() {
    FakeClient c;
    c.parts = {bigJson().substr(0, 5000)};
    c.staysOpen = true;
    JsonDocument doc;
    const uint32_t t0 = gMillis;
    TEST_ASSERT_TRUE(parse(c, 18030, doc) == DeserializationError::IncompleteInput);
    TEST_ASSERT_TRUE(gMillis - t0 >= 15000);
}

static void laser_inte_forbi_slutet() {
    FakeClient c;
    c.parts = {"{}extra"};
    c.staysOpen = true;
    WaitReader<FakeClient> r(c, 2, 15000);
    char out[8];
    TEST_ASSERT_EQUAL(2, r.readBytes(out, sizeof(out)));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(glapp_mellan_bitarna);
    RUN_TEST(utan_langd_till_stangning);
    RUN_TEST(avbruten_ger_fel_direkt);
    RUN_TEST(tyst_server_ger_upp);
    RUN_TEST(laser_inte_forbi_slutet);
    return UNITY_END();
}
