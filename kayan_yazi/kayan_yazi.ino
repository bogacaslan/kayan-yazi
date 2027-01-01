// ESP32-C3 + 4'lü MAX7219 (32x8) WiFi kontrollü kayan yazı.
#include <Arduino.h>
#include <DNSServer.h>
#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>
#include "config.h"
#include "matrix.h"
#include "text.h"
#include "web_ui.h"

static const size_t MAX_TEXT_BYTES = 1500;
static const uint32_t CONNECT_TIMEOUT_MS = 20000;
static const uint32_t RETRY_INTERVAL_MS = 60000;
static const uint32_t SAVE_DELAY_MS = 2000;
static const int FOREVER = -1;

struct Settings {
  std::string text = "Merhaba Dünya!";
  uint8_t mode = MODE_LEFT;
  uint8_t speed = 30;     // piksel/saniye, 5-100
  uint8_t brightness = 2; // 0-15
  bool on = true;
  uint8_t rotation = 0; // modül içi dönüş, 90 derece adımlarla
  bool reversed = false;
};

enum NetState { NET_CONNECTING, NET_ONLINE, NET_PORTAL };

Preferences prefs;
WebServer server(80);
DNSServer dns;
Matrix matrix;

// settings, scroller ve noticePasses'ı ekran görevi de kullanır: stateLock ile erişin.
SemaphoreHandle_t stateLock;
Settings settings;
Scroller scroller;
int noticePasses = 0; // >0: bilgi yazısının kalan turu, FOREVER: süresiz

NetState net = NET_CONNECTING;
uint32_t netSince = 0;
bool retrying = false;
String wifiSsid, wifiPass, apName;
bool dirty = false;
uint32_t dirtySince = 0;
uint32_t restartAt = 0;

// ---------- Ekran ----------

// stateLock tutulurken çağrılmalı.
void loadUserText() {
  noticePasses = 0;
  scroller.strip = renderText(settings.text);
  scroller.mode = (Mode)settings.mode;
  scroller.reset();
}

void showNotice(const String &msg, int passes) {
  Serial.println(msg);
  xSemaphoreTake(stateLock, portMAX_DELAY);
  noticePasses = passes;
  scroller.strip = renderText(msg.c_str());
  scroller.mode = MODE_LEFT;
  scroller.reset();
  xSemaphoreGive(stateLock);
}

// Ayrı görev: web istekleri işlenirken yazı takılmasın.
void displayTask(void *) {
  uint8_t cols[WIDTH];
  TickType_t wake = xTaskGetTickCount();
  uint32_t lastConfig = 0;
  int lastBrightness = -1, lastOn = -1;
  for (;;) {
    xSemaphoreTake(stateLock, portMAX_DELAY);
    scroller.frame(cols);
    bool notice = noticePasses != 0;
    bool on = settings.on || notice;
    uint8_t brightness = settings.brightness, speed = settings.speed;
    uint8_t rotation = settings.rotation;
    bool reversed = settings.reversed;
    if (scroller.advance() && noticePasses > 0 && --noticePasses == 0) loadUserText();
    xSemaphoreGive(stateLock);

    if (brightness != lastBrightness || on != lastOn || millis() - lastConfig > 1000) {
      matrix.configure(brightness, on);
      lastBrightness = brightness;
      lastOn = on;
      lastConfig = millis();
    }
    matrix.show(cols, rotation, reversed);
    vTaskDelayUntil(&wake, pdMS_TO_TICKS(1000 / (notice ? 30 : speed)));
  }
}

// ---------- Kalıcı ayarlar ----------

void loadSettings() {
  prefs.begin("kayanyazi", false);
  if (prefs.isKey("text")) settings.text = prefs.getString("text").c_str();
  settings.mode = constrain(prefs.getUChar("mode", settings.mode), 0, 2);
  settings.speed = constrain(prefs.getUChar("speed", settings.speed), 5, 100);
  settings.brightness = constrain(prefs.getUChar("bright", settings.brightness), 0, 15);
  settings.on = prefs.getBool("on", settings.on);
  settings.rotation = prefs.getUChar("rot", settings.rotation) & 3;
  settings.reversed = prefs.getBool("rev", settings.reversed);
  if (prefs.isKey("ssid")) wifiSsid = prefs.getString("ssid");
  if (prefs.isKey("pass")) wifiPass = prefs.getString("pass");
}

