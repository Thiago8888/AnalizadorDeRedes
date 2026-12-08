#include <Arduino.h>
#include <TFT_eSPI.h>
#include <WiFi.h>
#include <PubSubClient.h>
#include <math.h>

TFT_eSPI tft = TFT_eSPI();

// ========================= RED Y MQTT =========================
const char* ssid = "Maestros";
const char* password = "docentes_2018";
const char* mqtt_server = "10.0.20.90";
const int mqtt_port = 1883;

WiFiClient espClient;
PubSubClient client(espClient);

unsigned long lastMqttPublish = 0;
const long mqttInterval = 2000;
unsigned long lastMqttTry = 0;

// Estado controlado desde Flet (topic: red/control_breaker -> "ON" / "OFF")
bool breakerEnabled = true;

// ========================= PINES ESP32 =========================
#define VOLTAGE_PIN 34 // ZMPT101B
#define CURRENT_PIN 35 // ACS712

// ====================== CALIBRACION VOLTAJE Y CORRIENTE ======================
const float CALIBRATION_TARGET_V = 220.0; // Objetivo al calibrar en red de 220V
const float MIN_GRID_DETECT_V = 100.0;    // Umbral minimo para detectar conexion a red
const bool AUTO_CALIBRATE_ON_220V = true; // Calibra voltageCalibration a 220V al conectar

float voltageCalibration = 6.57;     // Factor de calibracion de tension (referencia 220V)
float currentCalibration = 1.15;     // Factor de calibracion de corriente

const float VOLTAGE_BASE_GAIN = 100.0;
const float ACS_SENSITIVITY = 0.100;   // ACS712 20A = 0.100 V/A

// Consigna: < 10 V da 0 y < 0.30 A da 0
const float VOLTAGE_DEADBAND_V = 10.0;
const float CURRENT_DEADBAND_A = 0.30;

// Referencia de frecuencia y factor de potencia para SCADA Flet
const float NOMINAL_FREQ_HZ = 50.0;
const float POWER_FACTOR_REF = 0.85;

const float ADC_REF = 3.3;
const int ADC_MAX = 4095;
const unsigned long RMS_WINDOW_MS = 40; // 2 ciclos de 50 Hz

// Offset del punto medio DC (se autocalibra en setup)
float voltageZeroOffset = 2048.0;
float currentZeroOffset = 2048.0;

// ======================== DATOS ==========================
float voltageRMS = 0.0;
float currentRMS = 0.0;
float powerW = 0.0;
float energyKWh = 0.0;

float maxVoltage = 0.0;
float minVoltage = 99999.0;
float maxCurrent = 0.0;

bool firstSampleTaken = false;
bool calibratedAt220V = false;
int stableGridSamples = 0;
float gridCalibrationSum = 0.0;

unsigned long lastEnergyMillis = 0;
unsigned long lastScreenMillis = 0;
bool heartbeatState = false;

// ================= PROTOTIPOS =================
void setup_wifi();
void check_mqtt();
void mqttCallback(char* topic, byte* payload, unsigned int length);
float calibrarOffsetADC(int pin, int muestras = 1000);
float medirVoltajeRMS(bool aplicarUmbral = true);
float medirCorrienteRMS(bool aplicarUmbral = true);
void actualizarCalibracion220V(float lecturaActualV);
float aplicarFiltroConCeroRapido(float actual, float nueva, bool esPrimera);
void drawSCADAStaticUI();
void updateSCADADynamicUI();
void drawBarGraph(int x, int y, int w, int h, float val, float minVal, float maxVal, uint16_t color);

// ================= CALLBACK MQTT DESDE FLET =====================
void mqttCallback(char* topic, byte* payload, unsigned int length) {
  String msg;
  for (unsigned int i = 0; i < length; i++) {
    msg += (char)payload[i];
  }
  msg.trim();

  if (String(topic) == "red/control_breaker") {
    if (msg.equalsIgnoreCase("ON") || msg == "1") {
      breakerEnabled = true;
      Serial.println("MQTT -> red/control_breaker: ON");
    } else if (msg.equalsIgnoreCase("OFF") || msg == "0") {
      breakerEnabled = false;
      Serial.println("MQTT -> red/control_breaker: OFF");
    }
  }
}

// ================= CALIBRACION DE OFFSET DC =====================
float calibrarOffsetADC(int pin, int muestras) {
  double suma = 0.0;
  for (int i = 0; i < muestras; i++) {
    suma += analogRead(pin);
    delayMicroseconds(200);
  }
  return (float)(suma / muestras);
}

