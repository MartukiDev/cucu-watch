#include <unity.h>

#include <ArduinoJson.h>

#include <cstdlib>
#include <cstring>
#include <fstream>

#include "alarms.h"
#include "countdown.h"
#include "knob.h"
#include "lists.h"
#include "melody.h"
#include "lcd_text.h"
#include "night.h"
#include "pages.h"
#include "pomodoro.h"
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

static Reminder reminder(const char* id, const char* date, int hour, int minute, Repeat repeat = Repeat::Once) {
  Reminder r;
  r.id = id;
  parseDate(date, r.date);
  r.hour = hour;
  r.minute = minute;
  r.repeat = repeat;
  r.weekdays = 127;
  return r;
}

void test_shared_reminder_cases() {
  std::ifstream file("../shared/reminder-cases.json");
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, file));
  TEST_ASSERT_GREATER_THAN(10, doc["occurs"].size());
  for (JsonObject c : doc["occurs"].as<JsonArray>()) {
    Reminder r = reminder("x", c["date"], 9, 0);
    TEST_ASSERT_TRUE(parseRepeat(c["repeat"], r.repeat));
    r.weekdays = c["weekdays"] | 0;
    Date on;
    TEST_ASSERT_TRUE(parseDate(c["on"], on));
    TEST_ASSERT_EQUAL_MESSAGE(c["expected"].as<bool>(), occursOn(r, on), c["name"].as<const char*>());
  }
}

void test_wall_clock() {
  at(0);  // fija la zona horaria
  TEST_ASSERT_EQUAL(1798290000, wallClockToUtc({2026, 12, 26}, 10, 0));  // verano, -03
  TEST_ASSERT_EQUAL(1782482400, wallClockToUtc({2026, 6, 26}, 10, 0));   // invierno, -04
  TEST_ASSERT_EQUAL(1775356200, wallClockToUtc({2026, 4, 4}, 23, 30));   // se repite: la primera
  TEST_ASSERT_EQUAL(1788669000, wallClockToUtc({2026, 9, 6}, 0, 30));    // no existe: 01:30
}

void test_alarm_lifecycle() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 9, 0)});
  TEST_ASSERT_FALSE(a.update(nine - 1, 0));
  TEST_ASSERT_EQUAL(1, a.secondsToNext(nine - 1, 50));
  TEST_ASSERT_TRUE(a.update(nine, 1000));
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Ringing);
  a.update(nine + 29, 30999);
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Ringing);
  a.update(nine + 30, 31000);
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Visible);
  a.update(nine + 89, 90999);
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Visible);
  TEST_ASSERT_FALSE(a.update(nine + 90, 91000));  // termina y no vuelve a sonar
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Idle);
  TEST_ASSERT_EQUAL(50, a.secondsToNext(nine + 90, 50));
}

void test_alarm_silenced_and_deleted() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 9, 0)});
  a.update(nine, 0);
  a.silence(5000);
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Visible);
  a.update(nine + 64, 64999);
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Visible);
  a.update(nine + 65, 65000);
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Idle);
  Alarms b;
  b.setReminders({reminder("b", "2026-12-26", 9, 0)});
  b.update(nine, 0);
  b.setReminders({});
  TEST_ASSERT_TRUE(b.state() == Alarms::State::Idle);
}

void test_simultaneous_alarms() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 9, 0), reminder("b", "2026-12-01", 9, 0, Repeat::Daily)});
  TEST_ASSERT_TRUE(a.update(nine, 0));
  EQ("a", a.current().id);
  TEST_ASSERT_FALSE(a.update(nine + 10, 10000));
  TEST_ASSERT_TRUE(a.update(nine + 30, 30000));  // la segunda suena al terminar la primera
  EQ("b", a.current().id);
  TEST_ASSERT_FALSE(a.update(nine + 60, 60000));
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Visible);
}

