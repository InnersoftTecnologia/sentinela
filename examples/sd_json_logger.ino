/*
 * Exemplo: Sistema de Log com SD Card e JSON
 * Projeto: Sentinela - Sistema de Monitoramento de Energia
 * Data: 22 de novembro de 2025
 * 
 * Este exemplo demonstra como:
 * - Gravar eventos em JSON no SD Card
 * - Ler eventos do SD Card
 * - Organizar arquivos por data
 * - Fazer backup de configuração
 */

#include <SD.h>
#include <SPI.h>
#include <ArduinoJson.h>

// Configuração do pino CS do SD Card (Ethernet Shield W5500)
const int SD_CS_PIN = 4;

// ============ CLASSE EVENTLOGGER ============

class EventLogger {
private:
    String getDataAtual() {
        // TODO: Implementar com RTC ou NTP
        // Por enquanto, retorna data fixa
        return "2025-11-22";
    }
    
    String getHoraAtual() {
        // TODO: Implementar com RTC ou NTP
        // Por enquanto, retorna hora simulada
        unsigned long segundos = millis() / 1000;
        int horas = (segundos / 3600) % 24;
        int minutos = (segundos / 60) % 60;
        int segs = segundos % 60;
        
        char buffer[9];
        sprintf(buffer, "%02d:%02d:%02d", horas, minutos, segs);
        return String(buffer);
    }
    
public:
    bool iniciar() {
        Serial.print(F("[SD] Inicializando SD Card... "));
        if (!SD.begin(SD_CS_PIN)) {
            Serial.println(F("FALHOU"));
            return false;
        }
        Serial.println(F("OK"));
        return true;
    }
    
    // Gravar evento simples (append mode - mais rápido)
    void logarEventoSimples(String tipo, String descricao) {
        String arquivo = "eventos_" + getDataAtual() + ".log";
        
        File file = SD.open(arquivo, FILE_WRITE);
        if (!file) {
            Serial.println(F("[ERRO] Não foi possível abrir arquivo de log"));
            return;
        }
        
        // Criar JSON simples
        StaticJsonDocument<256> doc;
        doc["hora"] = getHoraAtual();
        doc["tipo"] = tipo;
        doc["descricao"] = descricao;
        doc["timestamp"] = millis();
        
        // Serializar e escrever
        serializeJson(doc, file);
        file.println(); // Nova linha para cada evento
        
        file.close();
        Serial.print(F("[LOG] Evento gravado: "));
        Serial.println(tipo);
    }
    
    // Gravar evento em array JSON (estruturado)
    void logarEventoArray(String tipo, String descricao, int duracao = 0) {
        String arquivo = "eventos/" + getDataAtual() + ".json";
        
        // Ler arquivo existente
        String conteudo = "";
        File fileRead = SD.open(arquivo, FILE_READ);
        if (fileRead) {
            while (fileRead.available()) {
                conteudo += (char)fileRead.read();
            }
            fileRead.close();
        }
        
        // Parsear JSON existente ou criar novo
        StaticJsonDocument<2048> doc;
        if (conteudo.length() > 0) {
            DeserializationError error = deserializeJson(doc, conteudo);
            if (error) {
                Serial.print(F("[AVISO] Erro ao parsear JSON: "));
                Serial.println(error.c_str());
                // Criar novo documento
                doc.clear();
            }
        }
        
        // Inicializar estrutura se necessário
        if (!doc.containsKey("data")) {
            doc["data"] = getDataAtual();
            doc["eventos"] = JsonArray();
        }
        
        // Adicionar novo evento
        JsonArray eventos = doc["eventos"].to<JsonArray>();
        JsonObject novoEvento = eventos.createNestedObject();
        novoEvento["hora"] = getHoraAtual();
        novoEvento["tipo"] = tipo;
        novoEvento["descricao"] = descricao;
        novoEvento["timestamp"] = millis();
        if (duracao > 0) {
            novoEvento["duracao_segundos"] = duracao;
        }
        
        // Atualizar estatísticas
        doc["total_eventos"] = eventos.size();
        
        // Reescrever arquivo
        File fileWrite = SD.open(arquivo, FILE_WRITE);
        if (fileWrite) {
            serializeJsonPretty(doc, fileWrite);
            fileWrite.close();
            Serial.print(F("[LOG] Evento adicionado ao array: "));
            Serial.println(tipo);
        } else {
            Serial.println(F("[ERRO] Não foi possível escrever arquivo"));
        }
    }
    
