// Tolkningen av live-strömmens ramar: pio test -d ci/native
// Ramarna har samma form som i LövGlöds inspelningar (mock/recordings).
#include <unity.h>
#include <Arduino.h>
#include <ArduinoJson.h>
#include <WiFi.h>
#include <shl.h>


void setUp() { Shl::resetLive(); }
void tearDown() {}

static bool frame(const char *json, LiveScore &s) {
    JsonDocument d;
    TEST_ASSERT_FALSE(deserializeJson(d, json));
    return Shl::injectFrame(d.as<JsonVariantConst>(), s);
}

static void mal_far_tiden_fran_hallen() {
    LiveScore s;
    TEST_ASSERT_TRUE(frame(R"({"liveEvent":{"type":"goal","eventId":7,"period":2,"time":"10:30","homeGoals":1,"awayGoals":0,
        "realWorldTime":"2026-12-17T20:07:20.5","eventTeam":{"teamCode":"IFB"}}})", s));
    TEST_ASSERT_EQUAL(1, s.home);
    TEST_ASSERT_EQUAL(0, s.away);
    TEST_ASSERT_EQUAL_INT64(1797534440, Shl::goalUtc(1, 0));    // 19:07:20 UTC, vintertid
    TEST_ASSERT_EQUAL_INT64(0, Shl::goalUtc(2, 0));
    TEST_ASSERT_EQUAL(2, Shl::liveInfo().period);               // målet flyttar klockan
    TEST_ASSERT_EQUAL(630, Shl::liveInfo().elapsedS);
}

static void powerplaymal_avslutar_utvisningen() {
    LiveScore s;
    frame(R"({"liveEvent":{"type":"penalty","eventId":11,"period":1,"time":"05:00","variant":{"minorTime":"2"},
        "eventTeam":{"teamCode":"RBK"}}})", s);
    uint8_t n = 0;
    const Penalty *p = Shl::penalties(n);
    TEST_ASSERT_EQUAL(1, n);
    TEST_ASSERT_FALSE(p[0].us);
    TEST_ASSERT_EQUAL(0, p[0].doneMs);
    LiveEvent ev;
    TEST_ASSERT_TRUE(Shl::popEvent(ev));
    TEST_ASSERT_TRUE(ev.type == LiveEventType::Penalty);
    frame(R"({"liveEvent":{"type":"goal","eventId":12,"period":1,"time":"06:10","homeGoals":1,"awayGoals":0,
        "goalStatus":"PP1","eventTeam":{"teamCode":"IFB"}}})", s);
    p = Shl::penalties(n);
    TEST_ASSERT_TRUE(p[0].doneMs != 0);
}

static void klockan_gar_aldrig_bakat() {
    LiveScore s;
    frame(R"({"gameTime":{"period":3,"periodTime":"12:00"}})", s);
    frame(R"({"gameTime":{"period":3,"periodTime":"11:40"}})", s);
    frame(R"({"gameTime":{"period":2,"periodTime":"19:00"}})", s);
    TEST_ASSERT_EQUAL(3, Shl::liveInfo().period);
    TEST_ASSERT_EQUAL(720, Shl::liveInfo().elapsedS);
}

static void tv_vantan_drar_av_shl() {
    const time_t now = time(nullptr);
    TEST_ASSERT_UINT32_WITHIN(1000, 10000, Shl::tvWaitMs(now - 25, 35));
    TEST_ASSERT_EQUAL(0, Shl::tvWaitMs(now - 48, 35));          // SHL redan efter tv:n
    TEST_ASSERT_EQUAL(35000, Shl::tvWaitMs(0, 35));             // okänt: hela väntan
    TEST_ASSERT_EQUAL(35000, Shl::tvWaitMs(now - 5000, 35));    // orimligt: hela väntan
    TEST_ASSERT_EQUAL(0, Shl::tvWaitMs(0, 0));                  // avslaget
}

int main() {
    setenv("TZ", "CET-1CEST,M3.5.0,M10.5.0/3", 1);
    tzset();
    UNITY_BEGIN();
    RUN_TEST(mal_far_tiden_fran_hallen);
    RUN_TEST(powerplaymal_avslutar_utvisningen);
    RUN_TEST(klockan_gar_aldrig_bakat);
    RUN_TEST(tv_vantan_drar_av_shl);
    return UNITY_END();
}