void test_alarm_after_power_cut() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms late;
  late.setReminders({reminder("a", "2026-12-26", 9, 0)});
  TEST_ASSERT_TRUE(late.update(nine + 300, 0));
  Alarms tooLate;
  tooLate.setReminders({reminder("a", "2026-12-26", 9, 0)});
  TEST_ASSERT_FALSE(tooLate.update(nine + 301, 0));
  Alarms rebooted;  // sonó antes del corte
  rebooted.setReminders({reminder("a", "2026-12-26", 9, 0)});
  rebooted.restoreFired(late.fired());
  TEST_ASSERT_FALSE(rebooted.update(nine + 100, 0));
}

void test_edited_reminder() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Reminder r = reminder("a", "2026-12-01", 9, 0, Repeat::Daily);
  r.since = nine + 60;  // creada a las 09:01 para las 09:00: desde mañana
  Alarms a;
  a.setReminders({r});
  TEST_ASSERT_FALSE(a.update(nine + 61, 0));
  TEST_ASSERT_TRUE(a.update(nine + 86400, 0));
  r.since = nine - 1;  // creada un segundo antes, llega tres segundos tarde
  Alarms b;
  b.setReminders({r});
  TEST_ASSERT_TRUE(b.update(nine + 3, 0));
}

void test_alarm_midnight_and_dst() {
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 23, 59)});
  TEST_ASSERT_TRUE(a.update(wallClockToUtc({2026, 12, 27}, 0, 2), 0));  // cruza la medianoche
  Alarms b;
  b.setReminders({reminder("b", "2026-01-01", 23, 30, Repeat::Daily)});
  const time_t first = wallClockToUtc({2026, 4, 4}, 23, 30);
  int rings = 0;
  for (int s = -60; s < 7200; s += 5) rings += b.update(first + s, (s + 60) * 1000);
  TEST_ASSERT_EQUAL(1, rings);  // la hora repetida no la hace sonar dos veces
  Alarms c;
  c.setReminders({reminder("c", "2026-01-01", 0, 30, Repeat::Daily)});
  rings = 0;
  for (int s = 0; s < 7200; s += 5) rings += c.update(1788667200 + s, s * 1000);
  TEST_ASSERT_EQUAL(1, rings);  // la hora que no existe no la pierde
}

void test_reminder_storage() {
  std::vector<Reminder> many;
  for (int i = 0; i < 50; ++i) {
    Reminder r = reminder("a0000000-0000-0000-0000-000000000001", "2026-12-26", 23, 59, Repeat::Weekly);
    r.text = std::string(60, 'x');
    r.weekdays = 31;
    r.since = 4000000000u;
    if (i % 2) r.melody = 0xdeadbeef;
    many.push_back(r);
  }
  const std::string bytes = serialize(many, 70000);
  TEST_ASSERT_LESS_THAN(6000, bytes.size());
  std::vector<Reminder> loaded;
  uint32_t version = 0;
  TEST_ASSERT_TRUE(deserialize(bytes, loaded, version));
  TEST_ASSERT_EQUAL(70000, version);
  TEST_ASSERT_EQUAL(50, loaded.size());
  EQ(many[49].text.c_str(), loaded[49].text);
  TEST_ASSERT_EQUAL(4000000000u, loaded[49].since);
  TEST_ASSERT_EQUAL_UINT32(0xdeadbeef, loaded[49].melody);
  TEST_ASSERT_EQUAL(0, loaded[48].melody);
  TEST_ASSERT_EQUAL(2026, loaded[49].date.year);
  TEST_ASSERT_FALSE(deserialize(bytes.substr(0, 100), loaded, version));
  TEST_ASSERT_FALSE(deserialize("", loaded, version));
}

static int minutesOf(const char* time) { return atoi(time) * 60 + atoi(time + 3); }

