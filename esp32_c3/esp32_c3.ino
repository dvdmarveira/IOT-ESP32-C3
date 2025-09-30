#include <WiFi.h>
#include <HTTPClient.h>
#include <DHT.h>
#include <ArduinoJson.h>

// ========== CONFIGURAÇÕES ==========
// WiFi
const char* ssid = "WIFI";
const char* password = "SENHA";

// API
const char* apiURL = "http://localhost:5000/api";
const char* postEndpoint = "/leituras";
const char* getEndpoint = "/thresholds";

// Pinos
#define DHTPIN 4
#define LDRPIN 2
#define LED_PIN 5

// Sensor DHT11
#define DHTTYPE DHT11
DHT dht(DHTPIN, DHTTYPE);

// ========== THRESHOLDS (VALORES PADRÃO LOCAIS) ==========
float tempMax = 28.0;      // Temperatura máxima (°C)
float umidMin = 40.0;      // Umidade mínima (%)
int luzMin = 300;          // Luminosidade mínima (0-4095)

// ========== VARIÁVEIS GLOBAIS ==========
unsigned long ultimoEnvio = 0;
unsigned long ultimaBusca = 0;
const unsigned long intervaloEnvio = 10000;      // Envia dados a cada 10s
const unsigned long intervaloBusca = 60000;      // Busca thresholds a cada 1min

bool ledEstado = false;

// ========== SETUP ==========
void setup() {
  Serial.begin(115200);
  delay(1000);
  
  // Inicializa pinos
  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);
  
  // Inicializa DHT11
  dht.begin();
  
  // Conecta ao WiFi
  conectarWiFi();
  
  Serial.println("\n========== SISTEMA INICIADO ==========");
}

// ========== LOOP PRINCIPAL ==========
void loop() {
  unsigned long agora = millis();
  
  // 1. LÊ OS SENSORES
  float temperatura = dht.readTemperature();
  float umidade = dht.readHumidity();
  int luminosidade = analogRead(LDRPIN);
  
  // Verifica se leituras são válidas
  if (isnan(temperatura) || isnan(umidade)) {
    Serial.println("Erro ao ler DHT11!");
    delay(2000);
    return;
  }
  
  // 2. REGRA LOCAL (DECISÃO RÁPIDA, SEM INTERNET)
  bool deveLigar = aplicarRegraLocal(temperatura, umidade, luminosidade);
  acionarAtuador(deveLigar);
  
  // 3. ENVIA DADOS PARA API (POST)
  if (agora - ultimoEnvio >= intervaloEnvio) {
    enviarDadosAPI(temperatura, umidade, luminosidade, ledEstado);
    ultimoEnvio = agora;
  }
  
  // 4. BUSCA THRESHOLDS ATUALIZADOS DA API (GET)
  if (agora - ultimaBusca >= intervaloBusca) {
    buscarThresholdsAPI();
    ultimaBusca = agora;
  }
  
  // Aguarda antes da próxima leitura
  delay(2000);
}

// ========== FUNÇÕES ==========

// Conecta ao WiFi
void conectarWiFi() {
  Serial.print("Conectando ao WiFi");
  WiFi.begin(ssid, password);
  
  int tentativas = 0;
  while (WiFi.status() != WL_CONNECTED && tentativas < 20) {
    delay(500);
    Serial.print(".");
    tentativas++;
  }
  
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("\nWiFi conectado!");
    Serial.print("IP: ");
    Serial.println(WiFi.localIP());
  } else {
    Serial.println("\nFalha na conexão WiFi. Usando modo offline.");
  }
}

// REGRA LOCAL: Decide se deve acionar atuador
bool aplicarRegraLocal(float temp, float umid, int luz) {
  Serial.println("\n--- REGRA LOCAL ---");
  Serial.printf("Temp: %.1f°C | Umid: %.1f%% | Luz: %d\n", temp, umid, luz);
  Serial.printf("Limites: Temp>%.1f | Umid<%.1f | Luz<%d\n", 
                tempMax, umidMin, luzMin);
  
  // Verifica as condições (OR lógico)
  bool condicao1 = temp > tempMax;
  bool condicao2 = umid < umidMin;
  bool condicao3 = luz < luzMin;
  
  if (condicao1) Serial.println("⚠️ Temperatura ALTA!");
  if (condicao2) Serial.println("⚠️ Umidade BAIXA!");
  if (condicao3) Serial.println("⚠️ Luminosidade BAIXA!");
  
  return (condicao1 || condicao2 || condicao3);
}

// Aciona LED/Relé
void acionarAtuador(bool ligar) {
  if (ligar != ledEstado) {
    ledEstado = ligar;
    digitalWrite(LED_PIN, ligar ? HIGH : LOW);
    Serial.printf("🔴 LED: %s\n", ligar ? "LIGADO" : "DESLIGADO");
  }
}

// ENVIA DADOS PARA API (POST)
void enviarDadosAPI(float temp, float umid, int luz, bool ledOn) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi desconectado. Dados não enviados.");
    return;
  }
  
  HTTPClient http;
  String url = String(apiURL) + postEndpoint;
  
  http.begin(url);
  http.addHeader("Content-Type", "application/json");
  
  // Cria JSON com os dados
  StaticJsonDocument<256> doc;
  doc["temperatura"] = temp;
  doc["umidade"] = umid;
  doc["luminosidade"] = luz;
  doc["led_ativo"] = ledOn;
  doc["timestamp"] = millis() / 1000;
  
  String jsonString;
  serializeJson(doc, jsonString);
  
  // Envia POST
  Serial.println("\n📤 Enviando para API...");
  int httpCode = http.POST(jsonString);
  
  if (httpCode > 0) {
    Serial.printf("✅ Resposta API: %d\n", httpCode);
    if (httpCode == 200 || httpCode == 201) {
      String resposta = http.getString();
      Serial.println("Resposta: " + resposta);
    }
  } else {
    Serial.printf("❌ Erro no envio: %s\n", http.errorToString(httpCode).c_str());
  }
  
  http.end();
}

// BUSCA THRESHOLDS DA API (GET)
void buscarThresholdsAPI() {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("❌ WiFi desconectado. Usando thresholds locais.");
    return;
  }
  
  HTTPClient http;
  String url = String(apiURL) + getEndpoint;
  
  http.begin(url);
  Serial.println("\n📥 Buscando thresholds da API...");
  int httpCode = http.GET();
  
  if (httpCode == 200) {
    String payload = http.getString();
    Serial.println("✅ Thresholds recebidos!");
    
    // Parse do JSON
    StaticJsonDocument<256> doc;
    DeserializationError error = deserializeJson(doc, payload);
    
    if (!error) {
      // ATUALIZA THRESHOLDS LOCAIS
      if (doc.containsKey("temp_max")) tempMax = doc["temp_max"];
      if (doc.containsKey("umid_min")) umidMin = doc["umid_min"];
      if (doc.containsKey("luz_min")) luzMin = doc["luz_min"];
      
      Serial.printf("Novos limites: Temp=%.1f | Umid=%.1f | Luz=%d\n", 
                    tempMax, umidMin, luzMin);
    } else {
      Serial.println("❌ Erro ao parsear JSON");
    }
  } else {
    Serial.printf("❌ Erro na busca: %d (usando valores padrão)\n", httpCode);
  }
  
  http.end();
}