// ================= CALIBRACION AUTOMATICA A 220V =====================
void actualizarCalibracion220V(float lecturaActualV) {
  if (!AUTO_CALIBRATE_ON_220V || calibratedAt220V) return;

  if (lecturaActualV >= MIN_GRID_DETECT_V) {
    stableGridSamples++;
    gridCalibrationSum += lecturaActualV;

    if (stableGridSamples >= 10) {
      float promedioLectura = gridCalibrationSum / (float)stableGridSamples;
      if (promedioLectura > 1.0f) {
        voltageCalibration = voltageCalibration * (CALIBRATION_TARGET_V / promedioLectura);
      }
      calibratedAt220V = true;
      Serial.print(">>> Calibrado a ");
      Serial.print(CALIBRATION_TARGET_V, 1);
      Serial.print("V. Nuevo voltageCalibration: ");
      Serial.println(voltageCalibration, 4);
    }
  } else {
    stableGridSamples = 0;
    gridCalibrationSum = 0.0f;
  }
}

// ================= FILTRO EMA CON CAIDA RAPIDA A CERO =====================
float aplicarFiltroConCeroRapido(float actual, float nueva, bool esPrimera) {
  if (esPrimera || nueva == 0.0f) {
    return nueva;
  }
  if (nueva < actual * 0.5f) {
    return actual * 0.25f + nueva * 0.75f;
  }
  return actual * 0.70f + nueva * 0.30f;
}

// ================= RED Y MQTT NO BLOQUEANTE =====================
void setup_wifi() {
  delay(10);
  WiFi.mode(WIFI_STA);
  WiFi.begin(ssid, password);
  Serial.println("Conectando a WiFi...");
}

void check_mqtt() {
  if (WiFi.status() != WL_CONNECTED) return;

  if (!client.connected()) {
    unsigned long now = millis();
    if (now - lastMqttTry > 5000) {
      lastMqttTry = now;
      String clientId = "ESP32-HMI-";
      clientId += String(random(0xffff), HEX);

      if (client.connect(clientId.c_str())) {
        client.subscribe("red/control_breaker");
        tft.fillRect(250, 4, 65, 14, TFT_NAVY);
        tft.setTextColor(TFT_GREEN, TFT_NAVY);
        tft.setTextSize(1);
        tft.setCursor(252, 7);
        tft.print("MQTT: OK");
      } else {
        tft.fillRect(250, 4, 65, 14, TFT_NAVY);
        tft.setTextColor(TFT_RED, TFT_NAVY);
        tft.setTextSize(1);
        tft.setCursor(252, 7);
        tft.print("MQTT: ERR");
      }
    }
  } else {
    client.loop();
  }
}

// ==================== MEDIDAS RMS (50 Hz) =========================
float medirVoltajeRMS(bool aplicarUmbral) {
  unsigned long startTime = millis();
  double sumSquared = 0.0;
  int samples = 0;

  while (millis() - startTime < RMS_WINDOW_MS) {
    float raw = (float)analogRead(VOLTAGE_PIN);
    float acSignal = raw - voltageZeroOffset;
    sumSquared += (double)acSignal * (double)acSignal;
    samples++;
  }

  if (samples == 0) return 0.0f;

  float rmsRaw = sqrt(sumSquared / samples);
  float voltsADC = (rmsRaw / (float)ADC_MAX) * ADC_REF;
  float vCalibrado = voltsADC * VOLTAGE_BASE_GAIN * voltageCalibration;

  if (aplicarUmbral && vCalibrado < VOLTAGE_DEADBAND_V) {
    return 0.0f;
  }
  return vCalibrado;
}

float medirCorrienteRMS(bool aplicarUmbral) {
  unsigned long startTime = millis();
  double sumSquared = 0.0;
  int samples = 0;

  while (millis() - startTime < RMS_WINDOW_MS) {
    float raw = (float)analogRead(CURRENT_PIN);
    float acSignal = raw - currentZeroOffset;
    sumSquared += (double)acSignal * (double)acSignal;
    samples++;
  }

  if (samples == 0) return 0.0f;

  float rmsRaw = sqrt(sumSquared / samples);
  float voltageInPin = (rmsRaw / (float)ADC_MAX) * ADC_REF;
  float iCalibrado = (voltageInPin / ACS_SENSITIVITY) * currentCalibration;

  if (aplicarUmbral && iCalibrado < CURRENT_DEADBAND_A) {
    return 0.0f;
  }
  return iCalibrado;
}

// ================= WIDGET BARRA ANALOGICA =================
void drawBarGraph(int x, int y, int w, int h, float val, float minVal, float maxVal, uint16_t color) {
  tft.drawRect(x, y, w, h, TFT_WHITE);
  int fillWidth = map(constrain((int)val, (int)minVal, (int)maxVal), (int)minVal, (int)maxVal, 0, w - 4);
  tft.fillRect(x + 2, y + 2, fillWidth, h - 4, color);
  tft.fillRect(x + 2 + fillWidth, y + 2, (w - 4) - fillWidth, h - 4, TFT_BLACK);
}