void test_shared_night_cases() {
  std::ifstream file("../shared/night-cases.json");
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, file));
  TEST_ASSERT_GREATER_THAN(10, doc["cases"].size());
  const time_t now = 1798286400;
  for (JsonObject c : doc["cases"].as<JsonArray>()) {
    Settings s;
    s.nightStart = minutesOf(c["start"]);
    s.nightEnd = minutesOf(c["end"]);
    s.nightDisplayOff = c["off_at_night"];
    s.displayOn = c["on"];
    s.displayOnAt = c["on_ago"].is<int>() ? now - c["on_ago"].as<int>() * 60 : 0;
    const int minute = minutesOf(c["now"]);
    TEST_ASSERT_EQUAL_MESSAGE(c["night"].as<bool>(), isNight(s, minute), c["name"].as<const char*>());
    TEST_ASSERT_EQUAL_MESSAGE(c["dark"].as<bool>(), isDark(s, now, minute), c["name"].as<const char*>());
  }
}

void test_alarm_screen() {
  Frame f = alarmScreen(paginate(toLcd("Tomar agua")), 9, 5, 0);
  EQ("Recordatorio   09:05", f.row(0));
  EQ("Tomar agua          ", f.row(1));
  f = alarmScreen({}, 7, 0, 0);
  EQ("       07:00        ", f.row(2));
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

static int turnThrough(Quadrature& q, std::initializer_list<int> states) {
  int clicks = 0;
  for (int s : states) clicks += q.update(s & 2, s & 1);
  return clicks;
}

void test_quadrature() {
  Quadrature q;  // secuencias capturadas del encoder real
  TEST_ASSERT_EQUAL(1, turnThrough(q, {1, 0, 2, 3}));
  TEST_ASSERT_EQUAL(-1, turnThrough(q, {2, 0, 1, 3}));
  TEST_ASSERT_EQUAL(0, turnThrough(q, {1, 3, 1, 3}));                    // rebote sin girar
  TEST_ASSERT_EQUAL(1, turnThrough(q, {1, 3, 1, 0, 1, 0, 2, 3, 2, 3}));  // clic con rebotes
  TEST_ASSERT_EQUAL(0, turnThrough(q, {1, 0, 1, 3}));                    // se arrepintió a medio camino
  TEST_ASSERT_EQUAL(3, turnThrough(q, {1, 0, 2, 3, 1, 0, 2, 3, 1, 0, 2, 3}));
}

void test_snooze() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 9, 0)});
  TEST_ASSERT_EQUAL(0, a.snooze(nine));  // no hay nada sonando
  TEST_ASSERT_TRUE(a.update(nine, 0));
  TEST_ASSERT_EQUAL(nine + 300, a.snooze(nine + 12));
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Idle);
  TEST_ASSERT_FALSE(a.update(nine + 13, 13000));  // no vuelve a sonar de inmediato
  TEST_ASSERT_EQUAL(20, a.secondsToNext(nine + 280, 50));
  Alarms rebooted;  // un corte de luz no la pierde
  rebooted.setReminders({reminder("a", "2026-12-26", 9, 0)});
  rebooted.restoreFired(a.fired());
  rebooted.restoreSnoozed(a.snoozed());
  TEST_ASSERT_FALSE(rebooted.update(nine + 299, 0));
  TEST_ASSERT_TRUE(rebooted.update(nine + 301, 2000));
  TEST_ASSERT_EQUAL(nine + 300, rebooted.scheduledAt());
  TEST_ASSERT_EQUAL(0, rebooted.snoozedUntil("a"));
  TEST_ASSERT_EQUAL(nine + 600, rebooted.snooze(nine + 310));  // se puede posponer otra vez
  Alarms late;
  late.setReminders({reminder("a", "2026-12-26", 9, 0)});
  late.restoreFired(a.fired());
  late.restoreSnoozed(a.snoozed());
  TEST_ASSERT_FALSE(late.update(nine + 601, 0));  // muy tarde
  TEST_ASSERT_EQUAL(0, late.snoozed().size());
  a.setReminders({});  // la borraron
  TEST_ASSERT_FALSE(a.update(nine + 300, 300000));
}