void saveSettings() {
  dirty = false;
  // settings'i yalnızca loop görevi değiştirir, burada okumak için kilit gerekmez.
  prefs.putString("text", settings.text.c_str());
  prefs.putUChar("mode", settings.mode);
  prefs.putUChar("speed", settings.speed);
  prefs.putUChar("bright", settings.brightness);
  prefs.putBool("on", settings.on);
  prefs.putUChar("rot", settings.rotation);
  prefs.putBool("rev", settings.reversed);
}

// ---------- WiFi ----------

void startConnecting() {
  net = NET_CONNECTING;
  netSince = millis();
  WiFi.mode(WIFI_STA);
  WiFi.setHostname(HOST_NAME);
  WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
  WiFi.setTxPower(WIFI_TX_POWER);
}

void startPortal() {
  net = NET_PORTAL;
  netSince = millis();
  retrying = false;
  WiFi.disconnect();
  WiFi.mode(WIFI_AP_STA); // STA açık kalmalı: ağ taraması için gerekli
  WiFi.softAP(apName.c_str(), AP_PASSWORD);
  WiFi.setTxPower(WIFI_TX_POWER);
  dns.start(53, "*", WiFi.softAPIP());
  showNotice("WiFi: " + apName + "  Şifre: " AP_PASSWORD "  Adres: " + WiFi.softAPIP().toString(),
             wifiSsid.isEmpty() ? FOREVER : 1);
}

void goOnline() {
  if (net == NET_PORTAL) {
    dns.stop();
    WiFi.softAPdisconnect(true);
    WiFi.mode(WIFI_STA);
  }
  net = NET_ONLINE;
  netSince = millis();
  MDNS.end();
  if (MDNS.begin(HOST_NAME)) MDNS.addService("http", "tcp", 80);
  showNotice("http://" + WiFi.localIP().toString(), 2);
}

void updateNetwork() {
  bool connected = WiFi.status() == WL_CONNECTED;
  uint32_t elapsed = millis() - netSince;
  switch (net) {
    case NET_CONNECTING:
      if (connected) goOnline();
      else if (elapsed > CONNECT_TIMEOUT_MS) startPortal();
      break;
    case NET_ONLINE:
      if (connected) netSince = millis();
      else if (elapsed > 15000) startConnecting();
      break;
    case NET_PORTAL:
      dns.processNextRequest();
      if (connected) {
        goOnline();
      } else if (retrying && elapsed > CONNECT_TIMEOUT_MS) {
        WiFi.disconnect();
        retrying = false;
        netSince = millis();
      } else if (!retrying && !wifiSsid.isEmpty() && elapsed > RETRY_INTERVAL_MS &&
                 WiFi.softAPgetStationNum() == 0) {
        // Elektrik kesintisinde modem bizden geç açılır: ara ara yeniden dene.
        WiFi.begin(wifiSsid.c_str(), wifiPass.c_str());
        retrying = true;
        netSince = millis();
      }
      break;
  }
}

// ---------- HTTP ----------

void sendJson(int code, const std::string &body) {
  server.sendHeader("Cache-Control", "no-store");
  server.send(code, "application/json", body.c_str());
}

void sendError(const char *msg) {
  sendJson(400, "{\"error\":" + jsonString(msg) + "}");
}

void handleGetState() {
  std::string j = "{\"text\":" + jsonString(settings.text);
  j += ",\"mode\":" + std::to_string(settings.mode);
  j += ",\"speed\":" + std::to_string(settings.speed);
  j += ",\"brightness\":" + std::to_string(settings.brightness);
  j += ",\"on\":" + std::to_string(settings.on);
  j += ",\"rotation\":" + std::to_string(settings.rotation);
  j += ",\"reversed\":" + std::to_string(settings.reversed);
  j += ",\"online\":" + std::to_string(net == NET_ONLINE);
  j += ",\"ssid\":" + jsonString(wifiSsid.c_str());
  // Tarayıcıdaki önizleme için yazının piksel sütunları (hex).
  j += ",\"strip\":\"";
  char hex[3];
  for (uint8_t c : renderText(settings.text)) {
    snprintf(hex, sizeof hex, "%02x", c);
    j += hex;
  }
  sendJson(200, j + "\"}");
}

// Alan gönderilmediyse dokunmaz; sayı değilse veya aralık dışındaysa false döner.
bool readNumber(const char *name, int lo, int hi, int &value) {
  if (!server.hasArg(name)) return true;
  String s = server.arg(name);
  if (s.isEmpty() || s.length() > 3) return false;
  for (char c : s)
    if (!isDigit(c)) return false;
  value = s.toInt();
  return value >= lo && value <= hi;
}

