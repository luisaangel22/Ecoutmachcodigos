#include <Wire.h>
#include <U8g2lib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

// ---------------- PINES ----------------
#define PIN_SERVO       13
#define TRIG_INTERNO    18
#define ECHO_INTERNO    19
#define TRIG_EXTERNO    25
#define ECHO_EXTERNO    26
#define PIN_OLOR_DO     35
#define PIN_ZUMBADOR    27

#define PIN_SDA         21
#define PIN_SCL         23

// ---------------- OLED ----------------
#define OLED_DIR        0x3C
U8G2_SH1106_128X64_NONAME_F_SW_I2C pantalla(U8G2_R0, PIN_SCL, PIN_SDA, U8X8_PIN_NONE);

// ---------------- CONFIGURACION ----------------
#define PROFUNDIDAD_CM       40.0f   // profundidad util del tacho
#define DISTANCIA_MINIMA_CM  2.0f    // zona muerta del sensor
#define UMBRAL_LLENO_PCT     90      // % a partir del cual se considera LLENO
#define DISTANCIA_APERTURA   20.0f   // cm a los que detecta la mano
#define RETARDO_CIERRE_MS    3000UL  // tiempo antes de cerrar la tapa

#define ANGULO_CERRADO       90
#define ANGULO_ABIERTO       0
#define SERVO_MIN_US         500    // SG90 9g: pulso minimo
#define SERVO_MAX_US         2400   // SG90 9g: pulso maximo
#define CALENTAMIENTO_MQ_S   5      // segundos de calentamiento del MQ-135

// Si el sensor de mano no abre, cambia estos dos por TRIG_INTERNO / ECHO_INTERNO
// (quizas los cables de los dos sensores estan intercambiados).
#define MANO_TRIG            TRIG_EXTERNO
#define MANO_ECHO            ECHO_EXTERNO

// ---------------- OLOR ----------------
// MQ-135 en GPIO 35. En este modulo el DO pasa a ALTO al detectar olor.
// Si tu modulo trabaja al reves, cambia OLOR_ACTIVO_BAJO a true.
#define OLOR_ACTIVO_BAJO     false

#define CADA_NIVEL_MS        300UL
#define CADA_MANO_MS         150UL
#define CADA_OLED_MS         400UL
#define CADA_OLOR_MS         200UL
#define CADA_LOG_MS          1000UL

// ---------------- ESTADO ----------------
float distanciaTacho = -1.0f;
float distanciaMano = -1.0f;
int porcentaje = 0;
bool lecturaValida = false;
bool tachoLleno = false;
bool tachoVacio = false;
bool tapaAbierta = false;
bool olorDetectado = false;
int olorRaw = -1;
int olorContador = 0;

unsigned long ultimaPresencia = 0;
unsigned long ultimoNivel = 0;
unsigned long ultimaMano = 0;
unsigned long ultimaOled = 0;
unsigned long ultimoOlor = 0;
unsigned long ultimoLog = 0;

bool buzzerEncendido = false;
unsigned long ultimoCambioBuzzer = 0;

// ---------------- UTILIDADES ----------------
float medirUltrasonico(int pinTrig, int pinEcho) {
  digitalWrite(pinTrig, LOW);
  delayMicroseconds(3);
  digitalWrite(pinTrig, HIGH);
  delayMicroseconds(10);
  digitalWrite(pinTrig, LOW);

  const unsigned long duracion = pulseIn(pinEcho, HIGH, 30000UL);
  if (duracion == 0) return -1.0f;
  return duracion * 0.0343f / 2.0f;
}

void moverTapa(bool abrir) {
  const int angulo = abrir ? ANGULO_ABIERTO : ANGULO_CERRADO;
  const uint32_t pulso = (uint32_t)map(angulo, 0, 180, SERVO_MIN_US, SERVO_MAX_US);
  const uint32_t duty = (uint64_t)pulso * 65535UL / 20000UL;
  ledcWrite(PIN_SERVO, duty);
  tapaAbierta = abrir;
}

