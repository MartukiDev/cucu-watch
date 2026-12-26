#include <unity.h>

#include <ArduinoJson.h>

#include <cstdlib>
#include <cstring>
#include <fstream>

#include "lcd_text.h"
#include "pages.h"
#include "rotation.h"
#include "screens.h"
#include "wifi_policy.h"

using namespace cucu;
using Action = WifiPolicy::Action;

void setUp() {}
void tearDown() {}

#define EQ(expected, actual) TEST_ASSERT_EQUAL_STRING(expected, std::string(actual).c_str())

static tm at(time_t utc) {
  setenv("TZ", TIMEZONE, 1);
  tzset();
  tm local;
  localtime_r(&utc, &local);
  return local;
}

void test_text() {
  EQ("\x08\x01\x02\x03\x04 \xEE\xF5 \x05\x06\x07", toLcd("áéíóú ñü ¿¡♥"));
  EQ("ANO \xEE", toLcd("ÁNÓ Ñ"));
  EQ("te amo \x07", toLcd("te amo ❤️"));  // el selector de variación desaparece
  EQ("\x07\x07", toLcd("💕🩷"));
  EQ("hola ", toLcd("hola 👩‍👩‍👧🐱"));
  EQ("\"si\" - ...", toLcd("“si” — …"));
  EQ("a/b-c", toLcd("a\\b~c"));
  EQ("a\nb", toLcd("a\nb"));
}

void test_invalid_utf8() {
  EQ("a", toLcd("a\xC3"));
  EQ("ab", toLcd("a\xFF" "b"));
  EQ("ab", toLcd("a\xE2" "b"));
}

void test_codes_are_safe() {
  for (char c : toLcd("áéíóú¿¡♥")) {
    TEST_ASSERT_NOT_EQUAL('\0', c);
    TEST_ASSERT_NOT_EQUAL('\n', c);
  }
}

void test_frame_clips() {
  Frame f;
  f.put(0, 15, "123456789");
  f.put(9, 0, "x");
  f.center(1, "esta frase mide mas de veinte");
  EQ("               12345", f.row(0));
  EQ("esta frase mide mas ", f.row(1));
}

void test_clock() {
  const tm t = at(1798254000);  // 2026-12-26 03:00 UTC
  Frame f = clockScreen(t, true);
  EQ("       00:00        ", f.row(0));
  EQ("       S\x08" "bado       ", f.row(2));
  EQ("  26 de diciembre   ", f.row(3));
  TEST_ASSERT_EQUAL('x', clockScreen(t, false).cells[0][19]);
}

void test_chile_dst() {
  tm t = at(1775357999);  // 2026-04-05 02:59:59 UTC
  TEST_ASSERT_EQUAL(23, t.tm_hour);
  TEST_ASSERT_EQUAL(1, t.tm_isdst);
  t = at(1775358000);  // vuelve a las 23:00
  TEST_ASSERT_EQUAL(23, t.tm_hour);
  TEST_ASSERT_EQUAL(0, t.tm_min);
  TEST_ASSERT_EQUAL(0, t.tm_isdst);
  t = at(1788667199);  // 2026-09-06 03:59:59 UTC
  TEST_ASSERT_EQUAL(23, t.tm_hour);
  t = at(1788667200);  // salta de 00:00 a 01:00
  TEST_ASSERT_EQUAL(1, t.tm_hour);
  TEST_ASSERT_EQUAL(6, t.tm_mday);
}