void test_pomodoro() {
  using Event = Pomodoro::Event;
  Pomodoro p;
  TEST_ASSERT_TRUE(p.update(0) == Event::None);
  const uint32_t t = 4294967000u;  // millis() da la vuelta en medio
  p.start(25, 5, t);
  EQ("Trabajo 25:00", p.summary());
  p.update(t + 60000);
  EQ("       24:00        ", p.screen("Pausar").row(1));
  p.togglePause(t + 60000);
  TEST_ASSERT_TRUE(p.update(t + 9000000) == Event::None);
  EQ("En pausa 24:00", p.summary());
  p.togglePause(t + 9000000);
  uint32_t now = t + 9000000;
  TEST_ASSERT_TRUE(p.update(now += 24 * 60000) == Event::StartRest);
  EQ("Descanso         1/4", p.screen("Pausar").row(0));
  TEST_ASSERT_TRUE(p.update(now += 150000) == Event::None);
  EQ("\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF\xFF..........", p.screen("Pausar").row(2));
  TEST_ASSERT_TRUE(p.update(now += 150000) == Event::StartWork);
  for (int i = 0; i < 2; ++i) {
    TEST_ASSERT_TRUE(p.update(now += 25 * 60000) == Event::StartRest);
    TEST_ASSERT_TRUE(p.update(now += 5 * 60000) == Event::StartWork);
  }
  TEST_ASSERT_TRUE(p.update(now += 25 * 60000) == Event::Finished);
  TEST_ASSERT_FALSE(p.active());
}

void test_clicks() {
  ClickCounter c;
  TEST_ASSERT_EQUAL(0, c.take(1000));
  c.press(1000);
  TEST_ASSERT_EQUAL(0, c.take(1499));
  TEST_ASSERT_EQUAL(1, c.take(1500));
  TEST_ASSERT_FALSE(c.pending());
  c.press(5000);
  c.press(5300);
  TEST_ASSERT_EQUAL(0, c.take(5600));
  c.press(5650);
  TEST_ASSERT_EQUAL(3, c.take(5650));  // la tercera no espera
  TEST_ASSERT_EQUAL(0, c.take(9000));
}

void test_rotation_step() {
  Rotation r;
  r.restart(0);
  r.step(1, 0, true, 6000);
  TEST_ASSERT_TRUE(r.current() == Screen::Weather);
  r.step(1, 0, true, 6000);
  TEST_ASSERT_TRUE(r.current() == Screen::Message);
  r.step(1, 0, true, 6000);
  TEST_ASSERT_TRUE(r.current() == Screen::Clock);
  r.step(-1, 0, true, 0);  // sin mensaje se salta
  TEST_ASSERT_TRUE(r.current() == Screen::Weather);
  r.restart(0);
  r.step(1, 0, false, 0);
  TEST_ASSERT_TRUE(r.current() == Screen::Clock);
}

void test_list_screen() {
  const std::vector<Row> rows = {{"Reloj", ""}, {"Mensajes", "2"}, {"Configuración", ""}, {"Salir", ""}};
  Frame f = listScreen("Menú", rows, 0);
  EQ("Men\x04             1/4", f.row(0));
  EQ("> Reloj             ", f.row(1));
  EQ("  Mensajes         2", f.row(2));
  f = listScreen("Menú", rows, 3);
  EQ("> Salir             ", f.row(3));
  EQ("  Mensajes         2", f.row(1));
  f = listScreen("x", {{std::string(30, 'a'), "S\u00ed"}}, 0);
  EQ("> aaaaaaaaaaaaaaa S\x02", f.row(1));  // el valor nunca se tapa
}

