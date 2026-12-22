#include <unity.h>

#include <string>

#include "Config.h"

void setUp() {}
void tearDown() {}

// Same text as data/config.example.json.
static const char* kExample = R"({
  "wifi": { "ssid": "your-network", "password": "your-password" },
  "hostname": "fastclock",
  "dccex": { "host": "dccex-bench.local", "port": 2560 },
  "mode": "follow",
  "timezone": "PST8PDT,M3.2.0,M11.1.0",
  "lead": { "start_time": "06:00", "rates": [1, 2, 3, 4, 6, 8, 10, 12], "default_rate": 4 }
})";

static const std::string kMinimal = R"({"wifi":{"ssid":"n"},"dccex":{"host":"h"}})";

// Minimal config plus one extra top-level member, e.g. "\"mode\":\"lead\"".
static std::string withField(const std::string& member) {
  return R"({"wifi":{"ssid":"n"},"dccex":{"host":"h"},)" + member + "}";
}

static void assertError(const std::string& json, const char* error) {
  ConfigResult r = parseConfig(json);
  TEST_ASSERT_FALSE_MESSAGE(r.ok, json.c_str());
  TEST_ASSERT_EQUAL_STRING_MESSAGE(error, r.error.c_str(), json.c_str());
}

void test_example_parses() {
  ConfigResult r = parseConfig(kExample);
  TEST_ASSERT_TRUE(r.ok);
  TEST_ASSERT_EQUAL_STRING("your-network", r.config.ssid.c_str());
  TEST_ASSERT_EQUAL_STRING("your-password", r.config.password.c_str());
  TEST_ASSERT_EQUAL_STRING("dccex-bench.local", r.config.host.c_str());
  TEST_ASSERT_EQUAL_UINT16(2560, r.config.port);
  TEST_ASSERT_TRUE(r.config.mode == Mode::Follow);
  TEST_ASSERT_EQUAL_STRING("PST8PDT,M3.2.0,M11.1.0", r.config.timezone.c_str());
  TEST_ASSERT_EQUAL_INT(360, r.config.startMinute);
  TEST_ASSERT_EQUAL_size_t(8, r.config.rates.size());
  TEST_ASSERT_EQUAL_INT(4, r.config.defaultRate);
}

void test_defaults() {
  ConfigResult r = parseConfig(kMinimal);
  TEST_ASSERT_TRUE(r.ok);
  TEST_ASSERT_EQUAL_UINT16(2560, r.config.port);
  TEST_ASSERT_EQUAL_STRING("fastclock", r.config.hostname.c_str());
  TEST_ASSERT_EQUAL_STRING("UTC0", r.config.timezone.c_str());
  TEST_ASSERT_TRUE(r.config.mode == Mode::Follow);
  TEST_ASSERT_EQUAL_INT(360, r.config.startMinute);
  TEST_ASSERT_EQUAL_INT(4, r.config.defaultRate);
}

void test_lead_mode() {
  ConfigResult r = parseConfig(withField(R"("mode":"lead")"));
  TEST_ASSERT_TRUE(r.ok);
  TEST_ASSERT_TRUE(r.config.mode == Mode::Lead);
}

void test_default_rate_fallback() {
  ConfigResult r = parseConfig(withField(R"("lead":{"rates":[2,3]})"));
  TEST_ASSERT_TRUE(r.ok);
  TEST_ASSERT_EQUAL_INT(2, r.config.defaultRate);
}

void test_not_json() { assertError("{nope", "config is not valid JSON"); }

void test_missing_ssid() {
  assertError(R"({"wifi":{},"dccex":{"host":"h"}})", "wifi.ssid is missing");
}

void test_missing_host() {
  assertError(R"({"wifi":{"ssid":"n"}})", "dccex.host is missing");
}

void test_bad_mode() {
  assertError(withField(R"("mode":"boss")"), "mode must be \"follow\" or \"lead\"");
}

void test_bad_start() {
  assertError(withField(R"("lead":{"start_time":"25:00"})"), "lead.start_time must be HH:MM");
  assertError(withField(R"("lead":{"start_time":"6am"})"), "lead.start_time must be HH:MM");
}

void test_bad_rates() {
  const char* err = "lead.rates must be whole numbers from 1 to 127";
  assertError(withField(R"("lead":{"rates":[]})"), err);
  assertError(withField(R"("lead":{"rates":[0]})"), err);
  assertError(withField(R"("lead":{"rates":[128]})"), err);
  assertError(withField(R"("lead":{"rates":[1.5]})"), err);
  assertError(withField(R"("lead":{"rates":["4"]})"), err);
}

void test_default_not_in() {
  assertError(withField(R"("lead":{"rates":[1,2],"default_rate":4})"),
              "lead.default_rate must be one of lead.rates");
}

void test_port_type() {
  assertError(R"({"wifi":{"ssid":"n"},"dccex":{"host":"h","port":"2560"}})",
              "dccex.port must be a number from 1 to 65535");
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_example_parses);
  RUN_TEST(test_defaults);
  RUN_TEST(test_lead_mode);
  RUN_TEST(test_default_rate_fallback);
  RUN_TEST(test_not_json);
  RUN_TEST(test_missing_ssid);
  RUN_TEST(test_missing_host);
  RUN_TEST(test_bad_mode);
  RUN_TEST(test_bad_start);
  RUN_TEST(test_bad_rates);
  RUN_TEST(test_default_not_in);
  RUN_TEST(test_port_type);
  return UNITY_END();
}
