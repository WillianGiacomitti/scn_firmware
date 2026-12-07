#include "actuators.h"

#include <Arduino.h>

#include "config.h"

ServoPwm servoZoom;
ServoPwm servoShot;

static bool usbConnected = false;

void ServoPwm::attach(int pin) {
  pin_ = pin;
  ledcAttach(pin_, SERVO_FREQ_HZ, SERVO_RESOLUTION_BITS);
}

void ServoPwm::writeAngle(int degrees) {
  if (pin_ < 0) return;
  degrees = constrain(degrees, 0, 180);
  const uint32_t periodUs = 1000000UL / SERVO_FREQ_HZ;
  const uint32_t maxDuty = (1UL << SERVO_RESOLUTION_BITS) - 1;
  uint32_t pulseUs = map(degrees, 0, 180, SERVO_PULSE_MIN_US, SERVO_PULSE_MAX_US);
  ledcWrite(pin_, pulseUs * maxDuty / periodUs);
}

void initActuators() {
  servoZoom.attach(PIN_SERVO_ZOOM);
  servoShot.attach(PIN_SERVO_SHOT);
  servoZoom.writeAngle(ZOOM_ANGLE_NEUTRAL);
  servoShot.writeAngle(SHOT_ANGLE_REST);
}

void shotClick() {
  servoShot.writeAngle(SHOT_ANGLE_PRESS_1);
  delay(SHOT_PRESS_1_MS);
  servoShot.writeAngle(SHOT_ANGLE_PRESS_2);
  delay(SHOT_PRESS_2_MS);
  servoShot.writeAngle(SHOT_ANGLE_REST);
}

void zoomPulse(int angle, int ms) {
  servoZoom.writeAngle(angle);
  delay(ms);
  servoZoom.writeAngle(ZOOM_ANGLE_NEUTRAL);
}

void setUsbConnected(bool connected) {
  digitalWrite(PIN_USB_RELAY, connected ? LOW : HIGH);
  usbConnected = connected;
  delay(RELAY_SETTLE_MS);
}

bool isUsbConnected() { return usbConnected; }