void test_toggle_alarm() {
  const time_t now = wallClockToUtc({2026, 12, 26}, 10, 0);
  Reminder r = reminder("a", "2026-12-26", 9, 0);  // ya sonó hoy
  TEST_ASSERT_FALSE(isOn(r, now));
  EQ("09:00 26/12", alarmRow(r, now).label);
  r = toggled(r, now);
  EQ("2026-12-27", formatDate(r.date));
  EQ("09:00 Mañana", alarmRow(r, now).label);
  EQ("Sí", alarmRow(r, now).value);
  r = toggled(r, now);
  TEST_ASSERT_TRUE(r.paused);
  EQ("No", alarmRow(r, now).value);
  r = toggled(r, now);  // aún no pasa: conserva la fecha
  EQ("2026-12-27", formatDate(r.date));
  Reminder weekly = reminder("b", "2026-12-01", 7, 30, Repeat::Weekly);
  weekly.weekdays = 31;
  EQ("07:30 LMXJV--", alarmRow(weekly, now).label);
  weekly.text = toLcd("Tomar té");
  EQ("> 07:30 Tomar t\x01  S\x02", listScreen("x", {alarmRow(weekly, now)}, 0).row(1));
}

void test_paused_alarm() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Reminder r = reminder("a", "2026-12-01", 9, 0, Repeat::Daily);
  Alarms a;
  a.setReminders({r});
  TEST_ASSERT_TRUE(a.update(nine, 0));
  r.paused = true;
  a.setReminders({r});  // la pausaron mientras sonaba
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Idle);
  TEST_ASSERT_FALSE(a.update(nine + 86400, 0));
  TEST_ASSERT_EQUAL(60, a.secondsToNext(nine - 30, 60));
  std::vector<Reminder> loaded;
  uint32_t version = 0;
  TEST_ASSERT_TRUE(deserialize(serialize({r}, 1), loaded, version));
  TEST_ASSERT_TRUE(loaded[0].paused && loaded[0].repeat == Repeat::Daily);
}

void test_alarm_editor() {
  TimeEditor e;
  e.start("Nueva alarma", 7, 0, true);
  EQ("      [07]: 00      ", e.screen().row(1));
  e.turn(-8, false);
  TEST_ASSERT_EQUAL(23, e.hour());
  TEST_ASSERT_FALSE(e.next());
  e.turn(-1, false);
  TEST_ASSERT_EQUAL(59, e.minute());
  e.turn(1, true);
  TEST_ASSERT_EQUAL(0, e.minute());
  e.turn(3, false);
  e.turn(1, true);
  TEST_ASSERT_EQUAL(5, e.minute());
  e.turn(2, false);
  e.turn(-1, true);
  TEST_ASSERT_EQUAL(5, e.minute());
  EQ("       23 :[05]     ", e.screen().row(1));
  TEST_ASSERT_FALSE(e.next());
  EQ("     [Una vez]      ", e.screen().row(2));
  e.turn(1, false);
  TEST_ASSERT_TRUE(e.daily());
  EQ("Presiona: guardar   ", e.screen().row(3));
  TEST_ASSERT_TRUE(e.next());
  e.start("Noche desde", 23, 0, false);  // sin repetición termina en los minutos
  TEST_ASSERT_FALSE(e.next());
  EQ("Presiona: guardar   ", e.screen().row(3));
  EQ("                    ", e.screen().row(2));
  TEST_ASSERT_TRUE(e.next());
}

void test_next_date() {
  bool tomorrow = false;
  const time_t evening = wallClockToUtc({2026, 12, 31}, 22, 30);
  EQ("2026-12-31", formatDate(nextDateFor(evening, 22, 31, tomorrow)));
  TEST_ASSERT_FALSE(tomorrow);
  EQ("2027-01-01", formatDate(nextDateFor(evening, 22, 30, tomorrow)));  // este minuto ya empezó
  TEST_ASSERT_TRUE(tomorrow);
  EQ("2026-09-06", formatDate(nextDateFor(wallClockToUtc({2026, 9, 5}, 23, 50), 7, 0, tomorrow)));  // cambio de hora
}

void test_dismissed_alarm() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 9, 0)});
  TEST_ASSERT_TRUE(a.update(nine, 0));
  a.silence(1000);
  a.dismiss();
  TEST_ASSERT_TRUE(a.state() == Alarms::State::Idle);
  TEST_ASSERT_FALSE(a.update(nine + 2, 2000));  // no vuelve a sonar
}

