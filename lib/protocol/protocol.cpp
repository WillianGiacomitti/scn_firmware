#include "protocol.h"

#include <ctype.h>
#include <string.h>

namespace {

bool isBlank(char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; }

// Valor do zoom: só dígitos, sem sinal, dentro da faixa
bool parseMs(const char* text, int& ms) {
  size_t n = strlen(text);
  if (n == 0 || n > 5) return false;
  int v = 0;
  for (size_t i = 0; i < n; i++) {
    if (!isdigit((unsigned char)text[i])) return false;
    v = v * 10 + (text[i] - '0');
  }
  if (v < ZOOM_MS_MIN || v > ZOOM_MS_MAX) return false;
  ms = v;
  return true;
}

}  // namespace

ParseError parseCommand(const char* line, Command& out) {
  out.value = 0;
  if (line == nullptr) return ParseError::Empty;

  // Copia em maiúsculas, sem espaços nas pontas
  while (isBlank(*line)) line++;
  size_t n = strlen(line);
  while (n > 0 && isBlank(line[n - 1])) n--;
  if (n == 0) return ParseError::Empty;
  if (n > CMD_MAX_LEN) return ParseError::Format;

  char buf[CMD_MAX_LEN + 1];
  for (size_t i = 0; i < n; i++) buf[i] = (char)toupper((unsigned char)line[i]);
  buf[n] = '\0';

  // Separa em até 3 campos: ALVO[:ACAO[:VALOR]]
  char* fields[3] = {buf, nullptr, nullptr};
  int count = 1;
  for (size_t i = 0; i < n; i++) {
    if (buf[i] != ':') continue;
    if (count == 3) return ParseError::Format;
    buf[i] = '\0';
    fields[count++] = &buf[i + 1];
  }
  for (int i = 0; i < count; i++) {
    if (fields[i][0] == '\0') return ParseError::Format;
  }

  const char* target = fields[0];
  const char* action = fields[1];
  const char* value = fields[2];

  if (strcmp(target, "PING") == 0 || strcmp(target, "STATUS") == 0) {
    if (count != 1) return ParseError::Format;
    out.type = (target[0] == 'P') ? CommandType::Ping : CommandType::Status;
    return ParseError::None;
  }

  bool isShot = strcmp(target, "SHOT") == 0;
  bool isZoom = strcmp(target, "ZOOM") == 0;
  bool isUsb = strcmp(target, "USB") == 0;
  if (!isShot && !isZoom && !isUsb) return ParseError::Target;
  if (count == 1) return ParseError::Format;

  if (isShot) {
    if (strcmp(action, "CLICK") != 0) return ParseError::Action;
    if (value) return ParseError::Value;
    out.type = CommandType::ShotClick;
    return ParseError::None;
  }

  if (isUsb) {
    if (strcmp(action, "ON") == 0) {
      out.type = CommandType::UsbOn;
    } else if (strcmp(action, "OFF") == 0) {
      out.type = CommandType::UsbOff;
    } else {
      return ParseError::Action;
    }
    if (value) return ParseError::Value;
    return ParseError::None;
  }

  // ZOOM
  if (strcmp(action, "HOME") == 0) {
    if (value) return ParseError::Value;
    out.type = CommandType::ZoomHome;
    return ParseError::None;
  }
  if (strcmp(action, "IN") == 0) {
    out.type = CommandType::ZoomIn;
  } else if (strcmp(action, "OUT") == 0) {
    out.type = CommandType::ZoomOut;
  } else {
    return ParseError::Action;
  }
  out.value = ZOOM_MS_DEFAULT;
  if (value && !parseMs(value, out.value)) {
    out.value = 0;
    return ParseError::Value;
  }
  return ParseError::None;
}

const char* errorText(ParseError err) {
  switch (err) {
    case ParseError::Format: return "ERRO FORMATO";
    case ParseError::Target: return "ERRO ALVO";
    case ParseError::Action: return "ERRO ACAO";
    case ParseError::Value: return "ERRO VALOR";
    default: return "";
  }
}

int zoomAccumulate(int current, CommandType type, int ms) {
  switch (type) {
    case CommandType::ZoomIn: return current + ms;
    case CommandType::ZoomOut: return (current > ms) ? current - ms : 0;
    case CommandType::ZoomHome: return 0;
    default: return current;
  }
}

LineStatus LineReader::feed(char c) {
  if (c == '\n' || c == '\r') {
    bool wasOverflow = overflow_;
    buf_[len_] = '\0';
    len_ = 0;
    overflow_ = false;
    if (wasOverflow) {
      buf_[0] = '\0';
      return LineStatus::Overflow;
    }
    return LineStatus::Ready;
  }
  if (overflow_) return LineStatus::Pending;
  if (len_ >= CMD_MAX_LEN) {
    overflow_ = true;
    return LineStatus::Pending;
  }
  buf_[len_++] = c;
  return LineStatus::Pending;
}
