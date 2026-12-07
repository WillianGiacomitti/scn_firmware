// Servos e relé do USB: única parte do firmware que toca no hardware.
#pragma once

// Servo pelo PWM nativo do core 3.x (ledc), sem ESP32Servo
class ServoPwm {
 public:
  void attach(int pin);
  void writeAngle(int degrees);

 private:
  int pin_ = -1;
};

extern ServoPwm servoZoom;
extern ServoPwm servoShot;

// Anexa os servos e deixa os dois em repouso
void initActuators();

// Pressiona e solta o disparador; retorna com o servo em repouso
void shotClick();

// Alavanca do zoom em `angle` por `ms` e volta ao neutro
void zoomPulse(int angle, int ms);

void setUsbConnected(bool connected);
bool isUsbConnected();
