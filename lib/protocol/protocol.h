// Interpretador do protocolo serial PC <-> ESP32 (docs/architecture.md, seção 5).
// C++ puro, sem Arduino.h, para ser testado no PC com `pio test -e native`.
#pragma once

#include <stddef.h>

const size_t CMD_MAX_LEN = 64;

const int ZOOM_MS_MIN = 50;
const int ZOOM_MS_MAX = 5000;
const int ZOOM_MS_DEFAULT = 500;

enum class CommandType { Ping, Status, ShotClick, ZoomIn, ZoomOut, ZoomHome, UsbOn, UsbOff };

// Empty = linha vazia, que é ignorada sem resposta
enum class ParseError { None, Empty, Format, Target, Action, Value };

struct Command {
  CommandType type;
  int value;  // ms do zoom; 0 nos outros comandos
};

ParseError parseCommand(const char* line, Command& out);

// Texto da linha final de erro ("ERRO FORMATO", ...); "" para None/Empty
const char* errorText(ParseError err);

// Estimativa do zoom (ZOOM_MS do STATUS): soma in - out, piso em 0, HOME zera
int zoomAccumulate(int current, CommandType type, int ms);

enum class LineStatus { Pending, Ready, Overflow };

// Junta bytes da serial em linhas. '\n' ou '\r' fecham a linha (aceita "\r\n";
// a linha vazia que sobra entre \r e \n é ignorada pelo parseCommand).
// Linha com mais de CMD_MAX_LEN caracteres é descartada até o fim e vira Overflow.
class LineReader {
 public:
  LineStatus feed(char c);
  const char* line() const { return buf_; }

 private:
  char buf_[CMD_MAX_LEN + 1] = {0};
  size_t len_ = 0;
  bool overflow_ = false;
};
