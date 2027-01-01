// Answers the requests that a test makes with sim::request().
#pragma once

#include <functional>
#include <map>
#include <vector>

#include "Arduino.h"

enum HTTPMethod { HTTP_GET, HTTP_POST };
enum HTTPUploadStatus { UPLOAD_FILE_START, UPLOAD_FILE_WRITE, UPLOAD_FILE_END, UPLOAD_FILE_ABORTED };

struct HTTPUpload {
  HTTPUploadStatus status;
  size_t totalSize;   // before this piece
  size_t currentSize; // of this piece
  uint8_t buf[1436];
};

class WebServer {
public:
  typedef std::function<void()> Handler;

  WebServer(int) {}
  void begin() {}
  void on(const char *path, HTTPMethod method, Handler handler, Handler upload = nullptr) {
    routes.push_back({path, method, handler, upload});
  }
  void onNotFound(Handler handler) { notFound = handler; }
  void collectHeaders(const char *names[], size_t count) { collected.assign(names, names + count); }
  void handleClient();

  String header(const char *name);
  bool hasArg(const char *name);
  String arg(const char *name);
  HTTPUpload &upload() { return currentUpload; }
  void sendHeader(const String &name, const String &value);
  void send(int code, const char *type, const char *content) { send_P(code, type, content, strlen(content)); }
  void send_P(int code, const char *type, const char *content, size_t size);

private:
  struct Route {
    std::string path;
    HTTPMethod method;
    Handler handler, upload;
  };
  std::vector<Route> routes;
  Handler notFound;
  std::vector<std::string> collected;
  HTTPUpload currentUpload;
};
