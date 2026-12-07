#include <Arduino.h>
#include <protocol.h>

#include "actuators.h"
#include "config.h"

static LineReader reader;
static int zoomMs = 0;  // estimativa do zoom desde o último ZOOM:HOME

// Executa o comando e envia exatamente uma linha final, depois de a ação terminar
static void handleCommand(const Command& cmd) {
  char reply[64];
  switch (cmd.type) {
    case CommandType::Ping:
      Serial.println("OK PONG");
      return;
    case CommandType::Status:
      snprintf(reply, sizeof(reply), "OK FW=%s USB=%s ZOOM_MS=%d", FW_VERSION,
               isUsbConnected() ? "ON" : "OFF", zoomMs);
      Serial.println(reply);
      return;
    case CommandType::ShotClick:
      shotClick();
      Serial.println("OK SHOT");
      return;
    case CommandType::ZoomIn:
    case CommandType::ZoomOut: {
      bool in = cmd.type == CommandType::ZoomIn;
      zoomPulse(in ? ZOOM_ANGLE_IN : ZOOM_ANGLE_OUT, cmd.value);
      zoomMs = zoomAccumulate(zoomMs, cmd.type, cmd.value);
      snprintf(reply, sizeof(reply), "OK ZOOM %s %d", in ? "IN" : "OUT", cmd.value);
      Serial.println(reply);
      return;
    }
    case CommandType::ZoomHome:
      zoomPulse(ZOOM_ANGLE_OUT, ZOOM_HOME_MS);
      zoomMs = zoomAccumulate(zoomMs, cmd.type, 0);
      Serial.println("OK ZOOM HOME");
      return;
    case CommandType::UsbOn:
      setUsbConnected(true);
      Serial.println("OK USB ON");
      return;
    case CommandType::UsbOff:
      setUsbConnected(false);
      Serial.println("OK USB OFF");
      return;
  }
}

void setup() {
  // Primeira instrução: USB da câmera desligado antes de qualquer outra coisa
  pinMode(PIN_USB_RELAY, OUTPUT);
  digitalWrite(PIN_USB_RELAY, HIGH);

  Serial.begin(115200);
  initActuators();
  // USB nativa: espera curta pelo PC para o "# PRONTO" não se perder (o PC sincroniza com PING)
  for (unsigned long t0 = millis(); !Serial && millis() - t0 < 1500;) delay(10);
  Serial.println("# PRONTO FW=" FW_VERSION);
}

void loop() {
  while (Serial.available() > 0) {
    LineStatus st = reader.feed((char)Serial.read());
    if (st == LineStatus::Pending) continue;
    if (st == LineStatus::Overflow) {
      Serial.println(errorText(ParseError::Format));
      continue;
    }
    Command cmd;
    ParseError err = parseCommand(reader.line(), cmd);
    if (err == ParseError::Empty) continue;
    if (err != ParseError::None) {
      Serial.println(errorText(err));
      continue;
    }
    handleCommand(cmd);
  }
}
