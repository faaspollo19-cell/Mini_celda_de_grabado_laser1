#include <ESP32Servo.h>

// ---------- Servos ----------
// 0 Gripper | 1 Giro gripper | 2 Codo1 | 3 Codo2
// 4 Hombro  | 5 Espejo A     | 6 Espejo B | 7 Base
const int NUM_SERVOS = 8;
const int pines[NUM_SERVOS] = {13, 12, 14, 27, 26, 25, 33, 32};
const char* nombres[NUM_SERVOS] = {
  "Gripper", "Giro gripper", "Codo1", "Codo2",
  "Hombro", "Espejo A", "Espejo B", "Base"
};

// Límites de seguridad por servo (ajústalos a tu mecánica)
// IMPORTANTE: deben coincidir con MIN_ANG / MAX_ANG del programa de Python
int minAng[NUM_SERVOS] = {  0,   0,   0,   0,   0,   0,   0,   0};
int maxAng[NUM_SERVOS] = {180, 180, 180, 180, 180, 180, 180, 180};

// Posición inicial (debe coincidir con POS_INI de Python)
int posIni[NUM_SERVOS] = {0, 90, 90, 90, 90, 90, 90, 90};

// Velocidad: milisegundos por grado (más alto = más lento)
const int PASO_MS = 40;

Servo servos[NUM_SERVOS];
int posActual[NUM_SERVOS];

// ---------- Sensor ----------
const int PIN_SENSOR = 4;                 // D4: BAJO = activar robot
const int PIN_LED = 2;                    // LED: refleja el estado de D4
const unsigned long ANTIREBOTE_MS = 50;

int estadoLeido = -1;                     // última lectura cruda
int estadoReportado = -1;                 // último estado enviado a Python
unsigned long tCambio = 0;

// ---------- Protocolo serial (115200) ----------
// Cada comando recibido responde con UNA línea "OK" (o "ERR ...") al terminar
// de moverse. Python usa esa línea para saber cuándo seguir con la rutina.
//   <servo 1-8> <angulo>        ej: 8 120
//   E <angulo>                  espejos 6 y 7 en sentido contrario
//   P a1 a2 a3 a4 a5 a6 a7 a8   mueve los 8 servos a la vez
//   H                           posicion inicial
//   S                           consulta el estado del sensor
// Eventos que la ESP32 envía sola (no son respuestas a un comando):
//   SENSOR LOW / SENSOR HIGH    cuando cambia el estado de D4

// Mueve un servo suavemente hasta el ángulo destino
void moverServo(int i, int destino, int pasoMs = PASO_MS) {
  destino = constrain(destino, minAng[i], maxAng[i]);
  int paso = (destino > posActual[i]) ? 1 : -1;
  while (posActual[i] != destino) {
    posActual[i] += paso;
    servos[i].write(posActual[i]);
    delay(pasoMs);
  }
}

// Mueve TODOS los servos a la vez (cada uno avanza 1 grado por ciclo)
void moverTodos(const int destino[], int pasoMs = PASO_MS) {
  int meta[NUM_SERVOS];
  for (int i = 0; i < NUM_SERVOS; i++) {
    meta[i] = constrain(destino[i], minAng[i], maxAng[i]);
  }
  bool pendiente = true;
  while (pendiente) {
    pendiente = false;
    for (int i = 0; i < NUM_SERVOS; i++) {
      if (posActual[i] != meta[i]) {
        posActual[i] += (meta[i] > posActual[i]) ? 1 : -1;
        servos[i].write(posActual[i]);
        pendiente = true;
      }
    }
    delay(pasoMs);
  }
}

// Espejos (6 y 7): se mueven en sentido contrario y a la vez
void moverEspejos(int angulo) {
  angulo = constrain(angulo, 0, 180);
  int meta[NUM_SERVOS];
  for (int i = 0; i < NUM_SERVOS; i++) meta[i] = posActual[i];
  meta[5] = angulo;
  meta[6] = 180 - angulo;
  moverTodos(meta);
}

// Lee D4 con antirrebote y avisa a Python solo cuando cambia
void revisarSensor() {
  int lectura = digitalRead(PIN_SENSOR);
  if (lectura != estadoLeido) {
    estadoLeido = lectura;
    tCambio = millis();
  }
  if (estadoLeido != estadoReportado && millis() - tCambio >= ANTIREBOTE_MS) {
    estadoReportado = estadoLeido;
    digitalWrite(PIN_LED, estadoReportado == HIGH ? HIGH : LOW);
    Serial.println(estadoReportado == LOW ? "SENSOR LOW" : "SENSOR HIGH");
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(PIN_LED, OUTPUT);
  pinMode(PIN_SENSOR, INPUT_PULLUP);  // sin sensor conectado queda en ALTO

  for (int i = 0; i < NUM_SERVOS; i++) {
    servos[i].setPeriodHertz(50);
    servos[i].attach(pines[i], 500, 2400);
    posActual[i] = posIni[i];
    servos[i].write(posIni[i]);
    delay(150);  // arranque escalonado: evita un pico de corriente
  }
  Serial.println("Listo. Comandos:");
  Serial.println("  <servo 1-8> <angulo>        ej: 8 120");
  Serial.println("  E <angulo>                  mueve espejos 6 y 7 en espejo");
  Serial.println("  P a1 a2 a3 a4 a5 a6 a7 a8   mueve los 8 servos a la vez");
  Serial.println("  H                           posicion inicial");
  Serial.println("  S                           estado del sensor D4");
}

void loop() {
  revisarSensor();

  if (!Serial.available()) return;

  String linea = Serial.readStringUntil('\n');
  linea.trim();
  if (linea.length() == 0) return;

  // ---- H: posición inicial ----
  if (linea.equalsIgnoreCase("H")) {
    moverTodos(posIni);
    Serial.println("Posicion inicial");
    Serial.println("OK");
    return;
  }

  // ---- S: estado del sensor ----
  if (linea.equalsIgnoreCase("S")) {
    Serial.println(digitalRead(PIN_SENSOR) == LOW ? "SENSOR LOW" : "SENSOR HIGH");
    Serial.println("OK");
    return;
  }

  char c = linea.charAt(0);

  // ---- E: espejos ----
  if (c == 'E' || c == 'e') {
    int ang = linea.substring(1).toInt();
    moverEspejos(ang);
    Serial.printf("Espejos -> %d / %d\n", posActual[5], posActual[6]);
    Serial.println("OK");
    return;
  }

  // ---- P: todos los servos a la vez ----
  if (c == 'P' || c == 'p') {
    int d[NUM_SERVOS];
    int n = sscanf(linea.c_str() + 1, "%d %d %d %d %d %d %d %d",
                   &d[0], &d[1], &d[2], &d[3], &d[4], &d[5], &d[6], &d[7]);
    if (n != NUM_SERVOS) {
      Serial.println("ERR Formato: P a1 a2 a3 a4 a5 a6 a7 a8");
      return;
    }
    moverTodos(d);
    Serial.println("Posicion aplicada");
    Serial.println("OK");
    return;
  }

  // ---- <servo> <angulo> ----
  int espacio = linea.indexOf(' ');
  if (espacio < 0) {
    Serial.println("ERR Formato: <servo> <angulo>");
    return;
  }

  int n   = linea.substring(0, espacio).toInt();
  int ang = linea.substring(espacio + 1).toInt();

  if (n < 1 || n > NUM_SERVOS) {
    Serial.println("ERR Servo invalido (1-8)");
    return;
  }

  moverServo(n - 1, ang);
  Serial.printf("%s -> %d grados\n", nombres[n - 1], posActual[n - 1]);
  Serial.println("OK");
}