void test_weather() {
  Weather w;
  strcpy(w.city, "Putaendo, Región de Valparaíso");
  w.code = 0; w.now = 17; w.min = 14; w.max = 25; w.rain = 2; w.valid = true; w.fetchedAt = 1000;
  Frame f = weatherScreen(w);
  EQ("Putaendo         17\xDF", f.row(0));
  EQ("Despejado           ", f.row(1));
  EQ("M\x02n 14\xDF  M\x08x 25\xDF    ", f.row(2));
  EQ("Lluvia 2%           ", f.row(3));
  strcpy(w.city, "San Pedro de Atacama");
  w.now = -10;
  EQ("San Pedro de A  -10\xDF", weatherScreen(w).row(0));
  TEST_ASSERT_TRUE(isFresh(w, 2000));
  TEST_ASSERT_FALSE(isFresh(w, 1000 + WEATHER_MAX_AGE_MS));
  w.fetchedAt = 0xFFFFFF00;  // millis() da la vuelta cada 49 días
  TEST_ASSERT_TRUE(isFresh(w, 500));
  for (int code = 0; code < 100; ++code)
    TEST_ASSERT_LESS_OR_EQUAL(LCD_COLS, toLcd(weatherLabel(code)).size());
}

void test_rotation() {
  Rotation r;
  TEST_ASSERT_TRUE(r.update(5000, true, 0) == Screen::Clock);
  TEST_ASSERT_TRUE(r.update(16999, true, 0) == Screen::Clock);
  TEST_ASSERT_TRUE(r.update(17000, true, 0) == Screen::Weather);
  TEST_ASSERT_TRUE(r.update(23000, true, 0) == Screen::Clock);
  TEST_ASSERT_TRUE(r.update(99000, false, 0) == Screen::Clock);
  TEST_ASSERT_TRUE(r.update(99001, true, 0) == Screen::Weather);
  TEST_ASSERT_TRUE(r.update(99002, false, 0) == Screen::Clock);  // el dato venció
  r.restart(0);
  TEST_ASSERT_TRUE(r.update(12000, true, 8000) == Screen::Weather);
  TEST_ASSERT_TRUE(r.update(18000, true, 8000) == Screen::Message);
  TEST_ASSERT_TRUE(r.update(25999, true, 8000) == Screen::Message);
  TEST_ASSERT_TRUE(r.update(26000, true, 8000) == Screen::Clock);
  TEST_ASSERT_TRUE(r.update(38000, false, 8000) == Screen::Message);  // sin clima
}

// Pasa los códigos del LCD de vuelta a UTF-8 para comparar con los casos.
static std::string visible(const std::string& encoded) {
  static const char* const glyphs[] = {"á", "é", "í", "ó", "ú", "¿", "¡", "♥"};
  std::string out;
  for (char c : encoded) {
    const uint8_t code = c;
    if (code == 0xEE) out += "ñ";
    else if (code == 0xF5) out += "ü";
    else if (code == 0xDF) out += "°";
    else if (code < 0x10) out += glyphs[code % 8];
    else out += c;
  }
  return out;
}

void test_shared_cases() {
  std::ifstream file("../shared/lcd-cases.json");
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, file));
  TEST_ASSERT_GREATER_THAN(10, doc["pages"].size());
  for (JsonObject c : doc["pages"].as<JsonArray>()) {
    std::string actual, expected;
    for (const auto& page : paginate(toLcd(c["text"].as<std::string>()))) {
      for (const auto& line : page) {
        TEST_ASSERT_LESS_OR_EQUAL(LCD_COLS, line.size());
        actual += visible(line) + "|";
      }
      actual += "#";
    }
    for (JsonArray page : c["pages"].as<JsonArray>()) {
      for (const char* line : page) expected += std::string(line) + "|";
      expected += "#";
    }
    TEST_ASSERT_EQUAL_STRING_MESSAGE(expected.c_str(), actual.c_str(), c["name"].as<const char*>());
  }
}

void test_message_screen() {
  const Pages one = paginate("hola");
  EQ("Mensaje \x07           ", messageScreen(one, 9000).row(0));
  EQ("hola                ", messageScreen(one, 9000).row(1));
  TEST_ASSERT_EQUAL(6000, messageRotationMs(one));
  TEST_ASSERT_EQUAL(0, messageRotationMs({}));
  const Pages two = paginate("a\nb\nc\nd");
  EQ("Mensaje \x07        1/2", messageScreen(two, 3999).row(0));
  EQ("d                   ", messageScreen(two, 4000).row(1));
  EQ("                    ", messageScreen(two, 4000).row(2));
  EQ("a                   ", messageScreen(two, 8000).row(1));
  TEST_ASSERT_EQUAL(8000, messageRotationMs(two));
}

