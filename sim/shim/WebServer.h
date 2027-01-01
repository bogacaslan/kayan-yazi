#pragma once
#include <functional>
#include <map>
#include "Arduino.h"

enum HTTPMethod { HTTP_GET, HTTP_POST };

class WebServer {
  std::map<std::string, std::function<void()>> routes;
  std::function<void()> notFound;
  std::map<std::string, String> args;
  std::string headers;
  int listener = -1, client = -1;
 public:
  explicit WebServer(int) {}
  void on(const char *path, HTTPMethod m, std::function<void()> fn) {
    routes[(m == HTTP_GET ? "GET " : "POST ") + std::string(path)] = fn;
  }
  void onNotFound(std::function<void()> fn) { notFound = fn; }
  void begin();
  void handleClient();
  bool hasArg(const String &n) { return args.count(n); }
  String arg(const String &n) { return hasArg(n) ? args[n] : String(); }
  void sendHeader(const String &k, const String &v) { headers += k + ": " + v + "\r\n"; }
  void send(int code, const char *type, const String &body);
  void send_P(int code, const char *type, const char *body) { send(code, type, body); }
};