// ---------------- BUS I2C ----------------
uint8_t escanearBus(uint8_t sda, uint8_t scl) {
  Wire.begin(sda, scl);
  delay(30);

  uint8_t primero = 0;
  for (uint8_t dir = 1; dir < 127; ++dir) {
    Wire.beginTransmission(dir);
    if (Wire.endTransmission() == 0) {
      Serial.printf("  I2C encontrado en 0x%02X\n", dir);
      if (primero == 0) primero = dir;
    }
  }
  Wire.end();
  return primero;
}

// ---------------- SENSORES ----------------
void medirNivel() {
  distanciaTacho = medirUltrasonico(TRIG_INTERNO, ECHO_INTERNO);
  lecturaValida = distanciaTacho >= DISTANCIA_MINIMA_CM;

  if (!lecturaValida) {
    porcentaje = 0;
    tachoLleno = false;
    tachoVacio = false;
    return;
  }

  porcentaje = (int)roundf(constrain(
      (PROFUNDIDAD_CM - distanciaTacho) * 100.0f / PROFUNDIDAD_CM,
      0.0f, 100.0f));

  tachoLleno = porcentaje >= UMBRAL_LLENO_PCT;
  tachoVacio = porcentaje <= 5;
}

void medirMano() {
  distanciaMano = medirUltrasonico(MANO_TRIG, MANO_ECHO);

  if (distanciaMano > 0.0f && distanciaMano <= DISTANCIA_APERTURA) {
    ultimaPresencia = millis();
    if (!tapaAbierta) {
      moverTapa(true);
      Serial.println("Mano detectada: tapa ABIERTA");
    }
  }
}

void leerOlor() {
  olorRaw = digitalRead(PIN_OLOR_DO);
  const bool detecta = OLOR_ACTIVO_BAJO ? (olorRaw == LOW) : (olorRaw == HIGH);

  if (detecta) {
    if (olorContador < 3) ++olorContador;
  } else {
    if (olorContador > 0) --olorContador;
  }
  olorDetectado = (olorContador >= 3);
}

// ---------------- ZUMBADOR ----------------
void actualizarBuzzer() {
  const unsigned long ahora = millis();

  if (!tachoLleno && !olorDetectado) {
    if (buzzerEncendido) {
      noTone(PIN_ZUMBADOR);
      buzzerEncendido = false;
    }
    return;
  }

  const unsigned long duracionOn = tachoLleno ? 150UL : 80UL;
  const unsigned long duracionOff = tachoLleno ? 850UL : 2000UL;
  const unsigned long espera = buzzerEncendido ? duracionOn : duracionOff;

  if (ahora - ultimoCambioBuzzer >= espera) {
    buzzerEncendido = !buzzerEncendido;
    if (buzzerEncendido) tone(PIN_ZUMBADOR, 2000);
    else noTone(PIN_ZUMBADOR);
    ultimoCambioBuzzer = ahora;
  }
}

// ---------------- PANTALLA ----------------
void pantallaMensaje(const char *linea1, const char *linea2) {
  pantalla.clearBuffer();
  pantalla.setFont(u8g2_font_6x10_tf);
  pantalla.drawStr(0, 12, linea1);
  pantalla.drawStr(0, 34, linea2);
  pantalla.sendBuffer();
}

void dibujarPantalla() {
  char buf[24];

  pantalla.clearBuffer();

  // Encabezado
  pantalla.setFont(u8g2_font_6x10_tf);
  pantalla.drawStr(0, 9, "BASURERO 40cm");
  pantalla.drawStr(84, 9, olorDetectado ? "OLOR!" : "AIRE OK");

  // Porcentaje grande
  pantalla.setFont(u8g2_font_logisoso24_tn);
  snprintf(buf, sizeof(buf), "%d", lecturaValida ? porcentaje : 0);
  const int anchoPct = pantalla.getStrWidth(buf);
  pantalla.drawStr(0, 40, buf);
  pantalla.setFont(u8g2_font_7x14B_tf);
  pantalla.drawStr(anchoPct + 2, 40, "%");

  // Estado del nivel
  pantalla.setCursor(76, 30);
  if (!lecturaValida) pantalla.print("SIN");
  else if (tachoLleno) pantalla.print("LLENO");
  else if (tachoVacio) pantalla.print("VACIO");
  else pantalla.print("OK");

  // Distancias
  pantalla.setFont(u8g2_font_5x8_tf);
  if (lecturaValida) snprintf(buf, sizeof(buf), "Niv: %.1fcm", distanciaTacho);
  else snprintf(buf, sizeof(buf), "Niv: ---");
  pantalla.drawStr(0, 53, buf);

  if (distanciaMano > 0.0f) snprintf(buf, sizeof(buf), "Mano: %.1fcm", distanciaMano);
  else snprintf(buf, sizeof(buf), "Mano: ---");
  pantalla.drawStr(64, 53, buf);

  // Tapa
  pantalla.setFont(u8g2_font_6x10_tf);
  pantalla.drawStr(0, 63, tapaAbierta ? "TAPA: ABIERTA" : "TAPA: CERRADA");

  pantalla.sendBuffer();
}