void test_wifi_first_boot() {
  WifiPolicy p;
  p.begin(0, false);
  TEST_ASSERT_TRUE(p.update(1, false, false) == Action::OpenPortal);
  TEST_ASSERT_TRUE(p.update(10 * WifiPolicy::PORTAL_MS, false, false) == Action::None);  // no expira sin red
  p.credentialsSaved(100);
  TEST_ASSERT_TRUE(p.update(100, false, false) == Action::Connect);
  TEST_ASSERT_TRUE(p.update(101, false, false) == Action::None);
  TEST_ASSERT_TRUE(p.update(100 + WifiPolicy::NEW_NETWORK_GRACE_MS, false, false) == Action::OpenPortal);
}

void test_wifi_slow_router() {
  WifiPolicy p;
  p.begin(0, true);
  int attempts = 0, portals = 0, closes = 0;
  for (uint32_t t = 0; t < 2 * WifiPolicy::BOOT_GRACE_MS + WifiPolicy::PORTAL_MS - 1000; t += 1000) {
    const Action a = p.update(t, false, false);
    attempts += a == Action::Connect;
    portals += a == Action::OpenPortal;
    closes += a == Action::ClosePortal;
  }
  TEST_ASSERT_EQUAL(1, portals);
  TEST_ASSERT_EQUAL(1, closes);
  TEST_ASSERT_GREATER_THAN(15, attempts);  // reintenta antes y después del portal
}

void test_wifi_drop_and_portal_use() {
  WifiPolicy p;
  p.begin(0, true);
  p.update(1000, true, false);
  TEST_ASSERT_TRUE(p.update(2000, false, false) == Action::Connect);
  TEST_ASSERT_TRUE(p.update(1000 + WifiPolicy::BOOT_GRACE_MS, false, false) == Action::Connect);  // aún sin portal
  uint32_t t = 1000 + WifiPolicy::DROP_GRACE_MS;
  TEST_ASSERT_TRUE(p.update(t, false, false) == Action::OpenPortal);
  TEST_ASSERT_TRUE(p.update(t + WifiPolicy::PORTAL_MS, false, true) == Action::None);  // alguien lo usa
  TEST_ASSERT_TRUE(p.update(t + 2 * WifiPolicy::PORTAL_MS, false, false) == Action::ClosePortal);
}

void test_wifi_portal_has_a_limit() {
  WifiPolicy p;
  p.begin(0, true);
  uint32_t t = WifiPolicy::BOOT_GRACE_MS;
  TEST_ASSERT_TRUE(p.update(t, false, false) == Action::OpenPortal);
  uint32_t closedAt = 0;
  for (uint32_t dt = 1000; dt <= 2 * WifiPolicy::PORTAL_MAX_MS && !closedAt; dt += 1000)
    if (p.update(t + dt, false, true) == Action::ClosePortal) closedAt = dt;
  TEST_ASSERT_EQUAL(WifiPolicy::PORTAL_MAX_MS, closedAt);
}

int main() {
  UNITY_BEGIN();
  RUN_TEST(test_text);
  RUN_TEST(test_invalid_utf8);
  RUN_TEST(test_codes_are_safe);
  RUN_TEST(test_frame_clips);
  RUN_TEST(test_clock);
  RUN_TEST(test_chile_dst);
  RUN_TEST(test_weather);
  RUN_TEST(test_rotation);
  RUN_TEST(test_shared_cases);
  RUN_TEST(test_message_screen);
  RUN_TEST(test_wifi_first_boot);
  RUN_TEST(test_wifi_slow_router);
  RUN_TEST(test_wifi_drop_and_portal_use);
  RUN_TEST(test_wifi_portal_has_a_limit);
  return UNITY_END();
}
