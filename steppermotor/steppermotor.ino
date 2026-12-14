#include <AccelStepper.h>

// ====== PARÁMETROS AJUSTABLES ======
const long VELOCIDAD = 2000;   // pasos/s  (3200 pasos = 1 vuelta en micropaso 16)
const long ACEL      = 1500;   // pasos/s²
const bool SENTIDO   = false;  // true = un sentido, false = el contrario
// ===================================

const int PUL = 9;
const int DIR = 8;

const long DESTINO = 1000000000L;  // "infinito" para giro continuo

AccelStepper motor(AccelStepper::DRIVER, PUL, DIR);

void setup() {
  motor.setMinPulseWidth(5);        // el TB6600 pide ≥ 2.5 µs
  motor.setMaxSpeed(VELOCIDAD);
  motor.setAcceleration(ACEL);
  motor.moveTo(SENTIDO ? DESTINO : -DESTINO);
}

void loop() {
  motor.run();
}