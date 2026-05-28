// ============================================================
// ESP32-C3 + DHT11 → MQTT (Home Assistant)
// v2 — com reconexão automática de WiFi e MQTT
// ============================================================

#include <WiFi.h>
#include <PubSubClient.h>
#include <DHTesp.h>
#include <ArduinoOTA.h>
//#include "senhas.h"

// ------- CONFIGURAÇÕES — edite aqui -------
const char* WIFI_SSID     = "SUA_REDE_WIFI";
const char* WIFI_PASSWORD = "SUA_SENHA_WIFI";

const char* MQTT_BROKER = "homeassistant.local";
const int MQTT_PORT = 1883;
const char* MQTT_USER     = "mqtt_user";
const char* MQTT_PASSWORD = "mqtt_pass";

const char* TOPIC_TEMP = "casa/sala/temperatura";
const char* TOPIC_HUMID = "casa/sala/umidade";
const char* TOPIC_COM_VENT = "casa/sala/vent/set";
const char* TOPIC_EST_VENT = "casa/sala/vent/estado";
const char* TOPIC_COM_AQ = "casa/sala/aq/set";
const char* TOPIC_EST_AQ = "casa/sala/aq/estado";

const char* CLIENT_ID = "esp32c3-sala";
const char* OTA_HOSTNAME = "esp32c3-sala";
const char* OTA_PASSWORD = "sua_senha_ota"; //

const int DHT_PIN = 4;
const long INTERVAL_MS = 10000;  // intervalo de publicação
const long RECONECT_MS = 5000;   // intervalo entre tentativas de reconexão

const char* DISCOVERY_TEMP = "homeassistant/sensor/esp32c3_sala/temperatura/config";
const char* DISCOVERY_HUMID = "homeassistant/sensor/esp32c3_sala/umidade/config";
const char* DISCOVERY_VENT = "homeassistant/switch/vent_sala/config";
const char* DISCOVERY_AQ = "homeassistant/switch/aq_sala/config";

#define VENT_PIN 1
#define VENT_LIGADO LOW
#define VENT_DESLIGADO HIGH

#define AQ_PIN 0
#define AQ_LIGADO LOW
#define AQ_DESLIGADO HIGH

// ------------------------------------------

DHTesp dht;
WiFiClient wifiClient;
PubSubClient mqtt(wifiClient);

unsigned long lastPublish = 0;
unsigned long lastReconect = 0;

// ------- Verifica e reconecta o WiFi (sem bloquear o loop) -------
void verificarWifi() {
  if (WiFi.status() == WL_CONNECTED) return;  // tudo certo, sai

  unsigned long agora = millis();
  if (agora - lastReconect < RECONECT_MS) return;  // aguarda intervalo
  lastReconect = agora;

  Serial.println("WiFi desconectado! Tentando reconectar...");
  WiFi.disconnect();
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  // Aguarda até 8s sem bloquear outras tarefas
  unsigned long inicio = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - inicio < 8000) {
    delay(200);
    Serial.print(".");
  }

  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi reconectado! IP: " + WiFi.localIP().toString());
  } else {
    Serial.println("\nFalhou. Tentará novamente em breve.");
  }
}

// ------- Verifica e reconecta o MQTT (sem bloquear o loop) -------
void verificarMQTT() {
  if (!mqtt.connected()) {
    unsigned long agora = millis();
    if (agora - lastReconect < RECONECT_MS) return;
    lastReconect = agora;

    Serial.print("Reconectando ao MQTT...");
    if (mqtt.connect(CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
      mqtt.subscribe(TOPIC_COM_VENT);
      mqtt.publish(TOPIC_EST_VENT, "OFF", true);  // estado inicial
      mqtt.subscribe(TOPIC_COM_AQ);
      mqtt.publish(TOPIC_EST_AQ, "OFF", true);  // estado inicial
      Serial.println(" ok!");
    } else {
      Serial.print(" falhou. rc=");
      Serial.println(mqtt.state());
    }
  }
}

// Registra os tópicos no Home Assistant
void publicarDiscovery() {
  // --- Temperatura ---
  String payloadTemp = R"({
    "name": "Temperatura Sala",
    "state_topic": "casa/sala/temperatura",
    "unit_of_measurement": "°C",
    "device_class": "temperature",
    "unique_id": "esp32c3_sala_temp",
    "suggested_area": "Sala"
  })";

  mqtt.setBufferSize(512);                                  // payload do discovery é maior que o padrão
  mqtt.publish(DISCOVERY_TEMP, payloadTemp.c_str(), true);  // true = retained!

  // --- Umidade ---
  String payloadHumid = R"({
    "name": "Umidade Sala",
    "state_topic": "casa/sala/umidade",
    "unit_of_measurement": "%",
    "device_class": "humidity",
    "unique_id": "esp32c3_sala_humid",
    "suggested_area": "Sala de estar"
  })";

  mqtt.publish(DISCOVERY_HUMID, payloadHumid.c_str(), true);  // true = retained!

  // --- Ventilador ---
  String payloadVent = R"({
    "name": "Ventilador Sala",
    "command_topic": "casa/sala/vent/set",
    "state_topic": "casa/sala/vent/estado",
    "payload_on": "ON",
    "payload_off": "OFF",
    "unique_id": "vent_sala_01",
    "suggested_area": "Sala de estar"
  })";

  mqtt.publish(DISCOVERY_VENT, payloadVent.c_str(), true);  // true = retained!

  // --- Aquecedor ---
  String payloadAq = R"({
    "name": "Aquecedor Sala",
    "command_topic": "casa/sala/aq/set",
    "state_topic": "casa/sala/aq/estado",
    "payload_on": "ON",
    "payload_off": "OFF",
    "unique_id": "aq_sala_01",
    "suggested_area": "Sala de estar"
  })";

  mqtt.publish(DISCOVERY_AQ, payloadAq.c_str(), true);  // true = retained!

  Serial.println("MQTT Discovery publicado!");
}