// Entre su segundo exacto y el update() que la hace sonar, no puede parecer que falta mucho:
// la tarea de red empezaría una espera larga y avisaría tarde a la web.
void test_seconds_to_next_when_due() {
  const time_t nine = wallClockToUtc({2026, 12, 26}, 9, 0);
  Alarms a;
  a.setReminders({reminder("a", "2026-12-26", 9, 0)});
  TEST_ASSERT_EQUAL(1, a.secondsToNext(nine - 1, 60));
  TEST_ASSERT_EQUAL(0, a.secondsToNext(nine, 60));
  TEST_ASSERT_EQUAL(0, a.secondsToNext(nine + 1, 60));
  TEST_ASSERT_TRUE(a.update(nine + 1, 0));
  TEST_ASSERT_EQUAL(60, a.secondsToNext(nine + 1, 60));  // ya sonó
  const time_t again = a.snooze(nine + 2);
  TEST_ASSERT_EQUAL(0, a.secondsToNext(again, 60));
}

void test_unread_and_silent() {
  const Pages pages = paginate(std::string(100, 'x'));
  EQ("Mensaje nuevo \x07  1/2", messageScreen(pages, 0, true).row(0));
  EQ("Mensajes sin sonido ", clockScreen(at(1798286400), true, "Mensajes sin sonido").row(1));
}

void test_rotation_countdowns() {
  Rotation r;
  r.restart(0);
  TEST_ASSERT_TRUE(r.update(12000, false, 0, 2) == Screen::Countdown);
  TEST_ASSERT_EQUAL(0, r.countdown());
  TEST_ASSERT_TRUE(r.update(18000, false, 0, 2) == Screen::Countdown);
  TEST_ASSERT_EQUAL(1, r.countdown());
  TEST_ASSERT_TRUE(r.update(18001, false, 0, 1) == Screen::Clock);  // la borraron mientras se veía
  r.step(-1, 0, true, 6000, 3);
  TEST_ASSERT_EQUAL(2, r.countdown());
  r.step(1, 0, true, 6000, 3);
  TEST_ASSERT_TRUE(r.current() == Screen::Clock);
}

static std::string trimmed(const std::string& row) {
  const size_t first = row.find_first_not_of(' ');
  return first == std::string::npos ? "" : row.substr(first, row.find_last_not_of(' ') - first + 1);
}

void test_shared_countdown_cases() {
  std::ifstream file("../shared/countdown-cases.json");
  JsonDocument doc;
  TEST_ASSERT_FALSE(deserializeJson(doc, file));
  TEST_ASSERT_GREATER_THAN(5, doc["cases"].size());
  for (JsonObject c : doc["cases"].as<JsonArray>()) {
    const char* name = c["name"];
    Date today;
    Countdown countdown;
    countdown.name = toLcd(c["title"].as<std::string>());
    TEST_ASSERT_TRUE(parseDate(c["today"], today) && parseDate(c["date"], countdown.date));
    const bool active = c["rows"].is<JsonArray>();
    TEST_ASSERT_EQUAL_MESSAGE(active, upcoming({countdown}, today).size() == 1, name);
    if (!active) continue;
    const Frame frame = countdownScreen(countdown, today);
    for (int i = 0; i < 4; ++i)
      TEST_ASSERT_EQUAL_STRING_MESSAGE(c["rows"][i].as<const char*>(), visible(trimmed(frame.row(i))).c_str(), name);
  }
}

