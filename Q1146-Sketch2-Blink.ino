/*
  Blink

  Turns an LED on for one second, then off for one second, repeatedly.

  Most Arduinos have an on-board LED you can control. On the UNO, MEGA and ZERO
  it is attached to digital pin 13, on MKR1000 on pin 6. LED_BUILTIN is set to
  the correct LED pin independent of which board is used.
  If you want to know what pin the on-board LED is connected to on your Arduino
  model, check the Technical Specs of your board at:
  https://docs.arduino.cc/hardware/

  modified 8 May 2014
  by Scott Fitzgerald
  modified 2 Sep 2016
  by Arturo Guadalupi
  modified 8 Sep 2016
  by Colby Newman

  This example code is in the public domain.

  https://docs.arduino.cc/built-in-examples/basics/Blink/
*/

#include <WiFi.h>
#include <ArduinoOTA.h>
#define LED_BUILTIN 2

const long RECONECT_MS = 5000;   // intervalo entre tentativas de reconexão
unsigned long lastReconect = 0;

// ------- CONFIGURAÇÕES — edite aqui -------
const char* WIFI_SSID     = "StarLinda";
const char* WIFI_PASSWORD = "Glaucia@2000";

const char* OTA_HOSTNAME = "esp32-lab";
const char* OTA_PASSWORD = "1234"; 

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

// the setup function runs once when you press reset or power the board
void setup() {
  Serial.begin(115200);

  // initialize digital pin LED_BUILTIN as an output.
  pinMode(LED_BUILTIN, OUTPUT);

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
}

// the loop function runs over and over again forever
void loop() {
  ArduinoOTA.handle(); // ← sempre primeiro!

  verificarWifi();  // 1º: garante que o WiFi está vivo

  digitalWrite(LED_BUILTIN, HIGH);  // change state of the LED by setting the pin to the HIGH voltage level
  delay(200);                      // wait for a second
  //digitalWrite(LED_BUILTIN, LOW);   // change state of the LED by setting the pin to the LOW voltage level
  //delay(200);                      // wait for a second
}
