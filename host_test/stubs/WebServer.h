#pragma once
#include "Arduino.h"
#include <functional>
enum { HTTP_GET, HTTP_POST };
enum { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };
struct HTTPUpload { int status; uint8_t* buf; size_t currentSize; };
struct WebServer {
  WebServer(int) {}
  HTTPUpload u;
  HTTPUpload& upload() { return u; }
  String arg(const char*) { return String("1000"); }
  void on(const char*, int, std::function<void()>, std::function<void()> = nullptr) {}
  void onNotFound(std::function<void()>) {}
  void send(int, const char*, const String&) {}
  void send(int, const char*, const char*) {}
  void sendHeader(const char*, const char*) {}
  void begin() {} void handleClient() {}
};