// ================= ESTRUCTURA HMI / SCADA ESTATICA ======================
void drawSCADAStaticUI() {
  tft.fillScreen(TFT_BLACK);

  // 1. TOP BAR
  tft.fillRect(0, 0, 320, 24, TFT_NAVY);
  tft.drawFastHLine(0, 24, 320, TFT_BLUE);
  tft.setTextColor(TFT_WHITE, TFT_NAVY);
  tft.setTextSize(1);
  tft.setCursor(6, 8);
  tft.print("PANEL HMI - LINEA 1 [220V/50Hz]");

  // 2. PANEL VOLTAJE
  tft.drawRoundRect(4, 28, 154, 95, 4, TFT_DARKGREY);
  tft.setTextColor(TFT_CYAN, TFT_BLACK);
  tft.setCursor(10, 34);
  tft.print("TENSION DE RED");

  // 3. PANEL CORRIENTE
  tft.drawRoundRect(162, 28, 154, 95, 4, TFT_DARKGREY);
  tft.setTextColor(TFT_YELLOW, TFT_BLACK);
  tft.setCursor(168, 34);
  tft.print("CORRIENTE CARGA");

  // 4. PANEL POTENCIA & ENERGIA
  tft.drawRoundRect(4, 126, 312, 58, 4, TFT_DARKGREY);
  tft.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  tft.setCursor(10, 132); tft.print("POTENCIA:");
  tft.setCursor(168, 132); tft.print("ENERGIA:");

  // 5. REGISTRO DE HISTORICOS / PEAK
  tft.drawRoundRect(4, 187, 312, 42, 4, TFT_DARKGREY);
  tft.setTextColor(TFT_SILVER, TFT_BLACK);
  tft.setCursor(10, 192);
  tft.print("VALORES MAXIMOS REGISTRADOS");

  // 6. FOOTER
  tft.fillRect(0, 232, 320, 8, TFT_DARKGREY);
}

// ================= DATO DINAMICO / REFRESCO HMI ======================
void updateSCADADynamicUI() {
  heartbeatState = !heartbeatState;
  tft.fillCircle(310, 12, 3, heartbeatState ? TFT_GREEN : TFT_BLACK);

  // --- TENSION ---
  tft.setTextSize(3);
  uint16_t colorV = (voltageRMS > 250.0 || (voltageRMS > 0 && voltageRMS < 200.0)) ? TFT_RED : TFT_GREEN;
  tft.setTextColor(colorV, TFT_BLACK);
  tft.setCursor(10, 50);
  tft.printf("%5.1f", voltageRMS);
  tft.setTextSize(1);
  tft.print(" V");

  drawBarGraph(10, 85, 142, 12, voltageRMS, 0, 300, colorV);

  // --- CORRIENTE ---
  tft.setTextSize(3);
  uint16_t colorI = (currentRMS > 10.0) ? TFT_RED : TFT_YELLOW;
  tft.setTextColor(colorI, TFT_BLACK);
  tft.setCursor(168, 50);
  tft.printf("%5.2f", currentRMS);
  tft.setTextSize(1);
  tft.print(" A");

  drawBarGraph(168, 85, 142, 12, currentRMS, 0, 15, colorI);

  // --- POTENCIA Y ENERGIA ---
  tft.setTextSize(2);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, 148);
  tft.printf("%4.0f W ", powerW);

  tft.setTextColor(TFT_GREENYELLOW, TFT_BLACK);
  tft.setCursor(168, 148);
  tft.printf("%6.3f kWh", energyKWh);

  // --- HISTORICOS / MAXIMOS ---
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(10, 210);
  tft.printf("V.MAX: %.1fV", maxVoltage);
  tft.setCursor(120, 210);
  tft.printf("V.MIN: %.1fV", minVoltage == 99999.0 ? 0.0 : minVoltage);
  tft.setCursor(230, 210);
  tft.printf("I.MAX: %.2fA", maxCurrent);

  // --- ALARMAS / ESTADO CONTACTOR ---
  bool oV = voltageRMS > 250.0;
  bool uV = (voltageRMS > 0 && voltageRMS < 200.0);
  bool oC = currentRMS > 10.0;

  if (!breakerEnabled) {
    tft.fillRect(0, 230, 320, 10, TFT_MAROON);
    tft.setTextColor(TFT_WHITE, TFT_MAROON);
    tft.setTextSize(1);
    tft.setCursor(82, 231);
    tft.print(" CONTACTOR ABIERTO (MQTT) ");
  } else if (oV || uV || oC) {
    tft.fillRect(0, 230, 320, 10, TFT_RED);
    tft.setTextColor(TFT_WHITE, TFT_RED);
    tft.setTextSize(1);
    tft.setCursor(85, 231);
    if (oV) tft.print(" ALARMA: SOBRETENSION ");
    else if (uV) tft.print(" ALARMA: BAJA TENSION ");
    else tft.print(" ALARMA: SOBRECORRIENTE ");
  } else {
    tft.fillRect(0, 230, 320, 10, TFT_DARKGREEN);
    tft.setTextColor(TFT_WHITE, TFT_DARKGREEN);
    tft.setTextSize(1);
    tft.setCursor(110, 231);
    tft.print(" ESTADO: NORMAL ");
  }
}