// ------- Callback — recebe comandos do HA -------
void callback(char* topic, byte* payload, unsigned int length) {
  String msg = "";
  for (int i = 0; i < length; i++) msg += (char)payload[i];

  if (strcmp(topic, TOPIC_COM_VENT) == 0) {
    if (msg == "ON") {
      digitalWrite(VENT_PIN, VENT_LIGADO);
      mqtt.publish(TOPIC_EST_VENT, "ON", true);
      Serial.println("Ventilador LIGADO");
    } else {
      digitalWrite(VENT_PIN, VENT_DESLIGADO);
      mqtt.publish(TOPIC_EST_VENT, "OFF", true);
      Serial.println("Ventilador DESLIGADO");
    }
  }

  if (strcmp(topic, TOPIC_COM_AQ) == 0) {
    if (msg == "ON") {
      digitalWrite(AQ_PIN, AQ_LIGADO);
      mqtt.publish(TOPIC_EST_AQ, "ON", true);
      Serial.println("Aquecedor LIGADO");
    } else {
      digitalWrite(AQ_PIN, AQ_DESLIGADO);
      mqtt.publish(TOPIC_EST_AQ, "OFF", true);
      Serial.println("Aquecedor DESLIGADO");
    }
  }
}

// ------- OTA -------
void configurarOTA() {
  ArduinoOTA.setHostname(OTA_HOSTNAME);
  ArduinoOTA.setPassword(OTA_PASSWORD);

  ArduinoOTA.onStart([]() {
    Serial.println("OTA: iniciando upload...");
  });
  ArduinoOTA.onEnd([]() {
    Serial.println("OTA: concluído! Reiniciando...");
  });
  ArduinoOTA.onProgress([](unsigned int progress, unsigned int total) {
    Serial.printf("OTA: %u%%\r", (progress / (total / 100)));
  });
  ArduinoOTA.onError([](ota_error_t error) {
    Serial.printf("OTA erro: %u\n", error);
  });

  ArduinoOTA.begin();
  Serial.println("OTA pronto em: " + WiFi.localIP().toString());
}

// ------- Setup -------
void setup() {
  Serial.begin(115200);
  dht.setup(DHT_PIN, DHTesp::DHT11);
  pinMode(VENT_PIN, OUTPUT);
  digitalWrite(VENT_PIN, VENT_DESLIGADO);
  pinMode(AQ_PIN, OUTPUT);
  digitalWrite(AQ_PIN, AQ_DESLIGADO);

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Conectando ao WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nConectado! IP: " + WiFi.localIP().toString());

  // OTA — configurar logo após conectar o WiFi
  configurarOTA();

  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setCallback(callback);

  // Conecta e já publica o discovery
  if (mqtt.connect(CLIENT_ID, MQTT_USER, MQTT_PASSWORD)) {
    mqtt.subscribe(TOPIC_COM_VENT);
    mqtt.publish(TOPIC_EST_VENT, "OFF", true);  // estado inicial
    mqtt.subscribe(TOPIC_COM_AQ);
    mqtt.publish(TOPIC_EST_AQ, "OFF", true);  // estado inicial
    publicarDiscovery();
  }
}

// ------- Loop -------
void loop() {
  ArduinoOTA.handle(); // ← sempre primeiro!

  verificarWifi();  // 1º: garante que o WiFi está vivo

  if (WiFi.status() == WL_CONNECTED) {
    verificarMQTT();  // 2º: só tenta MQTT se o WiFi estiver ok
    mqtt.loop();
  }

  unsigned long agora = millis();
  if (agora - lastPublish >= INTERVAL_MS) {
    lastPublish = agora;

    // Só publica se ambas as conexões estiverem ativas
    if (WiFi.status() == WL_CONNECTED && mqtt.connected()) {
      TempAndHumidity dados = dht.getTempAndHumidity();

      if (dht.getStatus() == DHTesp::ERROR_NONE) {
        char bufTemp[8];
        char bufHumid[8];
        dtostrf(dados.temperature, 4, 1, bufTemp);
        dtostrf(dados.humidity, 4, 1, bufHumid);

        mqtt.publish(TOPIC_TEMP, bufTemp);
        mqtt.publish(TOPIC_HUMID, bufHumid);

        Serial.printf("Publicado → Temp: %s°C | Umidade: %s%%\n", bufTemp, bufHumid);
      } else {
        Serial.println("Erro na leitura do DHT11 — pulando publicação");
      }
    } else {
      Serial.println("Sem conexão — publicação adiada.");
    }
  }
}