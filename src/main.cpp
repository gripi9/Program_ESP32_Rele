#include <Arduino.h>
#include <AsyncMqttClient.h>
#include <WiFi.h>
#include <ArduinoJson.h>


const char* ssid = "SSID";
const char* heslo = "Wi-Fi heslo";

const char* mqtt_user = "user";
const char* mqtt_heslo = "heslo";

const int vystupPinRele1 = 21;
const int vystupPinRele2 = 33;
const int vystupPinRele3 = 23;

bool pinAktivni_casovacAktivni1 = false;
bool pinAktivni_casovacAktivni2 = false;
bool pinAktivni_casovacAktivni3 = false;

unsigned long casSepnuti1 = 0;
unsigned long celkovyCasZapnut1 = 10000; // 10 sekund
unsigned long celkovyCasZapnut2 = 10000; // 10 sekund
unsigned long celkovyCasZapnut3 = 10000; // 10 sekund
unsigned long casSepnuti2 = 0;
unsigned long casSepnuti3 = 0;

#define mqtt_adresa (192,168,68,57); 
#define mqtt_port 1883;

IPAddress server (192,168,68,57);
String prijataZprava = "";

WiFiClient wifiClient;
AsyncMqttClient mqttClient;
TimerHandle_t mqttReconnectTimer;

// fce pro MQTT zprávy, které se odesílají při zapnutí a vypnutí relé
void mqtt_zprava_rele1_zapnuto()
{
  String zprava = "{\"ventil\": 1}";
  mqttClient.publish("ventil", 2, false, zprava.c_str());
}

void mqtt_zprava_rele1_vypnuto()
{
  String zprava = "{\"ventil\": 0}";
  mqttClient.publish("ventil", 2, false, zprava.c_str());
}

void mqtt_zprava_rele2_zapnuto()
{
  String zprava = "{\"ventil2\": 1}";
  mqttClient.publish("ventil", 2, false, zprava.c_str());
}

void mqtt_zprava_rele2_vypnuto()
{
  String zprava = "{\"ventil2\": 0}";
  mqttClient.publish("ventil", 2, false, zprava.c_str());
}

void mqtt_zprava_rele3_zapnuto()
{
  String zprava = "{\"ventil3\": 1}";
  mqttClient.publish("ventil", 2, false, zprava.c_str());
}

void mqtt_zprava_rele3_vypnuto()
{
  String zprava = "{\"ventil3\": 0}";
  mqttClient.publish("ventil", 2, false, zprava.c_str());
}


void OutputEsp(const char* jsonPrvek, int prijataZprava) {
  // porovnání zda téma může ovládat ESP32
  if (strcmp(jsonPrvek, "zavlaha1") == 0) {  // podmínka se splní, pokud je jsonPrvek = zavlaha1
      if (prijataZprava == 1) { //bool hodnota pro zapnutí relé
        if (!pinAktivni_casovacAktivni1) { // podmínka co omezuje opětovné sepnutí, pokud je relé již sepnuté
          digitalWrite(vystupPinRele1, LOW); // relé se zapne (LOW je aktivní stav relé)
          mqtt_zprava_rele1_zapnuto(); // odešle MQTT zprávu o zapnutí relé
          casSepnuti1 = millis(); // aktuální čas sepnutí relé, pro porovnávání doby sepnutí
          pinAktivni_casovacAktivni1 = true; // sepne časovač, ten pak nepřijme další zprávy o zapnutí relé, dokud je relé aktivní
        }
      }
      else if (prijataZprava == 0) { // bool pro vypnutí relé
        pinAktivni_casovacAktivni1 = false; // uvolní příjem pro další zprávy
        mqtt_zprava_rele1_vypnuto(); // odešle MQTT zprávu o vypnutí relé
        digitalWrite(vystupPinRele1, HIGH); // vypne relé (HIGH je neaktivní stav relé)
      }
}
  if (strcmp(jsonPrvek, "zavlaha2") == 0) {  
      if (prijataZprava == 1) {
        if (!pinAktivni_casovacAktivni2) {
          Serial.println("rele2 zapnuto");
          digitalWrite(vystupPinRele2, LOW);
          mqtt_zprava_rele2_zapnuto();
          casSepnuti2 = millis();
          pinAktivni_casovacAktivni2 = true;
        }
      }
      else if (prijataZprava == 0) {
        pinAktivni_casovacAktivni2 = false;
        digitalWrite(vystupPinRele2, HIGH);
        mqtt_zprava_rele2_vypnuto();
      }
  }
  if (strcmp(jsonPrvek, "zavlaha3") == 0) {  
      if (prijataZprava == 1) {
        if (!pinAktivni_casovacAktivni3) {
          digitalWrite(vystupPinRele3, LOW);
          mqtt_zprava_rele3_zapnuto();
          casSepnuti3 = millis();
          pinAktivni_casovacAktivni3 = true;
        }
      }
      else if (prijataZprava == 0) {
        pinAktivni_casovacAktivni3 = false;
        digitalWrite(vystupPinRele3, HIGH);
        mqtt_zprava_rele3_vypnuto();
      }
  }
}