// ========================== SETUP =========================
void setup() {
  Serial.begin(115200);

  analogSetPinAttenuation(VOLTAGE_PIN, ADC_11db);
  analogSetPinAttenuation(CURRENT_PIN, ADC_11db);
  analogReadResolution(12);

  pinMode(VOLTAGE_PIN, INPUT);
  pinMode(CURRENT_PIN, INPUT);

  tft.init();
  tft.setRotation(1);
  drawSCADAStaticUI();

  delay(300);
  voltageZeroOffset = calibrarOffsetADC(VOLTAGE_PIN, 1000);
  currentZeroOffset = calibrarOffsetADC(CURRENT_PIN, 1000);

  Serial.print("Offset calibrado G34 (V): ");
  Serial.println(voltageZeroOffset, 2);
  Serial.print("Offset calibrado G35 (I): ");
  Serial.println(currentZeroOffset, 2);

  setup_wifi();
  client.setServer(mqtt_server, mqtt_port);
  client.setCallback(mqttCallback);

  lastEnergyMillis = millis();
}

// =========================== LOOP ========================
void loop() {
  check_mqtt();

  float lecturaSinUmbralV = medirVoltajeRMS(false);
  actualizarCalibracion220V(lecturaSinUmbralV);

  float newVoltage = medirVoltajeRMS(true);
  float newCurrent = breakerEnabled ? medirCorrienteRMS(true) : 0.0f;

  voltageRMS = aplicarFiltroConCeroRapido(voltageRMS, newVoltage, !firstSampleTaken);
  currentRMS = aplicarFiltroConCeroRapido(currentRMS, newCurrent, !firstSampleTaken);
  firstSampleTaken = true;

  powerW = (!breakerEnabled || voltageRMS == 0.0f || currentRMS == 0.0f) ? 0.0f : (voltageRMS * currentRMS);

  if (voltageRMS > maxVoltage) maxVoltage = voltageRMS;
  if (voltageRMS > 0 && voltageRMS < minVoltage) minVoltage = voltageRMS;
  if (currentRMS > maxCurrent) maxCurrent = currentRMS;

  unsigned long now = millis();
  float hours = (now - lastEnergyMillis) / 3600000.0;
  energyKWh += (powerW * hours) / 1000.0;
  lastEnergyMillis = now;

  Serial.print("BRK: "); Serial.print(breakerEnabled ? "ON" : "OFF");
  Serial.print(" | V_RMS: "); Serial.print(voltageRMS, 1);
  Serial.print(" V (kV="); Serial.print(voltageCalibration, 3);
  Serial.print(")  ||  I_RMS: "); Serial.print(currentRMS, 2);
  Serial.print(" A  ||  Power: "); Serial.print(powerW, 1);
  Serial.println(" W");

  if (now - lastScreenMillis >= 500) {
    updateSCADADynamicUI();
    lastScreenMillis = now;
  }

  if (client.connected() && (now - lastMqttPublish >= mqttInterval)) {
    lastMqttPublish = now;
    char buffer[16];

    snprintf(buffer, sizeof(buffer), "%.1f", voltageRMS);
    client.publish("red/voltaje", buffer);

    snprintf(buffer, sizeof(buffer), "%.2f", currentRMS);
    client.publish("red/corriente", buffer);

    snprintf(buffer, sizeof(buffer), "%.1f", powerW);
    client.publish("red/potencia", buffer);

    snprintf(buffer, sizeof(buffer), "%.4f", energyKWh);
    client.publish("red/energia", buffer);

    float freqOut = (voltageRMS > 0.0f) ? NOMINAL_FREQ_HZ : 0.0f;
    snprintf(buffer, sizeof(buffer), "%.1f", freqOut);
    client.publish("red/frecuencia", buffer);

    snprintf(buffer, sizeof(buffer), "%.2f", POWER_FACTOR_REF);
    client.publish("red/fp", buffer);
  }

  delay(10);
}