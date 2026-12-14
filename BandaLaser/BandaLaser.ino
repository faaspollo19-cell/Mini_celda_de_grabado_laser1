#include <Arduino.h>
#include <string.h>

constexpr int STEP_PIN = 25;
constexpr int DIR_PIN = 26;
constexpr int SENSOR_PIN = 27;
constexpr int ENABLE_PIN = 32;
constexpr int NIVEL_PIEZA = HIGH;
constexpr unsigned long ANTIRREBOTE_MS = 50;

enum Estado { ESPERANDO_PC, ALIMENTANDO, GRABANDO, RETIRANDO };
Estado estado = ESPERANDO_PC;
bool lecturaAnterior;
unsigned long ultimoCambio;

void detenerBanda() {
  digitalWrite(ENABLE_PIN, HIGH);
}

void darPaso() {
  digitalWrite(ENABLE_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(STEP_PIN, HIGH);
  delayMicroseconds(2000);
  digitalWrite(STEP_PIN, LOW);
  delayMicroseconds(4000);
}

void recibirComando(const char* linea) {
  if (strcmp(linea, "PC_LISTO") == 0) {
    if (estado == ESPERANDO_PC) {
      estado = ALIMENTANDO;
      Serial.println("BANDA_LISTA");
    } else {
      Serial.println("SESION_EN_CURSO");
    }
  } else if (strcmp(linea, "TERMINADO") == 0 && estado == GRABANDO) {
    estado = RETIRANDO;
    ultimoCambio = millis();  // Exigir 50 ms libres al salir del grabado.
    Serial.println("GRABADO_COMPLETADO");
  }
}

void leerSerial() {
  static char linea[32];
  static size_t longitud = 0;
  static bool desbordada = false;
  while (Serial.available() > 0) {
    char c = Serial.read();
    if (c == '\n') {
      if (!desbordada) {
        linea[longitud] = '\0';
        recibirComando(linea);
      }
      longitud = 0;
      desbordada = false;
    } else if (c != '\r') {
      if (longitud < sizeof(linea) - 1) linea[longitud++] = c;
      else desbordada = true;
    }
  }
}

void setup() {
  pinMode(ENABLE_PIN, OUTPUT);
  detenerBanda();
  pinMode(STEP_PIN, OUTPUT);
  digitalWrite(STEP_PIN, LOW);
  pinMode(DIR_PIN, OUTPUT);
  digitalWrite(DIR_PIN, HIGH);
  pinMode(SENSOR_PIN, INPUT);

  lecturaAnterior = digitalRead(SENSOR_PIN) == NIVEL_PIEZA;
  ultimoCambio = millis();
  Serial.begin(115200);
  Serial.println("ESP32_LISTO");
}

void loop() {
  leerSerial();
  unsigned long ahora = millis();
  bool hayPieza = digitalRead(SENSOR_PIN) == NIVEL_PIEZA;
  if (hayPieza != lecturaAnterior) {
    lecturaAnterior = hayPieza;
    ultimoCambio = ahora;
  }
  bool estable = ahora - ultimoCambio >= ANTIRREBOTE_MS;

  switch (estado) {
    case ESPERANDO_PC:
    case GRABANDO:
      delay(1);
      break;

    case ALIMENTANDO:
      if (!hayPieza) {
        darPaso();
      } else {
        detenerBanda();  // Parar desde la primera lectura activa.
        if (estable) {
          estado = GRABANDO;
          Serial.println("INICIAR");
          Serial.println("OBJETO DETECTADO");
        }
        delay(1);
      }
      break;

    case RETIRANDO:
      if (!hayPieza && estable) {
        estado = ALIMENTANDO;
        Serial.println("OBJETO RETIRADO");
      }
      darPaso();
      break;
  }
}