// ---------------- SETUP ----------------
void setup() {
  Serial.begin(115200);
  delay(100);

  pinMode(TRIG_INTERNO, OUTPUT);
  pinMode(ECHO_INTERNO, INPUT);
  pinMode(TRIG_EXTERNO, OUTPUT);
  pinMode(ECHO_EXTERNO, INPUT);
  pinMode(PIN_OLOR_DO, INPUT);
  pinMode(PIN_ZUMBADOR, OUTPUT);
  digitalWrite(TRIG_INTERNO, LOW);
  digitalWrite(TRIG_EXTERNO, LOW);

  uint8_t encontrada = escanearBus(PIN_SDA, PIN_SCL);
  uint8_t oledDir = (encontrada != 0) ? encontrada : OLED_DIR;
  Serial.printf("OLED en 0x%02X\n", oledDir);

  pantalla.setI2CAddress(oledDir << 1);
  pantalla.begin();
  pantalla.setPowerSave(0);

  pantallaMensaje("Basurero 40cm", "Iniciando...");

  if (!ledcAttach(PIN_SERVO, 50, 16)) {
    Serial.println("ERROR: no se pudo iniciar LEDC del servo");
  }
  moverTapa(false);

  // MQ-135: calentamiento corto para que el arranque sea rapido
  for (int s = CALENTAMIENTO_MQ_S; s > 0; --s) {
    char linea[24];
    snprintf(linea, sizeof(linea), "Calentando MQ: %d s", s);
    pantallaMensaje("MQ-135", linea);
    delay(1000);
  }

  ultimaPresencia = millis();
  pantallaMensaje("Basurero 40cm", "Listo");

  Serial.println("Basurero 40cm listo");
  Serial.println("Nivel TRIG=18 ECHO=19 | Mano TRIG=25 ECHO=26");
  Serial.println("Olor MQ-135 DO=35 | Zumbador=27 | Servo SG90=13 | OLED SDA=21 SCL=23");
}

// ---------------- LOOP ----------------
void loop() {
  const unsigned long ahora = millis();

  if (ahora - ultimoNivel >= CADA_NIVEL_MS) {
    ultimoNivel = ahora;
    medirNivel();
  }

  if (ahora - ultimaMano >= CADA_MANO_MS) {
    ultimaMano = ahora;
    medirMano();
  }

  if (ahora - ultimoOlor >= CADA_OLOR_MS) {
    ultimoOlor = ahora;
    leerOlor();
  }

  if (tapaAbierta && (millis() - ultimaPresencia >= RETARDO_CIERRE_MS)) {
    moverTapa(false);
    Serial.println("Tapa CERRADA por timeout");
  }

  if (ahora - ultimaOled >= CADA_OLED_MS) {
    ultimaOled = ahora;
    dibujarPantalla();
  }

  if (ahora - ultimoLog >= CADA_LOG_MS) {
    ultimoLog = ahora;
    Serial.printf("Nivel: %.1fcm (%d%%, %s) | Mano: %.1fcm (%s) | DO=%d olor=%s\n",
                  distanciaTacho, porcentaje,
                  !lecturaValida ? "SIN LECTURA" : tachoLleno ? "LLENO" : tachoVacio ? "VACIO" : "DISPONIBLE",
                  distanciaMano,
                  (distanciaMano > 0.0f && distanciaMano <= DISTANCIA_APERTURA) ? "CERCA" : "LEJOS",
                  olorRaw,
                  olorDetectado ? "ALERTA" : "OK");
  }

  actualizarBuzzer();
}