void callback(char* topic, char* payload, AsyncMqttClientMessageProperties properties, size_t length, size_t index, size_t total) {
  prijataZprava = "";
  JsonDocument prijataZpravaJson;
  DeserializationError error = deserializeJson(prijataZpravaJson, payload, length); // převede přijatou MQTT zprávu z JSON na objekt JsonDocument
  if (error) {
    return;
  }

  const char* zavlahy[] = {"zavlaha1", "zavlaha2", "zavlaha3"}; // pole pro ovládání jednotlivých relé
  for (int i = 0; i < 3; i++) {
    if (prijataZpravaJson[zavlahy[i]].is<int>()) {
      int prijatyPrikaz = prijataZpravaJson[zavlahy[i]];
      OutputEsp(zavlahy[i], prijatyPrikaz); // volá fci, která dle klíče a hodnoty ovládá relé
    }
  }

  const char* casZavlahy[] = {"cas_zavlaha1", "cas_zavlaha2", "cas_zavlaha3"}; // pole pro nastavení času sepnnutí relé
  for (int i = 0; i < 3; i++) {
    if (prijataZpravaJson[casZavlahy[i]].is<int>()) {
      int prijatyCas = prijataZpravaJson[casZavlahy[i]];
      if (i == 0) {
        celkovyCasZapnut1 = prijatyCas * 1000;
      } else if (i == 1) {
        celkovyCasZapnut2 = prijatyCas * 1000;
      } else if (i == 2) {
        celkovyCasZapnut3 = prijatyCas * 1000;
      }
    }
  }
}



void mqtt_pripojeni(bool sessionPresent)
{
  mqttClient.subscribe("ESP_ovladani", 2); // po připojení k MQTT se ESP přihlásí k tématu ESP_ovladani
}

void mqtt_odpojeni(AsyncMqttClientDisconnectReason reason)
{
  xTimerStart(mqttReconnectTimer, 0); // při odpojení od MQTT se spustí časovač, který se pokouší o znovupřipojení
}

void wifi_propojeni(WiFiEvent_t event, WiFiEventInfo_t info)
{
  if (event == ARDUINO_EVENT_WIFI_STA_GOT_IP) { // po připojení k WiFi se ESP připojí k MQTT
    mqttClient.connect();
  }
}

void wifi_odpojeni(WiFiEvent_t event, WiFiEventInfo_t info)
{
  if (event == ARDUINO_EVENT_WIFI_STA_DISCONNECTED) { // po odpojení od WiFi se zastaví časovač pro připojení k MQTT, aby zbytečně nezatěžoval
    xTimerStop(mqttReconnectTimer, 0);
    WiFi.begin(ssid, heslo); // pokuus o znovupřipojení k WiFi
  }
}


void setup() {
  Serial.begin(115200);
  // nastavení výstupních pinů pro ovládání relé
  pinMode(vystupPinRele1, OUTPUT); 
  pinMode(vystupPinRele2, OUTPUT); 
  pinMode(vystupPinRele3, OUTPUT); 
  // nastavení výchozího stavu, relé je vypnuté při HIGH
  digitalWrite(vystupPinRele1, HIGH);
  digitalWrite(vystupPinRele2, HIGH);
  digitalWrite(vystupPinRele3, HIGH);

  WiFi.onEvent(wifi_propojeni); // potom co nastane připojení k WiFi, tak se ESP připojí k MQTT
  WiFi.onEvent(wifi_odpojeni); //  pokud nastane odpojení od WiFi, tak se ESP pokusí znovu připojit
  WiFi.begin(ssid, heslo); // připojení k WiFi

  // nastavení MQTT časovače pro znovupřipojení, pokud nastane odpojení od MQTT brokera
  mqttReconnectTimer = xTimerCreate("mqttReconnectTimer", pdMS_TO_TICKS(2000), pdFALSE, nullptr, [](TimerHandle_t) {
    Serial.println("Zkouším se připojit k MQTT serveru...");
    mqttClient.connect();
  });

  // údaje pro připojení k MQTT
  mqttClient.setCredentials(mqtt_user, mqtt_heslo);
  mqttClient.setServer(server, 1883);
  mqttClient.onConnect(mqtt_pripojeni);
  mqttClient.onDisconnect(mqtt_odpojeni);
  mqttClient.onMessage(callback);
  
}


void loop() {

  if (pinAktivni_casovacAktivni1 && (millis() - casSepnuti1 >= celkovyCasZapnut1)) {
    digitalWrite(vystupPinRele1, HIGH);
    pinAktivni_casovacAktivni1 = false;
    mqtt_zprava_rele1_vypnuto();
  }

  if (pinAktivni_casovacAktivni2 && (millis() - casSepnuti2 >= celkovyCasZapnut2)) {
    digitalWrite(vystupPinRele2, HIGH);
    pinAktivni_casovacAktivni2 = false;
    mqtt_zprava_rele2_vypnuto();
  }

  if (pinAktivni_casovacAktivni3 && (millis() - casSepnuti3 >= celkovyCasZapnut3)) {
    digitalWrite(vystupPinRele3, HIGH);
    pinAktivni_casovacAktivni3 = false;
    mqtt_zprava_rele3_vypnuto();
  }

}


  
  