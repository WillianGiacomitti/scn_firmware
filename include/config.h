// Pinos, ângulos e tempos do firmware. Limites do protocolo ficam em lib/protocol/protocol.h.
#pragma once

#define FW_VERSION "1.0.0"

// Pinos do ESP32-C6 (docs/architecture.md, seção 3)
const int PIN_SERVO_ZOOM = 18; // D10
const int PIN_SERVO_SHOT = 19; // D8
const int PIN_USB_RELAY = 2;  // D2 ativo em nível baixo: LOW = câmera conectada
const int RELAY_SETTLE_MS = 20;  // espera o contato do relé assentar antes do OK

// Servos: 50 Hz, pulso de 500 a 2400 us
const int SERVO_FREQ_HZ = 50;
const int SERVO_RESOLUTION_BITS = 14;
const int SERVO_PULSE_MIN_US = 500;
const int SERVO_PULSE_MAX_US = 2400;

// ZOOM
const int ZOOM_ANGLE_NEUTRAL = 95;
const int ZOOM_ANGLE_IN = 115;
const int ZOOM_ANGLE_OUT = 75;
const int ZOOM_HOME_MS = 6000;  // zoom-out longo até o batente (medir; seção 11)

// SHOT: pressiona em dois estágios e volta ao repouso
const int SHOT_ANGLE_REST = 90;
const int SHOT_ANGLE_PRESS_1 = 140;
const int SHOT_PRESS_1_MS = 1000;
const int SHOT_ANGLE_PRESS_2 = 145;
const int SHOT_PRESS_2_MS = 500;