void handlePostState() {
  int mode = settings.mode, speed = settings.speed, brightness = settings.brightness;
  int on = settings.on, rotation = settings.rotation, reversed = settings.reversed;
  if (!readNumber("mode", 0, 2, mode) || !readNumber("speed", 5, 100, speed) ||
      !readNumber("brightness", 0, 15, brightness) || !readNumber("on", 0, 1, on) ||
      !readNumber("rotation", 0, 3, rotation) || !readNumber("reversed", 0, 1, reversed))
    return sendError("Geçersiz değer");
  bool newText = server.hasArg("text");
  String text = server.arg("text");
  if (text.length() > MAX_TEXT_BYTES) return sendError("Yazı çok uzun");

  xSemaphoreTake(stateLock, portMAX_DELAY);
  bool reload = newText || mode != settings.mode;
  if (newText) settings.text = text.c_str();
  settings.mode = mode;
  settings.speed = speed;
  settings.brightness = brightness;
  settings.on = on;
  settings.rotation = rotation;
  settings.reversed = reversed;
  if (reload) loadUserText();
  xSemaphoreGive(stateLock);

  // Kaydırıcı hareketlerinde flash'ı yıpratmamak için gecikmeli kaydet.
  dirty = true;
  dirtySince = millis();
  handleGetState();
}

void handleScan() {
  int n = WiFi.scanComplete();
  if (n == WIFI_SCAN_RUNNING) return sendJson(202, "{\"scanning\":1}");
  if (n < 0) {
    WiFi.scanNetworks(true);
    return sendJson(202, "{\"scanning\":1}");
  }
  std::string j = "{\"networks\":[";
  for (int i = 0; i < n; i++) {
    if (i) j += ",";
    j += "{\"ssid\":" + jsonString(WiFi.SSID(i).c_str()) +
         ",\"rssi\":" + std::to_string(WiFi.RSSI(i)) + "}";
  }
  WiFi.scanDelete();
  sendJson(200, j + "]}");
}

void handleWifi() {
  String ssid = server.arg("ssid"), pass = server.arg("pass");
  if (ssid.isEmpty() || ssid.length() > 32) return sendError("Ağ adı 1-32 karakter olmalı");
  if (pass.length() && (pass.length() < 8 || pass.length() > 63))
    return sendError("WiFi şifresi 8-63 karakter olmalı");
  prefs.putString("ssid", ssid);
  prefs.putString("pass", pass);
  sendJson(200, "{\"ok\":1}");
  restartAt = millis() + 1000;
}

void handleNotFound() {
  if (net != NET_PORTAL) return server.send(404, "text/plain", "Bulunamadi");
  // Telefonun "ağa giriş yap" penceresini açtırır.
  server.sendHeader("Location", "http://" + WiFi.softAPIP().toString() + "/");
  server.send(302, "text/plain", "");
}

// ---------- Başlangıç ----------

void checkButton() {
  static uint32_t pressedAt = 0;
  if (digitalRead(PIN_BUTTON) == HIGH) {
    pressedAt = 0;
  } else if (!pressedAt) {
    pressedAt = millis() | 1;
  } else if (!restartAt && millis() - pressedAt > 5000) {
    prefs.remove("ssid");
    prefs.remove("pass");
    showNotice("WiFi silindi", 1);
    restartAt = millis() + 3000;
  }
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  stateLock = xSemaphoreCreateMutex();
  loadSettings();
  loadUserText();
  matrix.begin();
  xTaskCreate(displayTask, "display", 4096, nullptr, 2, nullptr);

  char suffix[5];
  snprintf(suffix, sizeof suffix, "%04X", (unsigned)(ESP.getEfuseMac() >> 32 & 0xFFFF));
  apName = String("KayanYazi-") + suffix;
  WiFi.persistent(false);
  if (wifiSsid.isEmpty()) startPortal();
  else startConnecting();

  server.on("/", HTTP_GET, [] { server.send_P(200, "text/html; charset=utf-8", INDEX_HTML); });
  server.on("/api/state", HTTP_GET, handleGetState);
  server.on("/api/state", HTTP_POST, handlePostState);
  server.on("/api/scan", HTTP_GET, handleScan);
  server.on("/api/wifi", HTTP_POST, handleWifi);
  server.onNotFound(handleNotFound);
  server.begin();
}

void loop() {
  server.handleClient();
  updateNetwork();
  checkButton();
  if (dirty && millis() - dirtySince > SAVE_DELAY_MS) saveSettings();
  if (restartAt && (int32_t)(millis() - restartAt) >= 0) {
    if (dirty) saveSettings();
    ESP.restart();
  }
  delay(2);
}
