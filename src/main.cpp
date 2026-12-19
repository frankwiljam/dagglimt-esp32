#include <Arduino.h>
#include <WiFi.h>
#include <ESPmDNS.h>
#include <WiFiClientSecure.h>
#include <WebServer.h>
#include <HTTPClient.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <GxEPD2_3C.h>
#include <U8g2_for_Adafruit_GFX.h>
#include "roots.h"
#include "config.h"

using Panel = GxEPD2_420c_GDEY042Z98;
GxEPD2_3C<Panel, 300> screen(Panel(46, 4, 5, 6));
U8G2_FOR_ADAFRUIT_GFX font;
Preferences settings;
const auto smallFont = u8g2_font_helvB12_tf;
const auto normalFont = u8g2_font_helvB14_tf;
const auto largeFont = u8g2_font_helvB18_tf;
const auto priceFont = u8g2_font_helvB24_tf;
void label(int x, int y, String s, const uint8_t *f, int width = 390,
           int color = GxEPD_BLACK) {
  font.setFont(f);
  // U8g2_for_Adafruit_GFX resets transparency on each font change.
  font.setFontMode(1);
  font.setBackgroundColor(color == GxEPD_WHITE ? GxEPD_BLACK : GxEPD_WHITE);
  font.setForegroundColor(color);
  s.replace("\n", " ");
  s.replace("\r", " ");
  if (font.getUTF8Width(s.c_str()) > width) {
    while (s.length() && font.getUTF8Width(s.c_str()) > width - 16) {
      int i = s.length() - 1;
      while (i > 0 && (s[i] & 0xc0) == 0x80)
        --i;
      s.remove(i);
    }
    s += "...";
  }
  font.setCursor(x, y);
  font.print(s);
}
void show() {
  unsigned long began = millis();
  screen.display(false);
  Serial.printf("EPD refresh %lu ms\n", millis() - began);
  screen.hibernate();
}
void rest(int seconds) {
  WiFi.mode(WIFI_OFF);
  esp_sleep_enable_timer_wakeup(uint64_t(seconds) * 1000000ULL);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
  esp_deep_sleep_start();
}
void portal() {
  WiFi.mode(WIFI_AP);
  char key[16];
  snprintf(key, sizeof key, "%08X%04X", esp_random(), esp_random() & 65535);
  bool apOK = WiFi.softAP("Dagglimt-420", key);
  WebServer server(80);
  bool saved = false;
  server.on("/", HTTP_GET, [&]() {
    server.send(
        200, "text/html; charset=utf-8",
        R"HTML(<meta name="viewport" content="width=device-width,initial-scale=1"><style>body{font:18px system-ui;margin:2em}input,button{display:block;font:inherit;margin:8px 0 24px;padding:8px;max-width:95%}</style><h2>Dagglimt</h2><form method="post" action="/save">WiFi-namn (2,4 GHz)<input name="ssid" required maxlength="32">WiFi-lösenord<input type="password" name="pass" maxlength="64">Dagglimts adress<input name="host" placeholder="calendar.local:3001" required><button>Spara och anslut</button></form>)HTML");
  });
  server.on("/save", HTTP_POST, [&]() {
    String host = server.arg("host");
    if (!server.arg("ssid").length() || !host.length() || host.indexOf('/') >= 0) {
      server.send(400, "text/plain", "Ange WiFi och ett namn utan http://");
      return;
    }
    settings.putString("ssid", server.arg("ssid"));
    settings.putString("pass", server.arg("pass"));
    settings.putString("host", host);
    server.send(200, "text/plain; charset=utf-8",
                "Sparat. Skärmen startar om. Anslut mobilen till ditt vanliga WiFi igen.");
    saved = true;
  });
  server.begin();
  screen.fillScreen(GxEPD_WHITE);
  label(12, 34, "Dagglimt  /  WiFi", largeFont, 376, GxEPD_RED);
  label(12, 75, "1. Anslut mobilen till WiFi", normalFont);
  label(32, 107, "Dagglimt-420", largeFont);
  label(32, 136, String("Lösenord  ") + key, normalFont);
  label(12, 179, "2. Öppna i mobilens webbläsare", normalFont);
  label(32, 211, String("http://") + WiFi.softAPIP().toString(), largeFont);
  label(12, 252, "3. Fyll i hemnätet och spara", normalFont);
  label(12, 283, "Aktivt i 10 min. RESET för nytt försök.", smallFont);
  show();
  unsigned long start = millis();
  while (!saved && millis() - start < 600000) {
    server.handleClient();
    if (Serial.available()) {
      static char line[384];
      static size_t n = 0;
      int ch = Serial.read();
      if (ch == '\n') {
        StaticJsonDocument<512> cfg;
        if (n < sizeof(line) && !deserializeJson(cfg, line, n)) {
          const char *net = cfg["ssid"] | "";
          const char *pass = cfg["pass"] | "";
          if (cfg["setup"] == 420 && strlen(net) > 0 && strlen(net) <= 32 &&
              strlen(pass) >= 8 && strlen(pass) <= 64) {
            WiFi.mode(WIFI_AP_STA);
            WiFi.begin(net, pass);
            for (int i = 0; i < 80 && WiFi.status() != WL_CONNECTED; i++)
              delay(250);
            if (WiFi.status() == WL_CONNECTED && settings.putString("pass", pass) &&
                settings.putString("host", DEFAULT_SERVER) &&
                settings.putString("ssid", net)) {
              Serial.println("USB WiFi saved and connected");
              Serial.flush();
              server.stop();
              WiFi.softAPdisconnect(true);
              memset(line, 0, sizeof(line));
              return;
            }
            Serial.println("USB WiFi failed");
            WiFi.disconnect();
            WiFi.mode(WIFI_AP);
          }
        }
        memset(line, 0, sizeof(line));
        n = 0;
      } else if (ch >= 0 && n < sizeof(line))
        line[n++] = char(ch);
    }
    static unsigned long reported = 0;
    if (millis() - reported > 3000) {
      Serial.printf("USB420 Setup AP %s, PSRAM %u, clients %d\n", apOK ? "ready" : "failed",
                    ESP.getPsramSize(), WiFi.softAPgetStationNum());
      reported = millis();
    }
    delay(5);
  }
  delay(800);
  if (saved)
    ESP.restart();
  WiFi.mode(WIFI_OFF);
  esp_sleep_enable_ext0_wakeup(GPIO_NUM_0, 0);
  esp_deep_sleep_start();
}
bool requestJson(String url, JsonDocument &doc) {
  WiFiClient client;
  WiFiClientSecure tls;
  tls.setCACert(roots);
  HTTPClient http;
  http.useHTTP10(true);
  http.setTimeout(10000);
  if (!http.begin(url.startsWith("https:") ? static_cast<WiFiClient &>(tls) : client, url))
    return false;
  int status = http.GET();
  bool ok = status == 200 && !deserializeJson(doc, http.getStream());
  Serial.printf("HTTP %d, JSON %s\n", status, ok ? "OK" : "failed");
  http.end();
  return ok;
}
String stamp(time_t t, const char *pattern, bool utc = false) {
  struct tm tm;
  if (utc)
    gmtime_r(&t, &tm);
  else
    localtime_r(&t, &tm);
  char buf[42];
  strftime(buf, sizeof buf, pattern, &tm);
  return buf;
}
String decimal(float v, int n) {
  String s(v, n);
  s.replace(".", ",");
  return s;
}
String weather(int c) {
  if (c == 0)
    return "Klart";
  if (c == 1 || c == 2)
    return "Halvklart";
  if (c == 3)
    return "Molnigt";
  if (c == 45 || c == 48)
    return "Dimma";
  if ((c >= 71 && c <= 77) || c == 85 || c == 86)
    return "Snö";
  if (c >= 95)
    return "Åska";
  if (c >= 51 && c <= 82)
    return "Regn";
  return "–";
}
struct PSRam {
  void *allocate(size_t n) { return ps_malloc(n); }
  void deallocate(void *p) { free(p); }
  void *reallocate(void *p, size_t n) { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
};
using Doc = BasicJsonDocument<PSRam>;
void dashboard(time_t now) {
  Doc doc(160000);
  String host = settings.getString("host", DEFAULT_SERVER);
  int separator = host.indexOf(':');
  String name = separator < 0 ? host : host.substring(0, separator);
  if (name.endsWith(".local") && MDNS.begin("dagglimt-420")) {
    IPAddress ip = MDNS.queryHost(name.substring(0, name.length() - 6), 3500);
    if (ip != IPAddress(0, 0, 0, 0))
      host = ip.toString() + (separator < 0 ? String("") : host.substring(separator));
  }
  String today = stamp(now, "%Y-%m-%d");
  bool calendar =
      requestJson("http://" + host + "/api/events?days=14&birthdays=1&from=" + today, doc) &&
      doc.is<JsonArray>();
  screen.fillScreen(GxEPD_WHITE);
  screen.fillRect(0, 0, 400, 40, GxEPD_BLACK);
  label(10, 29, "Dagglimt", largeFont, 150, GxEPD_WHITE);
  const char *day[] = {"Söndag", "Måndag", "Tisdag", "Onsdag", "Torsdag", "Fredag", "Lördag"};
  label(181, 27, String(day[stamp(now, "%w").toInt()]) + stamp(now, " %d/%m   %H:%M"),
        normalFont, 212, GxEPD_WHITE);
  if (!calendar) {
    label(10, 90, "Kalendern svarar inte", normalFont);
    label(10, 123, "Kontrollera Dagglimts adress", smallFont);
  } else {
    struct tm nextDay;
    localtime_r(&now, &nextDay);
    nextDay.tm_hour = 12;
    ++nextDay.tm_mday;
    nextDay.tm_isdst = -1;
    String tomorrow = stamp(mktime(&nextDay), "%Y-%m-%d");
    int count = doc.size(), row = 0;
    if (!count)
      label(10, 100, "Inget planerat inom två veckor", normalFont, 378);
    for (JsonObject event : doc.as<JsonArray>()) {
      if (row == 3)
        break;
      int y = 66 + row * 53;
      String date = event["date"] | "";
      if (date.length() != 10)
        continue;
      bool birthday = event["category"] == "födelsedag";
      String when = date == today      ? String("Idag")
                    : date == tomorrow ? String("Imorgon")
                                       : date.substring(8, 10) + "/" + date.substring(5, 7);
      label(10, y, when, smallFont, 80, GxEPD_RED);
      String start = event["startTime"] | "";
      if (!start.length())
        start = event["start_time"] | "";
      if (birthday) {
        screen.drawRect(13, y + 12, 24, 11, GxEPD_BLACK);
        for (int x = 17; x <= 33; x += 8) {
          screen.fillRect(x, y + 7, 2, 5, GxEPD_BLACK);
          screen.fillCircle(x, y + 4, 1, GxEPD_RED);
        }
        screen.drawFastHLine(14, y + 16, 22, GxEPD_RED);
      } else
        label(10, y + 22, start.length() ? start.substring(0, 5) : "Heldag", smallFont, 80);
      String title = event["title"] | "Aktivitet";
      if (birthday && event["birthdayName"].is<const char *>())
        title = event["birthdayName"].as<String>();
      label(98, y, title, normalFont, 290);
      String detail = event["child"] | "";
      for (JsonVariant item : event["bringItems"].as<JsonArray>()) {
        if (detail.length())
          detail += " / ";
        detail += item.as<String>();
      }
      if (!detail.length())
        detail = event["location"] | "";
      if (!detail.length())
        detail = event["responsible"] | "";
      if (!detail.length())
        detail = event["details"] | "";
      if (birthday && event["age"].is<int>())
        detail = "Fyller " + String(event["age"].as<int>()) + " år";
      label(98, y + 22, detail, smallFont, count > 3 && row == 2 ? 229 : 290);
      if (count > 3 && row == 2)
        label(338, y + 22, "+" + String(count - 3), smallFont, 54);
      ++row;
    }
  }
  doc.clear();
  String price = "--", next = "--";
  time_t quarter = now - now % 900;
  String key = stamp(quarter, "%Y-%m-%dT%H:%M", true);
  String after = stamp(quarter + 900, "%Y-%m-%dT%H:%M", true);
  if (requestJson("https://api.porssisahko.net/v2/latest-prices.json", doc)) {
    for (JsonObject p : doc["prices"].as<JsonArray>()) {
      String date = p["startDate"] | "";
      if (!p["price"].is<float>())
        continue;
      if (date.startsWith(key))
        price = decimal(p["price"], 2);
      if (date.startsWith(after))
        next = decimal(p["price"], 2);
    }
  }
  screen.fillRect(0, 205, 400, 2, GxEPD_BLACK);
  screen.fillRect(209, 217, 2, 73, GxEPD_BLACK);
  label(10, 228, "EL  " + stamp(quarter, "%H:%M") + "   c/kWh", smallFont, 193);
  label(10, 264, price, priceFont, 190, GxEPD_RED);
  label(10, 288, stamp(quarter + 900, "%H:%M") + "    " + next, smallFont, 192);
  doc.clear();
  String temp = "--", sky = "Saknar data";
  if (requestJson("https://api.open-meteo.com/v1/forecast?latitude=" WEATHER_LATITUDE
                  "&longitude=" WEATHER_LONGITUDE "&current=temperature_2m,weather_code",
                  doc) &&
      doc["current"]["temperature_2m"].is<float>()) {
    temp = decimal(doc["current"]["temperature_2m"], 1) + " °C";
    sky = weather(doc["current"]["weather_code"] | -1);
  }
  label(226, 228, WEATHER_CITY, smallFont);
  label(226, 264, temp, priceFont, 166);
  label(226, 288, sky, smallFont, 164);
  show();
}
void setup() {
  Serial.begin(115200);
  pinMode(45, INPUT_PULLUP);
  SPI.begin(2, -1, 1, 46);
  screen.init(0, true, 2, false);
  screen.setRotation(0);
  font.begin(screen);
  settings.begin("dagglimt", false);
  WiFi.persistent(false);
  String ssid = settings.getString("ssid", "");
  if (!ssid.length() || digitalRead(45) == LOW)
    portal();
  WiFi.mode(WIFI_STA);
  if (WiFi.status() != WL_CONNECTED)
    WiFi.begin(settings.getString("ssid", "").c_str(),
               settings.getString("pass", "").c_str());
  for (int n = 0; n < 80 && WiFi.status() != WL_CONNECTED; ++n)
    delay(250);
  if (WiFi.status() == WL_CONNECTED) {
    configTzTime("EET-2EEST,M3.5.0/3,M10.5.0/4", "fi.pool.ntp.org", "time.google.com");
    struct tm tm;
    if (getLocalTime(&tm, 15000)) {
      dashboard(time(nullptr));
      delay(350);
      rest(901 - time(nullptr) % 900);
    }
  }
  screen.fillScreen(GxEPD_WHITE);
  label(10, 48, "Dagglimt", largeFont, 360, GxEPD_RED);
  label(10, 102,
        WiFi.status() == WL_CONNECTED ? "Tiden kunde inte hämtas" : "WiFi kunde inte ansluta",
        normalFont);
  label(10, 156, "Nytt försök om fem minuter.", normalFont);
  label(10, 210, "Byt WiFi eller adress genom att hålla", smallFont);
  label(10, 236, "USER intryckt när du trycker RESET.", smallFont);
  show();
  rest(300);
}
void loop() {}
