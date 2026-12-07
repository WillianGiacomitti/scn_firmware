// Ferramenta de bancada para achar ângulos: ZOOM:<angulo> ou SHOT:<angulo> (0 a 180).
// Não segue o protocolo do firmware final.
#include <Arduino.h>
#include <stdlib.h>
#include <string.h>

#include "actuators.h"
#include "config.h"

static char lineBuf[65];
static size_t lineLen = 0;

static void handleLine(char* line) {
  for (char* p = line; *p; p++) *p = (char)toupper((unsigned char)*p);

  char* sep = strchr(line, ':');
  if (sep == nullptr) return;  // ignora se não tiver o ":"
  *sep = '\0';
  int angle = constrain(atoi(sep + 1), 0, 180);

  char reply[40];
  if (strcmp(line, "ZOOM") == 0) {
    servoZoom.writeAngle(angle);
    snprintf(reply, sizeof(reply), "ZOOM movido para: %d", angle);
    Serial.println(reply);
  } else if (strcmp(line, "SHOT") == 0) {
    servoShot.writeAngle(angle);
    snprintf(reply, sizeof(reply), "SHOT movido para: %d", angle);
    Serial.println(reply);
  }
}

void setup() {
  // USB da câmera desligado também na bancada
  pinMode(PIN_USB_RELAY, OUTPUT);
  digitalWrite(PIN_USB_RELAY, HIGH);

  Serial.begin(115200);
  servoZoom.attach(PIN_SERVO_ZOOM);
  servoShot.attach(PIN_SERVO_SHOT);
  servoZoom.writeAngle(90);
  servoShot.writeAngle(90);

  Serial.println("Modo de Calibracao Iniciado.");
  Serial.println("Envie comandos como ZOOM:120 ou SHOT:45");
}

void loop() {
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n' || c == '\r') {
      lineBuf[lineLen] = '\0';
      if (lineLen > 0) handleLine(lineBuf);
      lineLen = 0;
    } else if (lineLen < sizeof(lineBuf) - 1) {
      lineBuf[lineLen++] = c;
    }
  }
}