    // Ler eventos do dia
    void lerEventosDoDia(String data) {
        String arquivo = "eventos/" + data + ".json";
        
        File file = SD.open(arquivo, FILE_READ);
        if (!file) {
            Serial.print(F("[INFO] Arquivo não encontrado: "));
            Serial.println(arquivo);
            return;
        }
        
        String conteudo = "";
        while (file.available()) {
            conteudo += (char)file.read();
        }
        file.close();
        
        // Parsear JSON
        StaticJsonDocument<2048> doc;
        DeserializationError error = deserializeJson(doc, conteudo);
        if (error) {
            Serial.print(F("[ERRO] Erro ao parsear JSON: "));
            Serial.println(error.c_str());
            return;
        }
        
        // Exibir eventos
        Serial.println(F("\n=== EVENTOS DO DIA ==="));
        Serial.print(F("Data: "));
        Serial.println(doc["data"].as<String>());
        Serial.print(F("Total de eventos: "));
        Serial.println(doc["total_eventos"].as<int>());
        Serial.println();
        
        JsonArray eventos = doc["eventos"];
        int idx = 1;
        for (JsonObject evento : eventos) {
            Serial.print(F("["));
            Serial.print(idx++);
            Serial.print(F("] "));
            Serial.print(evento["hora"].as<String>());
            Serial.print(F(" - "));
            Serial.print(evento["tipo"].as<String>());
            Serial.print(F(": "));
            Serial.println(evento["descricao"].as<String>());
        }
        Serial.println();
    }
    
    // Fazer backup de configuração
    void fazerBackupConfig(String jsonConfig) {
        String arquivo = "backup/config_" + getDataAtual() + "_" + String(millis()) + ".json";
        
        File file = SD.open(arquivo, FILE_WRITE);
        if (file) {
            file.print(jsonConfig);
            file.close();
            Serial.println(F("[BACKUP] Configuração salva no SD Card"));
        } else {
            Serial.println(F("[ERRO] Não foi possível criar backup"));
        }
    }
};

// ============ INSTÂNCIA GLOBAL ============

EventLogger logger;

// ============ SETUP ============

void setup() {
    Serial.begin(9600);
    while (!Serial) {
        ; // Aguardar Serial
    }
    
    delay(2000);
    
    Serial.println(F("\n\n================================================"));
    Serial.println(F("  EXEMPLO: SD Card + JSON Logger"));
    Serial.println(F("  Projeto: Sentinela"));
    Serial.println(F("================================================"));
    Serial.println();
    
    // Inicializar SD Card
    if (!logger.iniciar()) {
        Serial.println(F("[ERRO] SD Card não inicializado!"));
        Serial.println(F("Verifique:"));
        Serial.println(F("  1. SD Card inserido"));
        Serial.println(F("  2. Formato FAT32"));
        Serial.println(F("  3. Pino CS correto (4)"));
        while (1) {
            delay(1000);
        }
    }
    
    Serial.println();
    Serial.println(F("=== TESTE 1: Log Simples ==="));
    logger.logarEventoSimples("queda_rede", "Rede elétrica caiu");
    delay(1000);
    
    Serial.println();
    Serial.println(F("=== TESTE 2: Log em Array ==="));
    logger.logarEventoArray("queda_rede", "Rede elétrica caiu", 45);
    delay(1000);
    logger.logarEventoArray("restauracao", "Rede elétrica restaurada", 0);
    delay(1000);
    logger.logarEventoArray("queda_nobreak", "Nobreak caiu", 10);
    
    Serial.println();
    Serial.println(F("=== TESTE 3: Ler Eventos ==="));
    logger.lerEventosDoDia("2025-11-22");
    
    Serial.println();
    Serial.println(F("=== TESTE 4: Backup de Config ==="));
    String configJson = "{\"ip\":\"10.10.10.17\",\"empresa\":\"Clinica\"}";
    logger.fazerBackupConfig(configJson);
    
    Serial.println();
    Serial.println(F("================================================"));
    Serial.println(F("TESTES CONCLUÍDOS!"));
    Serial.println(F("================================================"));
}

// ============ LOOP ============

void loop() {
    // Exemplo: Logar evento a cada 10 segundos
    static unsigned long ultimoLog = 0;
    
    if (millis() - ultimoLog > 10000) {
        logger.logarEventoSimples("heartbeat", "Sistema operacional");
        ultimoLog = millis();
    }
    
    delay(100);
}

