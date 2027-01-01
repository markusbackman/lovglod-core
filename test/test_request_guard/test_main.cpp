// Skyddet mot att främmande webbsidor styr enheten: pio test -e native
#include <unity.h>
#include <request_guard.h>

using RequestGuard::hostAllowed;
using RequestGuard::sameOrigin;

void setUp() {}
void tearDown() {}

static void egna_namn() {
    for (const char *name : {"lovglod", "hejaklack"}) {
        const std::string n = name;
        TEST_ASSERT_TRUE(hostAllowed("192.168.1.20", "192.168.1.20", n));
        TEST_ASSERT_TRUE(hostAllowed(n + ".local", "192.168.1.20", n));
        TEST_ASSERT_TRUE(hostAllowed(n + ".local:80", "192.168.1.20", n));
        TEST_ASSERT_TRUE(hostAllowed(n + ".fritz.box", "192.168.1.20", n));
    }
}

static void frammande_namn() {
    TEST_ASSERT_FALSE(hostAllowed("evil.example", "192.168.1.20", "hejaklack"));
    TEST_ASSERT_FALSE(hostAllowed("hejaklack.box", "192.168.1.20", "hejaklack"));
    TEST_ASSERT_FALSE(hostAllowed("lovglod.local", "192.168.1.20", "hejaklack"));
    TEST_ASSERT_FALSE(hostAllowed("", "192.168.1.20", "hejaklack"));
}

static void avsandare() {
    TEST_ASSERT_TRUE(sameOrigin("hejaklack.local", "http://hejaklack.local", ""));
    TEST_ASSERT_TRUE(sameOrigin("hejaklack.local", "", "http://hejaklack.local/x"));
    TEST_ASSERT_TRUE(sameOrigin("hejaklack.local", "", ""));        // curl, mockservern
    TEST_ASSERT_FALSE(sameOrigin("hejaklack.local", "https://evil.example", ""));
    TEST_ASSERT_FALSE(sameOrigin("hejaklack.local", "null", ""));
}

int main() {
    UNITY_BEGIN();
    RUN_TEST(egna_namn);
    RUN_TEST(frammande_namn);
    RUN_TEST(avsandare);
    return UNITY_END();
}