void test_countdown_storage() {
  const std::vector<Countdown> saved = {{toLcd("Año nuevo ♥"), {2026, 12, 31}, 540}, {"2 viajes", {2027, 1, 10}}};
  const std::vector<Countdown> read = parseCountdowns(serialize(saved));
  TEST_ASSERT_EQUAL(2, read.size());
  EQ(saved[0].name.c_str(), read[0].name);
  EQ("2 viajes", read[1].name);
  TEST_ASSERT_EQUAL(540, read[0].alertMinute);
  TEST_ASSERT_EQUAL(-1, read[1].alertMinute);
  TEST_ASSERT_EQUAL(14, daysBetween({2026, 12, 27}, read[1].date));
  TEST_ASSERT_EQUAL(0, parseCountdowns("basura\n2026-12-31\n2026-12-31Viaje\n").size());
  const Date day = {2026, 12, 31};
  TEST_ASSERT_FALSE(shouldAlert(read[0], day, 539));
  TEST_ASSERT_TRUE(shouldAlert(read[0], day, 540));
  TEST_ASSERT_TRUE(shouldAlert(read[0], day, 544));
  TEST_ASSERT_FALSE(shouldAlert(read[0], day, 545));
  TEST_ASSERT_FALSE(shouldAlert(read[0], {2026, 12, 30}, 540));
  TEST_ASSERT_FALSE(shouldAlert(read[1], {2027, 1, 10}, 540));
  EQ("Respondido \x07        ", messageScreen(paginate("hola"), 0, false, true).row(0));
}

void test_melodies() {
  const std::vector<Note> notes = parseNotes("880,500,0,100");
  TEST_ASSERT_EQUAL(2, notes.size());
  TEST_ASSERT_EQUAL(880, notes[0].hz);
  TEST_ASSERT_EQUAL(100, notes[1].ms);
  for (const char* bad : {"", "880", "880,", "880,x", "880;500", "880,500,", "-1,500", "880,0", "880,99999"})
    TEST_ASSERT_EQUAL_MESSAGE(0, parseNotes(bad).size(), bad);
  const std::string id = "deadbeef-0000-4000-8000-000000000000";
  TEST_ASSERT_EQUAL_UINT32(0xdeadbeef, melodyKey(id));
  TEST_ASSERT_EQUAL(0, melodyKey(""));
  const std::vector<Melody> read = parseMelodies("basura\n" + serialize({{id, toLcd("Año | feliz"), notes}}));
  TEST_ASSERT_EQUAL(1, read.size());
  EQ(id.c_str(), read[0].id);
  EQ(toLcd("Año | feliz").c_str(), read[0].name);
  TEST_ASSERT_EQUAL(500, read[0].notes[0].ms);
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
  RUN_TEST(test_shared_reminder_cases);
  RUN_TEST(test_wall_clock);
  RUN_TEST(test_alarm_lifecycle);
  RUN_TEST(test_alarm_silenced_and_deleted);
  RUN_TEST(test_simultaneous_alarms);
  RUN_TEST(test_alarm_after_power_cut);
  RUN_TEST(test_edited_reminder);
  RUN_TEST(test_alarm_midnight_and_dst);
  RUN_TEST(test_reminder_storage);
  RUN_TEST(test_alarm_screen);
  RUN_TEST(test_shared_night_cases);
  RUN_TEST(test_quadrature);
  RUN_TEST(test_snooze);
  RUN_TEST(test_pomodoro);
  RUN_TEST(test_clicks);
  RUN_TEST(test_rotation_step);
  RUN_TEST(test_list_screen);
  RUN_TEST(test_toggle_alarm);
  RUN_TEST(test_paused_alarm);
  RUN_TEST(test_alarm_editor);
  RUN_TEST(test_next_date);
  RUN_TEST(test_dismissed_alarm);
  RUN_TEST(test_seconds_to_next_when_due);
  RUN_TEST(test_unread_and_silent);
  RUN_TEST(test_rotation_countdowns);
  RUN_TEST(test_shared_countdown_cases);
  RUN_TEST(test_countdown_storage);
  RUN_TEST(test_melodies);
  RUN_TEST(test_wifi_first_boot);
  RUN_TEST(test_wifi_slow_router);
  RUN_TEST(test_wifi_drop_and_portal_use);
  RUN_TEST(test_wifi_portal_has_a_limit);
  return UNITY_END();
}
