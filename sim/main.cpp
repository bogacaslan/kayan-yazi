// Gerçek firmware'i (kayan_yazi.ino) bilgisayarda çalıştırır.
// Sanal MAX7219 zinciri, CLK/DIN/CS pinlerine gönderilen veriyi çözer.
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <poll.h>
#include <signal.h>
#include <sys/socket.h>
#include <unistd.h>
#include <atomic>
#include "../kayan_yazi/kayan_yazi.ino"
#include "sim_page.h"

static char **gArgv;
static int gPort = 18080;
static std::atomic<uint32_t> buttonUntil{0};

// ---------- MAX7219 zinciri ----------

static std::mutex chipLock;
static uint8_t chips[MODULES][16]; // [0] zincirin sonundaki, yani en soldaki modül
static uint8_t shiftReg[MODULES * 2];
static int csLevel = 1;

void pinMode(int, int) {}

int digitalRead(int pin) { return !(pin == PIN_BUTTON && millis() < buttonUntil); }

void digitalWrite(int pin, int value) {
  if (pin != PIN_CS) return;
  if (!csLevel && value) { // yükselen kenarda her çip kendi 16 bitini alır
    std::lock_guard<std::mutex> g(chipLock);
    for (int m = 0; m < MODULES; m++) chips[m][shiftReg[m * 2] & 0x0F] = shiftReg[m * 2 + 1];
  }
  csLevel = value;
}

void shiftOut(int dataPin, int clockPin, int, uint8_t value) {
  if (dataPin != PIN_DIN || clockPin != PIN_CLK) return;
  memmove(shiftReg, shiftReg + 1, sizeof shiftReg - 1);
  shiftReg[sizeof shiftReg - 1] = value;
}

static std::string frameJson() {
  std::lock_guard<std::mutex> g(chipLock);
  std::string j = "{\"on\":" + std::to_string(chips[0][0x0C] & 1) +
                  ",\"intensity\":" + std::to_string(chips[0][0x0A] & 15) + ",\"rows\":[";
  char hex[3];
  for (int y = 0; y < 8; y++) {
    j += y ? ",\"" : "\"";
    for (int m = 0; m < MODULES; m++) {
      snprintf(hex, sizeof hex, "%02x", chips[m][y + 1]);
      j += hex;
    }
    j += "\"";
  }
  return j + "]}";
}

void EspShim::restart() {
  puts("[sim] yeniden başlatılıyor");
  fflush(stdout);
  execv(gArgv[0], gArgv);
  perror("execv");
  exit(1);
}

// ---------- HTTP ----------

static std::string urlDecode(const std::string &s) {
  std::string o;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      o += (char)strtol(s.substr(i + 1, 2).c_str(), nullptr, 16);
      i += 2;
    } else {
      o += s[i] == '+' ? ' ' : s[i];
    }
  }
  return o;
}

void WebServer::begin() {
  listener = socket(AF_INET, SOCK_STREAM, 0);
  fcntl(listener, F_SETFD, FD_CLOEXEC);
  int yes = 1;
  setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
  sockaddr_in a{};
  a.sin_family = AF_INET;
  a.sin_port = htons(gPort);
  a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  if (bind(listener, (sockaddr *)&a, sizeof a) || listen(listener, 16)) {
    perror("port açılamadı (PORT=... ile değiştirin)");
    exit(1);
  }
  on("/sim", HTTP_GET, [this] { send(200, "text/html; charset=utf-8", SIM_HTML); });
  on("/sim/frame", HTTP_GET, [this] { send(200, "application/json", frameJson()); });
  on("/sim/button", HTTP_GET, [this] {
    buttonUntil = millis() + 5500;
    send(200, "text/plain", "ok");
  });
  printf("[sim] http://localhost:%d/sim\n", gPort);
  fflush(stdout);
}

void WebServer::handleClient() {
  pollfd p{listener, POLLIN, 0};
  if (poll(&p, 1, 0) <= 0 || (client = accept(listener, nullptr, nullptr)) < 0) return;
  fcntl(client, F_SETFD, FD_CLOEXEC);
  timeval tv{0, 300000};
  setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
  std::string req;
  size_t end = std::string::npos, need = 0;
  char buf[4096];
  while (req.size() < 65536) {
    ssize_t n = recv(client, buf, sizeof buf, 0);
    if (n <= 0) break;
    req.append(buf, n);
    if (end == std::string::npos && (end = req.find("\r\n\r\n")) != std::string::npos) {
      std::string head = req.substr(0, end);
      for (char &c : head) c = tolower(c);
      size_t h = head.find("content-length:");
      need = end + 4 + (h == std::string::npos ? 0 : atol(head.c_str() + h + 15));
    }
    if (end != std::string::npos && req.size() >= need) break;
  }
  if (end != std::string::npos) {
    std::string target = req.substr(0, req.find(" HTTP/"));
    std::string params = req.substr(end + 4);
    args.clear();
    headers.clear();
    for (size_t i = 0; i < params.size();) {
      size_t amp = std::min(params.find('&', i), params.size());
      std::string kv = params.substr(i, amp - i);
      size_t eq = std::min(kv.find('='), kv.size());
      args[urlDecode(kv.substr(0, eq))] = urlDecode(eq < kv.size() ? kv.substr(eq + 1) : "");
      i = amp + 1;
    }
    auto r = routes.find(target);
    r != routes.end() ? r->second() : notFound();
  }
  close(client);
}

void WebServer::send(int code, const char *type, const String &body) {
  std::string out = "HTTP/1.1 " + std::to_string(code) + " X\r\nContent-Type: " + type +
                    "\r\nContent-Length: " + std::to_string(body.size()) +
                    "\r\nConnection: close\r\n" + headers + "\r\n" + body;
  for (size_t i = 0; i < out.size();) {
    ssize_t n = ::send(client, out.data() + i, out.size() - i, 0);
    if (n <= 0) break;
    i += n;
  }
}

int main(int, char **argv) {
  gArgv = argv;
  signal(SIGPIPE, SIG_IGN);
  if (const char *p = getenv("PORT")) gPort = atoi(p);
  setup();
  for (;;) loop();
}
