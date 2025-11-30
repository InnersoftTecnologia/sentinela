/*
 * SENTINELA - Gerenciador de Configuração via Serial + EEPROM
 * Projeto: Sistema de Monitoramento de Energia
 * Data: 22 de novembro de 2025
 *
 * Este sketch permite configurar via Serial Monitor:
 * - Rede (DHCP ou IP Estático)
 * - Contatos WhatsApp (até 5)
 * - API/Webhook
 * - Intervalo de Heartbeat
 *
 * Todas as configurações são salvas na EEPROM com validação CRC16
 */

#include <EEPROM.h>
#include <U8glib.h>
#include <Ethernet.h>
#include <EthernetUdp.h>
#include <SPI.h>

// ============ CONFIGURAÇÕES ============

#define CONFIG_VERSION 3  // Versão 3: adicionado campo whatsappEnabled
#define EEPROM_START_ADDR 0
#define MAX_CONTACTS 5

// Display ST7920
U8GLIB_ST7920_128X64_1X u8g(6, 5, 4);  // E=6, RW=5, RS=4

// ============ PINOS DOS SENSORES DE ENERGIA ============
#define PIN_REDE_CONCESSIONARIA A1      // Sensor: Rede da concessionária (analógico, 5V entrada)
#define PIN_NOBREAK_SAIDA A2            // Sensor: Saída do nobreak (analógico, 5V entrada)
#define PIN_BATERIA_VOLTAGEM A0         // Sensor: Tensão das baterias (analógico, 24V entrada)
#define ENERGIA_THRESHOLD_ON 600        // Threshold ADC para detectar presença de tensão (histerese: subir)
#define ENERGIA_THRESHOLD_OFF 300       // Threshold ADC para detectar ausência de tensão (histerese: descer)
#define ENERGIA_FILTER_SAMPLES 5        // Número de amostras para média móvel (filtro)

// ============ CONFIGURAÇÕES DE DEBOUNCE ============
#define DEBOUNCE_DELAY 2000             // 2 segundos de debounce (evitar falsos positivos)
#define SAMPLE_INTERVAL 100             // Ler sensores a cada 100ms

// ============ ESTRUTURAS DE DADOS ============

struct Contact {
    char phone[12];     // 11 dígitos + null (DDD+9+número, ex: 87991130207)
    char name[51];      // 50 caracteres + null
    // Nota: Sistema converte automaticamente para WhatsApp (remove o 9: 558791130207@c.us)
};

struct NetworkConfig {
    bool useDHCP;       // true = DHCP, false = Estático
    byte ip[4];
    byte subnet[4];
    byte gateway[4];
    byte dns[4];
};

struct SentinelaConfig {
    char magic[5];                  // "SENT" + null
    uint16_t version;               // Versão da config
    NetworkConfig network;          // Configuração de rede (17 bytes)
    Contact contacts[MAX_CONTACTS]; // 5 contatos (315 bytes)
    char webhookUrl[129];           // URL do webhook/WAHA (128 + null)
    char apiKey[65];                // Chave da API (64 + null)
    char wahaSession[21];           // Session do WAHA (20 + null) - ex: "default"
    bool whatsappEnabled;           // Flag para habilitar/desabilitar envio WhatsApp (1 byte)
    unsigned long heartbeatInterval; // Intervalo em ms (4 bytes)
    int8_t timezoneOffset;          // Offset do fuso horário (UTC-3 = -3) (1 byte)
    char empresaCpfCnpj[19];        // CPF ou CNPJ (18 + null)
    char empresaNome[101];          // Nome ou Razão Social (100 + null)
    uint16_t crc;                   // CRC16 para validação
};

// Configuração global
SentinelaConfig config;
bool configLoaded = false;
bool configChanged = false;

// Variáveis para visualização no display
bool viewMode = false;        // Modo de visualização ativo
int viewScreen = 0;           // Tela atual (0-4)
unsigned long lastViewUpdate = 0;
const unsigned long VIEW_SCROLL_DELAY = 3000; // 3 segundos por tela

// Variáveis para modo de apresentação
bool presentationMode = true;  // Modo de apresentação ativo (clínica/Innersoft)
int presentationScreen = 0;     // 0 = Clínica, 1 = Innersoft
unsigned long lastPresentationUpdate = 0;
const unsigned long PRESENTATION_DELAY = 4000; // 4 segundos por tela

// Servidor HTTP
EthernetServer server(80);
const char* HTTP_PASSWORD = "sentinel@2560";

// Cliente NTP
EthernetUDP Udp;
const int NTP_PACKET_SIZE = 48;
byte packetBuffer[NTP_PACKET_SIZE];
// Servidor NTP do Google (IP fixo - mais confiável)
IPAddress timeServer(216, 239, 35, 0); // time.google.com
const unsigned int localPort = 8888;

// Variáveis de tempo
unsigned long epochTime = 0;        // Timestamp Unix atual
unsigned long lastNTPUpdate = 0;     // Última atualização NTP
unsigned long lastTimeSync = 0;     // Última sincronização bem-sucedida
const unsigned long NTP_UPDATE_INTERVAL = 30000; // 30 segundos
bool ntpSynced = false;

// Variáveis de status de rede
enum NetworkStatus {
    NET_DISCONNECTED,  // Sem link físico
    NET_NO_INTERNET,   // Link OK mas sem internet
    NET_CONNECTED      // Link OK e internet OK
};
NetworkStatus networkStatus = NET_DISCONNECTED;
unsigned long lastNetworkCheck = 0;
const unsigned long NETWORK_CHECK_INTERVAL = 30000; // 30 segundos
bool hasLink = false;
bool hasInternet = false;

// ============ VARIÁVEIS DE MONITORAMENTO DE ENERGIA ============
bool redeConcessionariaAtual = false;   // Estado atual da rede
bool redeConcessionariaAnterior = false; // Estado anterior (para detectar mudanças)
bool nobreakSaidaAtual = false;         // Estado atual do nobreak
bool nobreakSaidaAnterior = false;       // Estado anterior (para detectar mudanças)

unsigned long lastRedeChange = 0;        // Timestamp da última mudança na rede
unsigned long lastNobreakChange = 0;     // Timestamp da última mudança no nobreak
unsigned long lastSensorRead = 0;        // Última leitura dos sensores

// Filtros de média móvel para sensores de energia
int redeFilterBuffer[ENERGIA_FILTER_SAMPLES] = {0};
int nobreakFilterBuffer[ENERGIA_FILTER_SAMPLES] = {0};
int redeFilterIndex = 0;
int nobreakFilterIndex = 0;
bool redeFilterInitialized = false;
bool nobreakFilterInitialized = false;
bool sistemaInicializado = false;       // Flag para evitar notificações na inicialização
unsigned long tempoInicializacao = 0;    // Timestamp do início da inicialização

// Contadores de eventos
unsigned long redeQuedas = 0;            // Total de quedas da rede
unsigned long redeRestauracoes = 0;      // Total de restaurações da rede
unsigned long nobreakQuedas = 0;          // Total de quedas do nobreak
unsigned long nobreakRestauracoes = 0;   // Total de restaurações do nobreak

// ============ VARIÁVEIS DE MONITORAMENTO DE BATERIA ============
float tensaoBateria = 0.0;               // Tensão atual da bateria (V)
char tensaoBateriaStr[8] = "0.0";        // Tensão da bateria em string (ex: "21.8")
bool bateriaConectada = false;           // Sensor de bateria conectado?
unsigned long lastBateriaRead = 0;       // Última leitura da bateria
const unsigned long BATERIA_READ_INTERVAL = 1000; // Ler bateria a cada 1 segundo
bool primeiraLeituraBateria = true;      // Flag para forçar primeira leitura
unsigned long lastBateriaChange = 0;     // Timestamp da última mudança de status
unsigned long lastBateriaCriticaNotification = 0; // Timestamp da última notificação de bateria crítica
unsigned long lastBateriaFracaNotification = 0; // Timestamp da última notificação de bateria fraca
const unsigned long BATERIA_CRITICA_NOTIFICATION_INTERVAL = 1800000; // Notificar a cada 30 minutos (1800000ms) quando crítica
const unsigned long BATERIA_FRACA_NOTIFICATION_INTERVAL = 1800000; // Notificar a cada 30 minutos (1800000ms) quando fraca

// Níveis de bateria (para 24V nominal)
#define BATERIA_CRITICA 20.0             // Abaixo de 20V = crítica
#define BATERIA_FRACA 22.0               // Abaixo de 22V = fraca
#define BATERIA_BOA 23.0                 // Acima de 23V = boa
#define BATERIA_COMPLETA 26.0            // Acima de 26V = completa/carregando

// Estados da bateria
enum BateriaStatus {
    BAT_DESCONECTADA,   // Sensor não conectado
    BAT_CRITICA,        // < 20V
    BAT_FRACA,          // 20-22V
    BAT_BOA,            // 22-26V
    BAT_COMPLETA        // > 26V
};

BateriaStatus statusBateria = BAT_DESCONECTADA;     // Status atual da bateria
BateriaStatus statusBateriaAnterior = BAT_DESCONECTADA; // Status anterior (para detectar mudanças)

// ============ FUNÇÕES CRC16 ============

uint16_t calculateCRC16(const uint8_t* data, size_t length) {
    uint16_t crc = 0xFFFF;

    for (size_t i = 0; i < length; i++) {
        crc ^= data[i];
        for (uint8_t j = 0; j < 8; j++) {
            if (crc & 0x0001) {
                crc = (crc >> 1) ^ 0xA001;
            } else {
                crc >>= 1;
            }
        }
    }

    return crc;
}

// ============ FUNÇÕES EEPROM ============

void saveConfigToEEPROM() {
    Serial.println(F("\n[SAVE] Salvando configuração na EEPROM..."));

    // Calcular CRC (excluindo o próprio campo CRC)
    size_t dataSize = sizeof(SentinelaConfig) - sizeof(uint16_t);
    config.crc = calculateCRC16((uint8_t*)&config, dataSize);

    // Gravar na EEPROM
    EEPROM.put(EEPROM_START_ADDR, config);

    Serial.print(F("[INFO] Bytes gravados: "));
    Serial.println(sizeof(SentinelaConfig));
    Serial.print(F("[INFO] CRC calculado: 0x"));
    Serial.println(config.crc, HEX);
    Serial.println(F("[OK] Configuração salva com sucesso!"));

    configChanged = false;
}

bool loadConfigFromEEPROM() {
    Serial.println(F("\n[LOAD] Carregando configuração da EEPROM..."));

    EEPROM.get(EEPROM_START_ADDR, config);

    // Verificar magic number
    if (strcmp(config.magic, "SENT") != 0) {
        Serial.println(F("[ERRO] Magic number inválido!"));
        Serial.print(F("[INFO] Esperado: SENT, Encontrado: "));
        Serial.println(config.magic);
        return false;
    }

    // Verificar versão
    if (config.version != CONFIG_VERSION) {
        Serial.println(F("[AVISO] Versão da configuração diferente!"));
        Serial.print(F("[INFO] Config: v"));
        Serial.print(config.version);
        Serial.print(F(", Esperado: v"));
        Serial.println(CONFIG_VERSION);

        // Se versão antiga, aplicar migração
        if (config.version < CONFIG_VERSION) {
            Serial.println(F("[INFO] Configuração desatualizada. Aplicando migração..."));
            
            // Migração da versão 1 para 2: adicionar wahaSession se não existir
            if (config.version == 1) {
                // Verificar se wahaSession está vazio (config antiga não tinha esse campo)
                if (strlen(config.wahaSession) == 0) {
                    strcpy(config.wahaSession, "default");
                    Serial.println(F("[MIGRAÇÃO] Campo wahaSession adicionado com valor 'default'"));
                }
                config.version = 2;
                configChanged = true;
            }
            
            // Migração da versão 2 para 3: adicionar whatsappEnabled
            if (config.version == 2) {
                config.whatsappEnabled = false;  // Desabilitado por padrão
                Serial.println(F("[MIGRAÇÃO] Campo whatsappEnabled adicionado (desabilitado por padrão)"));
                config.version = CONFIG_VERSION;
                configChanged = true;
                Serial.println(F("[MIGRAÇÃO] Configuração migrada para versão 3"));
                // O CRC será recalculado e salvo depois, quando saveConfig() for chamado
                return true;
            }
            
            // Para outras versões futuras, resetar
            return false;  // Vai usar setDefaultConfig()
        }
    }

    // Verificar CRC
    size_t dataSize = sizeof(SentinelaConfig) - sizeof(uint16_t);
    uint16_t calculatedCRC = calculateCRC16((uint8_t*)&config, dataSize);

    if (calculatedCRC != config.crc) {
        Serial.println(F("[ERRO] CRC inválido!"));
        Serial.print(F("[INFO] Esperado: 0x"));
        Serial.print(config.crc, HEX);
        Serial.print(F(", Calculado: 0x"));
        Serial.println(calculatedCRC, HEX);
        return false;
    }

    // Validar e corrigir timezone (corrigir bug do valor 89)
    if (config.timezoneOffset < -12 || config.timezoneOffset > 14) {
        Serial.println(F("[AVISO] Timezone inválido detectado, corrigindo para padrão (UTC-3)"));
        config.timezoneOffset = -3;
    }
    
    // Garantir que campos de empresa estejam inicializados se vazios
    if (strlen(config.empresaCpfCnpj) == 0) {
        config.empresaCpfCnpj[0] = '\0';
    }
    if (strlen(config.empresaNome) == 0) {
        config.empresaNome[0] = '\0';
    }

    Serial.println(F("[OK] Configuração carregada com sucesso!"));
    Serial.print(F("[INFO] Versão: "));
    Serial.println(config.version);
    Serial.print(F("[INFO] CRC: 0x"));
    Serial.println(config.crc, HEX);

    return true;
}

void setDefaultConfig() {
    Serial.println(F("\n[DEFAULT] Configurando valores padrão..."));

    // Magic e versão
    strcpy(config.magic, "SENT");
    config.version = CONFIG_VERSION;

    // Rede - IP Estático por padrão (sem servidor DHCP disponível)
    config.network.useDHCP = false;
    config.network.ip[0] = 192;
    config.network.ip[1] = 168;
    config.network.ip[2] = 1;
    config.network.ip[3] = 100;

    config.network.subnet[0] = 255;
    config.network.subnet[1] = 255;
    config.network.subnet[2] = 255;
    config.network.subnet[3] = 0;

    config.network.gateway[0] = 192;
    config.network.gateway[1] = 168;
    config.network.gateway[2] = 1;
    config.network.gateway[3] = 1;

    config.network.dns[0] = 8;
    config.network.dns[1] = 8;
    config.network.dns[2] = 8;
    config.network.dns[3] = 8;

    // Limpar contatos
    for (int i = 0; i < MAX_CONTACTS; i++) {
        config.contacts[i].phone[0] = '\0';
        config.contacts[i].name[0] = '\0';
    }

    // Webhook e API
    strcpy(config.webhookUrl, "http://chatfacil.net.br:3000/api/sendText");
    strcpy(config.apiKey, "innersoft2025_waha_api_key_secure");
    strcpy(config.wahaSession, "default");
    config.whatsappEnabled = false;  // Desabilitado por padrão (habilitar manualmente)

    // Heartbeat: 5 minutos (300000 ms)
    config.heartbeatInterval = 300000;
    
    // Timezone: UTC-3 (Brasília)
    config.timezoneOffset = -3;
    
    // Dados da empresa
    strcpy(config.empresaCpfCnpj, "");
    strcpy(config.empresaNome, "");

    Serial.println(F("[OK] Configuração padrão aplicada!"));
    configChanged = true;
}

// ============ FUNÇÕES DE EXIBIÇÃO ============

void printCurrentConfig() {
    Serial.println(F(""));
    Serial.println(F("╔══════════════════════════════════════════════════╗"));
    Serial.println(F("║    📋 CONFIGURAÇÃO ATUAL - SENTINELA             ║"));
    Serial.println(F("╠══════════════════════════════════════════════════╣"));
    
    // Status EEPROM
    Serial.print(F("║ STATUS: "));
    if (configLoaded) {
        Serial.print(F("✓ Carregado da EEPROM"));
        int len = 30;
        for (int i = len; i < 46; i++) Serial.print(' ');
        Serial.println(F("║"));
    } else {
        Serial.print(F("⚠ Configuração Padrão"));
        int len = 25;
        for (int i = len; i < 46; i++) Serial.print(' ');
        Serial.println(F("║"));
    }
    Serial.println(F("║                                               ║"));

    // Rede
    Serial.println(F("║ 🌐 REDE:                                      ║"));
    Serial.print(F("║   Modo: "));
    Serial.println(config.network.useDHCP ? F("DHCP                              ║") : F("IP Estático                       ║"));

    if (!config.network.useDHCP) {
        Serial.print(F("║   IP:       "));
        for (int i = 0; i < 4; i++) {
            Serial.print(config.network.ip[i]);
            if (i < 3) Serial.print('.');
        }
        Serial.println(F("                      ║"));

        Serial.print(F("║   Subnet:   "));
        for (int i = 0; i < 4; i++) {
            Serial.print(config.network.subnet[i]);
            if (i < 3) Serial.print('.');
        }
        Serial.println(F("                  ║"));

        Serial.print(F("║   Gateway:  "));
        for (int i = 0; i < 4; i++) {
            Serial.print(config.network.gateway[i]);
            if (i < 3) Serial.print('.');
        }
        Serial.println(F("                      ║"));

        Serial.print(F("║   DNS:      "));
        for (int i = 0; i < 4; i++) {
            Serial.print(config.network.dns[i]);
            if (i < 3) Serial.print('.');
        }
        Serial.println(F("                          ║"));
    }

    Serial.println(F("║                                               ║"));

    // Contatos
    Serial.println(F("║ 📱 CONTATOS WHATSAPP:                         ║"));
    bool hasContacts = false;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) {
            hasContacts = true;
            Serial.print(F("║   ["));
            Serial.print(i + 1);
            Serial.print(F("] "));
            Serial.print(config.contacts[i].phone);
            Serial.print(F(" - "));
            Serial.print(config.contacts[i].name);

            // Preencher com espaços até 45 chars
            int len = strlen(config.contacts[i].phone) + strlen(config.contacts[i].name) + 9;
            for (int j = len; j < 45; j++) Serial.print(' ');
            Serial.println(F("║"));
        }
    }
    if (!hasContacts) {
        Serial.println(F("║   Nenhum contato cadastrado                   ║"));
    }

    Serial.println(F("║                                               ║"));

    // API
    Serial.println(F("║ 🔗 API/WEBHOOK:                              ║"));
    Serial.print(F("║   WhatsApp: "));
    if (config.whatsappEnabled) {
        Serial.println(F("HABILITADO ✅                          ║"));
    } else {
        Serial.println(F("DESABILITADO ❌                        ║"));
    }
    Serial.print(F("║   URL: "));
    Serial.print(config.webhookUrl);
    int len = strlen(config.webhookUrl) + 9;
    for (int i = len; i < 46; i++) Serial.print(' ');
    Serial.println(F("║"));

    Serial.print(F("║   Key: "));
    if (strlen(config.apiKey) > 0) {
        Serial.print(F("**********"));
        for (int i = 19; i < 46; i++) Serial.print(' ');
    } else {
        Serial.print(F("(não configurada)"));
        for (int i = 26; i < 46; i++) Serial.print(' ');
    }
    Serial.println(F("║"));

    Serial.println(F("║                                               ║"));

    // Heartbeat
    Serial.println(F("║ 💓 HEARTBEAT:                                 ║"));
    unsigned long intervalSec = config.heartbeatInterval / 1000;
    Serial.print(F("║   Intervalo: "));
    Serial.print(intervalSec);
    Serial.print(F(" segundos"));
    
    // Mostrar também em minutos/horas se aplicável
    if (intervalSec >= 3600) {
        unsigned long hours = intervalSec / 3600;
        Serial.print(F(" ("));
        Serial.print(hours);
        Serial.print(F("h)"));
    } else if (intervalSec >= 60) {
        unsigned long minutes = intervalSec / 60;
        Serial.print(F(" ("));
        Serial.print(minutes);
        Serial.print(F("min)"));
    }
    
    len = 17 + String(intervalSec).length();
    if (intervalSec >= 3600) len += 5;
    else if (intervalSec >= 60) len += 6;
    for (int i = len; i < 46; i++) Serial.print(' ');
    Serial.println(F("║"));
    
    // Estatísticas
    Serial.println(F("║                                               ║"));
    Serial.println(F("║ 📊 ESTATÍSTICAS:                             ║"));
    int contactCount = 0;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) contactCount++;
    }
    Serial.print(F("║   Contatos cadastrados: "));
    Serial.print(contactCount);
    Serial.print(F("/"));
    Serial.print(MAX_CONTACTS);
    len = 28 + String(contactCount).length() + String(MAX_CONTACTS).length();
    for (int i = len; i < 46; i++) Serial.print(' ');
    Serial.println(F("║"));
    
    bool apiConfigured = (strlen(config.webhookUrl) > 0 && strlen(config.apiKey) > 0);
    Serial.print(F("║   API configurada: "));
    Serial.print(apiConfigured ? F("Sim") : F("Não"));
    len = 23 + (apiConfigured ? 3 : 3);
    for (int i = len; i < 46; i++) Serial.print(' ');
    Serial.println(F("║"));

    Serial.println(F("╚════════════════════════════════════════════════╝"));
    Serial.println();
}

void showMenu() {    
    Serial.println(F("╔══════════════════════════════════════════════════╗"));
    Serial.println(F("║     SENTINELA - Configuração v1.0                ║"));
    Serial.println(F("╠══════════════════════════════════════════════════╣"));
    Serial.println(F("║                                                  ║"));
    Serial.println(F("║  [1] Configurar Rede                             ║"));
    Serial.println(F("║  [2] Configurar Contatos WhatsApp                ║"));
    Serial.println(F("║  [3] Configurar API/Webhook                      ║"));
    Serial.println(F("║  [4] Configurar Heartbeat                        ║"));
    Serial.println(F("║  [Z] Configurar Fuso Horário                      ║"));
    Serial.println(F("║  [5] Ver Configuração Atual                      ║"));
    Serial.println(F("║  [6] Salvar na EEPROM                            ║"));
    Serial.println(F("║  [7] Carregar da EEPROM                          ║"));
    Serial.println(F("║  [8] Reset para Padrões                          ║"));
    Serial.println(F("║  [9] Listar Contatos                             ║"));
    Serial.println(F("║  [W] Habilitar/Desabilitar WhatsApp              ║"));
    Serial.println(F("║  [T] Testar Envio WhatsApp                        ║"));
    Serial.println(F("║  [V] Visualizar no Display                       ║"));
    Serial.println(F("║  [P] Modo Apresentacao (Clinica/Innersoft)      ║"));
    Serial.println(F("║  [X] Reiniciar Sistema                           ║"));
    Serial.println(F("║  [R] Reset de Fábrica (Apagar EEPROM)            ║"));
    Serial.println(F("║  [0] Sair                                        ║"));
    Serial.println(F("║                                                  ║"));
    Serial.println(F("╚══════════════════════════════════════════════════╝"));
    Serial.println();
    Serial.print(F("Escolha uma opção: "));
}

// ============ FUNÇÕES DE ENTRADA ============

String readLine() {
    String input = "";
    unsigned long timeout = millis() + 10000; // Timeout de 10 segundos
    
    while (millis() < timeout) {
        if (Serial.available()) {
            char c = Serial.read();
            if (c == '\n' || c == '\r') {
                if (input.length() > 0) break;
            } else {
                input += c;
            }
            timeout = millis() + 10000; // Resetar timeout a cada caractere recebido
        }
        delay(10); // Pequeno delay para não sobrecarregar
    }
    
    // Se timeout, retornar string vazia ou o que foi coletado
    return input;
}

void configureNetwork() {
    Serial.println(F("\n=== CONFIGURAÇÃO DE REDE ===\n"));

    // Escolher modo
    Serial.println(F("Modo de rede:"));
    Serial.println(F("  [1] DHCP (automático)"));
    Serial.println(F("  [2] IP Estático"));
    Serial.print(F("\nEscolha: "));

    String choice = readLine();
    Serial.println(choice);

    if (choice == "1") {
        config.network.useDHCP = true;
        Serial.println(F("[OK] Modo DHCP configurado!"));
        configChanged = true;

    } else if (choice == "2") {
        config.network.useDHCP = false;

        // IP
        Serial.print(F("\nIP estático (ex: 192.168.1.100): "));
        String ipStr = readLine();
        Serial.println(ipStr);
        sscanf(ipStr.c_str(), "%hhu.%hhu.%hhu.%hhu",
               &config.network.ip[0], &config.network.ip[1],
               &config.network.ip[2], &config.network.ip[3]);

        // Subnet
        Serial.print(F("Subnet (ex: 255.255.255.0): "));
        String subnetStr = readLine();
        Serial.println(subnetStr);
        sscanf(subnetStr.c_str(), "%hhu.%hhu.%hhu.%hhu",
               &config.network.subnet[0], &config.network.subnet[1],
               &config.network.subnet[2], &config.network.subnet[3]);

        // Gateway
        Serial.print(F("Gateway (ex: 192.168.1.1): "));
        String gwStr = readLine();
        Serial.println(gwStr);
        sscanf(gwStr.c_str(), "%hhu.%hhu.%hhu.%hhu",
               &config.network.gateway[0], &config.network.gateway[1],
               &config.network.gateway[2], &config.network.gateway[3]);

        // DNS
        Serial.print(F("DNS (ex: 8.8.8.8): "));
        String dnsStr = readLine();
        Serial.println(dnsStr);
        sscanf(dnsStr.c_str(), "%hhu.%hhu.%hhu.%hhu",
               &config.network.dns[0], &config.network.dns[1],
               &config.network.dns[2], &config.network.dns[3]);

        Serial.println(F("\n[OK] IP Estático configurado!"));
        configChanged = true;

    } else {
        Serial.println(F("[ERRO] Opção inválida!"));
    }
}

void configureContacts() {
    Serial.println(F("\n=== CONFIGURAÇÃO DE CONTATOS WHATSAPP ===\n"));

    // Mostrar contatos atuais
    Serial.println(F("Contatos atuais:"));
    for (int i = 0; i < MAX_CONTACTS; i++) {
        Serial.print(F("  ["));
        Serial.print(i + 1);
        Serial.print(F("] "));
        if (strlen(config.contacts[i].phone) > 0) {
            Serial.print(config.contacts[i].phone);
            Serial.print(F(" - "));
            Serial.println(config.contacts[i].name);
        } else {
            Serial.println(F("(vazio)"));
        }
    }

    Serial.println(F("\nAções:"));
    Serial.println(F("  [1-5] Editar contato"));
    Serial.println(F("  [0] Voltar"));
    Serial.print(F("\nEscolha: "));

    String choice = readLine();
    Serial.println(choice);

    int contactNum = choice.toInt();
    if (contactNum >= 1 && contactNum <= MAX_CONTACTS) {
        int idx = contactNum - 1;

        Serial.print(F("\nTelefone (11 dígitos, ex: 87991130207): "));
        String phone = readLine();
        Serial.println(phone);

        if (phone.length() == 11) {
            phone.toCharArray(config.contacts[idx].phone, 12);

            Serial.print(F("Nome (até 50 caracteres): "));
            String name = readLine();
            Serial.println(name);

            if (name.length() <= 50) {
                name.toCharArray(config.contacts[idx].name, 51);
                Serial.println(F("\n[OK] Contato salvo!"));
                configChanged = true;
            } else {
                Serial.println(F("\n[ERRO] Nome muito longo!"));
            }
        } else {
            Serial.println(F("\n[ERRO] Telefone deve ter 11 dígitos!"));
        }
    }
}

void configureAPI() {
    Serial.println(F("\n=== CONFIGURAÇÃO DE API/WEBHOOK WAHA ===\n"));

    Serial.print(F("URL do Webhook/WAHA (até 128 chars): "));
    String url = readLine();
    Serial.println(url);

    if (url.length() <= 128) {
        url.toCharArray(config.webhookUrl, 129);

        Serial.print(F("API Key / X-API-Key (até 64 chars): "));
        String key = readLine();
        Serial.println(F("***"));  // Não mostra a chave

        if (key.length() <= 64) {
            key.toCharArray(config.apiKey, 65);

            Serial.print(F("Session WAHA (até 20 chars, Enter para 'default'): "));
            String session = readLine();
            Serial.println(session);

            // Se vazio, usar "default"
            if (session.length() == 0) {
                strcpy(config.wahaSession, "default");
                Serial.println(F("[INFO] Usando session padrão: 'default'"));
            } else if (session.length() <= 20) {
                session.toCharArray(config.wahaSession, 21);
            } else {
                Serial.println(F("\n[ERRO] Session muito longa! Usando 'default'"));
                strcpy(config.wahaSession, "default");
            }
            
            Serial.println(F("\n[OK] API WAHA configurada!"));
            configChanged = true;
        } else {
            Serial.println(F("\n[ERRO] API Key muito longa!"));
        }
    } else {
        Serial.println(F("\n[ERRO] URL muito longa!"));
    }
}

void configureEmpresa() {
    Serial.println(F("\n=== CONFIGURAÇÃO DA EMPRESA ===\n"));
    
    Serial.print(F("CPF/CNPJ atual: "));
    if (strlen(config.empresaCpfCnpj) > 0) {
        Serial.println(config.empresaCpfCnpj);
    } else {
        Serial.println(F("(não configurado)"));
    }
    
    Serial.print(F("Nome/Razão Social atual: "));
    if (strlen(config.empresaNome) > 0) {
        Serial.println(config.empresaNome);
    } else {
        Serial.println(F("(não configurado)"));
    }
    
    Serial.print(F("\nDigite o CPF ou CNPJ (ou Enter para manter): "));
    String cpfCnpj = readLine();
    if (cpfCnpj.length() > 0) {
        cpfCnpj.toCharArray(config.empresaCpfCnpj, sizeof(config.empresaCpfCnpj));
        configChanged = true;
    }
    
    Serial.print(F("Digite o Nome ou Razão Social (ou Enter para manter): "));
    String nome = readLine();
    if (nome.length() > 0) {
        nome.toCharArray(config.empresaNome, sizeof(config.empresaNome));
        configChanged = true;
    }
    
    if (configChanged) {
        Serial.println(F("\n[OK] Dados da empresa atualizados!"));
    }
}

void configureTimezone() {
    Serial.println(F("\n=== CONFIGURAÇÃO DE FUSO HORÁRIO ===\n"));
    
    Serial.print(F("Fuso horário atual: UTC"));
    if (config.timezoneOffset >= 0) Serial.print('+');
    Serial.println(config.timezoneOffset);
    
    Serial.println(F("\nFusos horários do Brasil:"));
    Serial.println(F("  [1] Fernando de Noronha (UTC-2)"));
    Serial.println(F("  [2] Brasília - Horário de Brasília (UTC-3)"));
    Serial.println(F("  [3] Manaus - Amazonas (UTC-4)"));
    Serial.println(F("  [4] Rio Branco - Acre (UTC-5)"));
    
    Serial.print(F("\nEscolha o fuso horário (1-4): "));
    String input = readLine();
    
    int choice = input.toInt();
    int offset = -3; // Padrão Brasília
    
    // Mapear opção para offset (igual ao HTML)
    switch (choice) {
        case 1:
            offset = -2; // Fernando de Noronha (UTC-2)
            break;
        case 2:
            offset = -3; // Brasília (UTC-3)
            break;
        case 3:
            offset = -4; // Manaus (UTC-4)
            break;
        case 4:
            offset = -5; // Rio Branco (UTC-5)
            break;
        default:
            Serial.println(F("\n[ERRO] Opção inválida! Mantendo fuso atual."));
            return;
    }
    
    config.timezoneOffset = offset;
    configChanged = true;
    
    Serial.print(F("\n[OK] Fuso horário configurado para UTC"));
    if (offset >= 0) Serial.print('+');
    Serial.print(offset);
    Serial.print(F(" ("));
    switch (choice) {
        case 1: Serial.print(F("Fernando de Noronha")); break;
        case 2: Serial.print(F("Brasília")); break;
        case 3: Serial.print(F("Manaus")); break;
        case 4: Serial.print(F("Rio Branco")); break;
    }
    Serial.println(F(")"));
    
    // Recalcular epochTime com novo timezone
    if (ntpSynced) {
        // Ajustar epochTime para o novo timezone
        epochTime = epochTime - (config.timezoneOffset * 3600) + (offset * 3600);
    }
}

void configureHeartbeat() {
    Serial.println(F("\n=== CONFIGURAÇÃO DE HEARTBEAT ===\n"));

    Serial.print(F("Intervalo em segundos (ex: 300 = 5 min): "));
    String interval = readLine();
    Serial.println(interval);

    unsigned long seconds = interval.toInt();
    if (seconds > 0 && seconds <= 3600) {  // Max 1 hora
        config.heartbeatInterval = seconds * 1000;
        Serial.print(F("\n[OK] Heartbeat configurado para "));
        Serial.print(seconds);
        Serial.println(F(" segundos!"));
        configChanged = true;
    } else {
        Serial.println(F("\n[ERRO] Valor inválido! Use entre 1 e 3600 segundos."));
    }
}

void toggleWhatsApp() {
    Serial.println(F("\n=== HABILITAR/DESABILITAR WHATSAPP ===\n"));
    
    Serial.print(F("Status atual: "));
    if (config.whatsappEnabled) {
        Serial.println(F("HABILITADO ✅"));
    } else {
        Serial.println(F("DESABILITADO ❌"));
    }
    
    Serial.println();
    Serial.println(F("[1] Habilitar"));
    Serial.println(F("[2] Desabilitar"));
    Serial.print(F("Escolha: "));
    
    String opcao = readLine();
    Serial.println(opcao);
    
    if (opcao == "1") {
        config.whatsappEnabled = true;
        configChanged = true;
        Serial.println(F("\n[OK] WhatsApp HABILITADO!"));
        Serial.println(F("[INFO] Use opção [6] para salvar na EEPROM"));
    } else if (opcao == "2") {
        config.whatsappEnabled = false;
        configChanged = true;
        Serial.println(F("\n[OK] WhatsApp DESABILITADO!"));
        Serial.println(F("[INFO] Use opção [6] para salvar na EEPROM"));
    } else {
        Serial.println(F("\n[ERRO] Opção inválida!"));
    }
}

void listContacts() {
    Serial.println(F("\n╔══════════════════════════════════════════════════╗"));
    Serial.println(F("║         CONTATOS CADASTRADOS                  ║"));
    Serial.println(F("╠══════════════════════════════════════════════════╣"));

    bool hasContacts = false;

    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) {
            hasContacts = true;

            Serial.print(F("║ ["));
            Serial.print(i + 1);
            Serial.print(F("] "));

            // Telefone formatado (XX) XXXXX-XXXX
            char phoneFormatted[16];
            sprintf(phoneFormatted, "(%c%c) %c%c%c%c%c-%c%c%c%c",
                config.contacts[i].phone[0], config.contacts[i].phone[1],
                config.contacts[i].phone[2], config.contacts[i].phone[3],
                config.contacts[i].phone[4], config.contacts[i].phone[5],
                config.contacts[i].phone[6], config.contacts[i].phone[7],
                config.contacts[i].phone[8], config.contacts[i].phone[9],
                config.contacts[i].phone[10]);

            Serial.print(phoneFormatted);
            Serial.println(F("              ║"));

            Serial.print(F("║     "));
            Serial.print(config.contacts[i].name);

            // Preencher espaços até completar a linha
            int len = strlen(config.contacts[i].name) + 5;
            for (int j = len; j < 46; j++) Serial.print(' ');
            Serial.println(F("║"));

            Serial.println(F("║                                               ║"));
        }
    }

    if (!hasContacts) {
        Serial.println(F("║                                               ║"));
        Serial.println(F("║     Nenhum contato cadastrado ainda.          ║"));
        Serial.println(F("║                                               ║"));
        Serial.println(F("║     Use a opção [2] para adicionar            ║"));
        Serial.println(F("║     contatos WhatsApp.                        ║"));
        Serial.println(F("║                                               ║"));
    }

    Serial.println(F("╚═══════════════════════════════════════════════╝"));
    Serial.println();
}

void factoryReset() {
    Serial.println(F("\n╔════════════════════════════════════════════════╗"));
    Serial.println(F("║           ⚠️  RESET DE FÁBRICA  ⚠️            ║"));
    Serial.println(F("╠════════════════════════════════════════════════╣"));
    Serial.println(F("║                                               ║"));
    Serial.println(F("║  ATENÇÃO: Esta ação vai APAGAR TODOS os       ║"));
    Serial.println(F("║  dados da EEPROM de forma PERMANENTE!         ║"));
    Serial.println(F("║                                               ║"));
    Serial.println(F("║  Dados que serão perdidos:                    ║"));
    Serial.println(F("║  - Configurações de rede                      ║"));
    Serial.println(F("║  - Todos os contatos WhatsApp                 ║"));
    Serial.println(F("║  - URL do webhook e API Key                   ║"));
    Serial.println(F("║  - Configuração de heartbeat                  ║"));
    Serial.println(F("║                                               ║"));
    Serial.println(F("╚════════════════════════════════════════════════╝"));
    Serial.println();
    Serial.print(F("Digite 'SIM' para confirmar: "));

    String confirm = readLine();
    Serial.println(confirm);

    if (confirm == "SIM") {
        Serial.println(F("\n[RESET] Apagando EEPROM..."));

        // Apaga toda a área de configuração (539 bytes)
        for (int i = EEPROM_START_ADDR; i < EEPROM_START_ADDR + sizeof(SentinelaConfig); i++) {
            EEPROM.write(i, 0xFF);
        }

        Serial.println(F("[OK] EEPROM apagada com sucesso!"));
        Serial.println(F("[INFO] Aplicando configuração padrão..."));

        setDefaultConfig();
        configLoaded = false;

        Serial.println(F(""));
        Serial.println(F("╔══════════════════════════════════════════════════╗"));
        Serial.println(F("║        RESET DE FÁBRICA CONCLUÍDO                ║"));
        Serial.println(F("╠══════════════════════════════════════════════════╣"));
        Serial.println(F("║                                                  ║"));
        Serial.println(F("║  O dispositivo foi restaurado para os            ║"));
        Serial.println(F("║  valores padrão de fábrica.                      ║"));
        Serial.println(F("║                                                  ║"));
        Serial.println(F("║  Use a opção [6] para salvar a nova              ║"));
        Serial.println(F("║  configuração na EEPROM.                         ║"));
        Serial.println(F("║                                                  ║"));
        Serial.println(F("╚══════════════════════════════════════════════════╝"));

    } else {
        Serial.println(F("\n[INFO] Reset de fábrica cancelado."));
    }
}

void softwareReset() {
    Serial.println(F("\n╔════════════════════════════════════════════════╗"));
    Serial.println(F("║              🔄 REINICIAR SISTEMA              ║"));
    Serial.println(F("╠════════════════════════════════════════════════╣"));
    Serial.println(F("║                                                ║"));
    Serial.println(F("║  O sistema será reiniciado agora.              ║"));
    Serial.println(F("║  Aguarde a inicialização...                    ║"));
    Serial.println(F("║                                                ║"));
    Serial.println(F("╚════════════════════════════════════════════════╝"));
    Serial.println();
    Serial.flush(); // Garante que todas as mensagens sejam enviadas
    delay(1000);

    // Força um reset via watchdog timer
    asm volatile ("  jmp 0");
}

// ============ DISPLAY ============

// Função ShowMessage - Similar ao ShowMessage do Delphi
// Exibe uma caixa de mensagem centralizada com texto em UPPERCASE
// Economiza memória usando um único buffer reutilizável
void showMessage(const char* title, const char* line1, const char* line2 = NULL, const char* line3 = NULL, const char* line4 = NULL) {
    u8g.firstPage();
    do {
        // Calcular largura da caixa (máximo 120 pixels para margens)
        int boxWidth = 120;
        int boxHeight = 50;
        int boxX = (128 - boxWidth) / 2;
        int boxY = (64 - boxHeight) / 2;
        
        // Contar quantas linhas temos
        int lineCount = 1;
        if (line2 != NULL) lineCount++;
        if (line3 != NULL) lineCount++;
        if (line4 != NULL) lineCount++;
        
        // Ajustar altura da caixa baseado no número de linhas
        boxHeight = 12 + (lineCount * 10) + 8;
        boxY = (64 - boxHeight) / 2;
        
        // Desenhar caixa (borda)
        u8g.drawFrame(boxX, boxY, boxWidth, boxHeight);
        
        // Desenhar título (centralizado, UPPERCASE)
        u8g.setFont(u8g_font_6x10);
        char titleBuf[21];
        strncpy(titleBuf, title, 20);
        titleBuf[20] = '\0';
        for (int i = 0; titleBuf[i]; i++) {
            titleBuf[i] = toupper(titleBuf[i]);
        }
        int titleLen = strlen(titleBuf);
        int titleX = boxX + (boxWidth - (titleLen * 6)) / 2;
        u8g.drawStr(titleX, boxY + 10, titleBuf);
        
        // Linha separadora abaixo do título
        u8g.drawHLine(boxX + 2, boxY + 12, boxWidth - 4);
        
        // Desenhar linhas de texto (centralizadas, UPPERCASE)
        u8g.setFont(u8g_font_5x7);
        int yPos = boxY + 22;
        char lineBuf[21]; // Buffer reutilizável para economizar memória
        
        // Função auxiliar inline para exibir linha centralizada
        // Exibir linha 1
        if (line1 != NULL) {
            strncpy(lineBuf, line1, 20);
            lineBuf[20] = '\0';
            for (int i = 0; lineBuf[i]; i++) {
                lineBuf[i] = toupper(lineBuf[i]);
            }
            int textLen = strlen(lineBuf);
            int textX = boxX + (boxWidth - (textLen * 5)) / 2;
            u8g.drawStr(textX, yPos, lineBuf);
            yPos += 10;
        }
        
        // Exibir linha 2
        if (line2 != NULL) {
            strncpy(lineBuf, line2, 20);
            lineBuf[20] = '\0';
            for (int i = 0; lineBuf[i]; i++) {
                lineBuf[i] = toupper(lineBuf[i]);
            }
            int textLen = strlen(lineBuf);
            int textX = boxX + (boxWidth - (textLen * 5)) / 2;
            u8g.drawStr(textX, yPos, lineBuf);
            yPos += 10;
        }
        
        // Exibir linha 3
        if (line3 != NULL) {
            strncpy(lineBuf, line3, 20);
            lineBuf[20] = '\0';
            for (int i = 0; lineBuf[i]; i++) {
                lineBuf[i] = toupper(lineBuf[i]);
            }
            int textLen = strlen(lineBuf);
            int textX = boxX + (boxWidth - (textLen * 5)) / 2;
            u8g.drawStr(textX, yPos, lineBuf);
            yPos += 10;
        }
        
        // Exibir linha 4
        if (line4 != NULL) {
            strncpy(lineBuf, line4, 20);
            lineBuf[20] = '\0';
            for (int i = 0; lineBuf[i]; i++) {
                lineBuf[i] = toupper(lineBuf[i]);
            }
            int textLen = strlen(lineBuf);
            int textX = boxX + (boxWidth - (textLen * 5)) / 2;
            u8g.drawStr(textX, yPos, lineBuf);
        }
        
    } while (u8g.nextPage());
}

// Versão otimizada que aceita strings em Flash (F()) - Economiza RAM
void showMessageF(const __FlashStringHelper* title, const __FlashStringHelper* line1, 
                  const __FlashStringHelper* line2 = NULL, const __FlashStringHelper* line3 = NULL, 
                  const __FlashStringHelper* line4 = NULL) {
    // Converter F() strings para buffers temporários (economiza RAM)
    char titleBuf[21];
    char line1Buf[21];
    char line2Buf[21];
    char line3Buf[21];
    char line4Buf[21];
    
    strncpy_P(titleBuf, (const char*)title, 20);
    titleBuf[20] = '\0';
    strncpy_P(line1Buf, (const char*)line1, 20);
    line1Buf[20] = '\0';
    
    const char* line2Ptr = NULL;
    const char* line3Ptr = NULL;
    const char* line4Ptr = NULL;
    
    if (line2 != NULL) {
        strncpy_P(line2Buf, (const char*)line2, 20);
        line2Buf[20] = '\0';
        line2Ptr = line2Buf;
    }
    if (line3 != NULL) {
        strncpy_P(line3Buf, (const char*)line3, 20);
        line3Buf[20] = '\0';
        line3Ptr = line3Buf;
    }
    if (line4 != NULL) {
        strncpy_P(line4Buf, (const char*)line4, 20);
        line4Buf[20] = '\0';
        line4Ptr = line4Buf;
    }
    
    showMessage(titleBuf, line1Buf, line2Ptr, line3Ptr, line4Ptr);
}

void showBootMessage(const char* msg1, const char* msg2 = NULL, const char* msg3 = NULL) {
    u8g.firstPage();
    do {
        u8g.setFont(u8g_font_6x10);
        u8g.drawStr(20, 10, "SENTINELA");
        u8g.drawFrame(0, 0, 128, 64);

        u8g.setFont(u8g_font_5x7);
        if (msg1) u8g.drawStr(5, 25, msg1);
        if (msg2) u8g.drawStr(5, 37, msg2);
        if (msg3) u8g.drawStr(5, 49, msg3);
    } while (u8g.nextPage());
}

void updateDisplay() {
    u8g.firstPage();
    do {
        if (presentationMode) {
            // Modo de apresentação (clínica/Innersoft)
            showPresentation();
        } else if (viewMode) {
            // Modo de visualização detalhada
            showConfigView();
        } else {
            // Modo normal (resumo)
            showDisplaySummary();
        }
    } while (u8g.nextPage());
}

void showDisplaySummary() {
    u8g.setFont(u8g_font_6x10);
    u8g.drawStr(15, 0, "CONFIGURACAO");
    u8g.drawFrame(0, 0, 128, 64);

    u8g.setFont(u8g_font_5x7);

    if (configLoaded) {
        u8g.drawStr(5, 15, "Status: CONFIG OK");

        // Modo de rede
        u8g.drawStr(5, 27, config.network.useDHCP ? "Rede: DHCP" : "Rede: IP Estatico");
        
        // Status de rede (se houver problema, mostrar aviso)
        if (networkStatus == NET_DISCONNECTED) {
            u8g.drawStr(5, 39, "AVISO: Sem link!");
        } else if (networkStatus == NET_NO_INTERNET) {
            u8g.drawStr(5, 39, "AVISO: Sem internet!");
        } else {
            // Contatos
            int contactCount = 0;
            for (int i = 0; i < MAX_CONTACTS; i++) {
                if (strlen(config.contacts[i].phone) > 0) contactCount++;
            }
            char contactStr[20];
            sprintf(contactStr, "Contatos: %d", contactCount);
            u8g.drawStr(5, 39, contactStr);
        }

        // Bateria - linha 51
        // Garantir que a string esteja atualizada antes de exibir
        // Se bateria conectada mas string ainda é "0.0", forçar leitura
        if (bateriaConectada && strcmp(tensaoBateriaStr, "0.0") == 0) {
            // Forçar leitura imediata se ainda não foi lida
            primeiraLeituraBateria = true;
            lerSensorBateria();
        }
        
        char batStr[25];
        if (bateriaConectada) {
            sprintf(batStr, "Bat: %sV %s", tensaoBateriaStr,
                    statusBateria == BAT_CRITICA ? "CRIT" :
                    statusBateria == BAT_FRACA ? "FRACA" :
                    statusBateria == BAT_BOA ? "BOA" : "OK");
        } else {
            sprintf(batStr, "Bat: DESCONECTADA");
        }
        u8g.drawStr(5, 51, batStr);

        // Energia - linha 63 (última linha)
        char energiaStr[25];
        sprintf(energiaStr, "Rede:%s NB:%s",
                redeConcessionariaAtual ? "OK" : "X",
                nobreakSaidaAtual ? "OK" : "X");
        u8g.drawStr(5, 63, energiaStr);

    } else {
        u8g.drawStr(5, 27, "EEPROM: NAO CONFIG");
        u8g.drawStr(5, 39, "Use Serial para");
        u8g.drawStr(5, 51, "configurar");
    }
}

void showConfigView() {
    // Atualiza tela automaticamente a cada VIEW_SCROLL_DELAY
    unsigned long now = millis();
    if (now - lastViewUpdate >= VIEW_SCROLL_DELAY) {
        viewScreen = (viewScreen + 1) % 5; // 5 telas (0-4)
        lastViewUpdate = now;
    }

    u8g.setFont(u8g_font_6x10);
    
    switch (viewScreen) {
        case 0:
            showViewNetwork();
            break;
        case 1:
            showViewContacts();
            break;
        case 2:
            showViewAPI();
            break;
        case 3:
            showViewHeartbeat();
            break;
        case 4:
            showViewSummary();
            break;
    }
    
    // Indicador de tela (página X/5)
    u8g.setFont(u8g_font_5x7);
    char pageStr[10];
    sprintf(pageStr, "%d/5", viewScreen + 1);
    u8g.drawStr(110, 63, pageStr);
}

void showViewNetwork() {
    u8g.setFont(u8g_font_6x10);
    u8g.drawStr(30, 0, "REDE");
    u8g.drawHLine(0, 10, 128);
    
    u8g.setFont(u8g_font_5x7);
    
    if (config.network.useDHCP) {
        u8g.drawStr(5, 20, "Modo: DHCP");
        u8g.drawStr(5, 30, "IP: Automatico");
    } else {
        u8g.drawStr(5, 20, "Modo: IP Estatico");
        
        // IP
        char ipStr[20];
        sprintf(ipStr, "IP: %d.%d.%d.%d", 
                config.network.ip[0], config.network.ip[1],
                config.network.ip[2], config.network.ip[3]);
        u8g.drawStr(5, 30, ipStr);
        
        // Gateway
        char gwStr[25];
        sprintf(gwStr, "GW: %d.%d.%d.%d",
                config.network.gateway[0], config.network.gateway[1],
                config.network.gateway[2], config.network.gateway[3]);
        u8g.drawStr(5, 40, gwStr);
        
        // Subnet
        char snStr[25];
        sprintf(snStr, "SN: %d.%d.%d.%d",
                config.network.subnet[0], config.network.subnet[1],
                config.network.subnet[2], config.network.subnet[3]);
        u8g.drawStr(5, 50, snStr);
    }
}

void showViewContacts() {
    u8g.setFont(u8g_font_6x10);
    u8g.drawStr(20, 0, "CONTATOS");
    u8g.drawHLine(0, 10, 128);
    
    u8g.setFont(u8g_font_5x7);
    
    int contactCount = 0;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) contactCount++;
    }
    
    if (contactCount == 0) {
        u8g.drawStr(20, 30, "Nenhum contato");
        u8g.drawStr(25, 40, "cadastrado");
    } else {
        char countStr[20];
        sprintf(countStr, "Total: %d contato(s)", contactCount);
        u8g.drawStr(5, 20, countStr);
        
        // Mostra primeiro contato
        u8g.drawStr(5, 32, "[1]");
        char phoneDisplay[15];
        // Formata telefone: (87) 99113-0207
        sprintf(phoneDisplay, "(%c%c) %c%c%c%c%c-%c%c%c%c",
                config.contacts[0].phone[0], config.contacts[0].phone[1],
                config.contacts[0].phone[2], config.contacts[0].phone[3],
                config.contacts[0].phone[4], config.contacts[0].phone[5],
                config.contacts[0].phone[6], config.contacts[0].phone[7],
                config.contacts[0].phone[8], config.contacts[0].phone[9],
                config.contacts[0].phone[10]);
        u8g.drawStr(20, 32, phoneDisplay);
        
        // Nome (truncado se muito longo)
        char nameDisplay[20];
        strncpy(nameDisplay, config.contacts[0].name, 19);
        nameDisplay[19] = '\0';
        u8g.drawStr(5, 42, nameDisplay);
        
        if (contactCount > 1) {
            char moreStr[15];
            sprintf(moreStr, "+%d mais...", contactCount - 1);
            u8g.drawStr(5, 52, moreStr);
        }
    }
}

void showViewAPI() {
    u8g.setFont(u8g_font_6x10);
    u8g.drawStr(40, 0, "API");
    u8g.drawHLine(0, 10, 128);
    
    u8g.setFont(u8g_font_5x7);
    
    // URL (truncada se muito longa)
    u8g.drawStr(5, 20, "URL:");
    char urlDisplay[25];
    if (strlen(config.webhookUrl) > 0) {
        strncpy(urlDisplay, config.webhookUrl, 24);
        urlDisplay[24] = '\0';
        // Se muito longa, mostra início
        if (strlen(config.webhookUrl) > 24) {
            urlDisplay[21] = '.';
            urlDisplay[22] = '.';
            urlDisplay[23] = '.';
            urlDisplay[24] = '\0';
        }
        u8g.drawStr(5, 30, urlDisplay);
    } else {
        u8g.drawStr(5, 30, "(nao configurada)");
    }
    
    // API Key
    u8g.drawStr(5, 40, "Key: **********");

    // Session
    u8g.drawStr(5, 50, "Session:");
    if (strlen(config.wahaSession) > 0) {
        u8g.drawStr(50, 50, config.wahaSession);
    } else {
        u8g.drawStr(50, 50, "default");
    }
}

void showViewHeartbeat() {
    u8g.setFont(u8g_font_6x10);
    u8g.drawStr(15, 0, "HEARTBEAT");
    u8g.drawHLine(0, 10, 128);
    
    u8g.setFont(u8g_font_5x7);
    
    unsigned long intervalSec = config.heartbeatInterval / 1000;
    char hbStr[30];
    sprintf(hbStr, "Intervalo: %lu segundos", intervalSec);
    u8g.drawStr(5, 25, hbStr);
    
    // Conversão para minutos/horas se necessário
    if (intervalSec >= 3600) {
        unsigned long hours = intervalSec / 3600;
        char hoursStr[20];
        sprintf(hoursStr, "(%lu hora(s))", hours);
        u8g.drawStr(5, 35, hoursStr);
    } else if (intervalSec >= 60) {
        unsigned long minutes = intervalSec / 60;
        char minStr[20];
        sprintf(minStr, "(%lu minuto(s))", minutes);
        u8g.drawStr(5, 35, minStr);
    }
    
    u8g.drawStr(5, 50, "Status: Ativo");
}

void showViewSummary() {
    u8g.setFont(u8g_font_6x10);
    u8g.drawStr(25, 0, "RESUMO");
    u8g.drawHLine(0, 10, 128);
    
    u8g.setFont(u8g_font_5x7);
    
    // Status EEPROM
    u8g.drawStr(5, 20, configLoaded ? "EEPROM: OK" : "EEPROM: Padrao");
    
    // Rede
    u8g.drawStr(5, 30, config.network.useDHCP ? "Rede: DHCP" : "Rede: Estatico");
    
    // Contatos
    int contactCount = 0;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) contactCount++;
    }
    char contactStr[20];
    sprintf(contactStr, "Contatos: %d/5", contactCount);
    u8g.drawStr(5, 40, contactStr);
    
    // API configurada?
    bool apiConfigured = (strlen(config.webhookUrl) > 0 && strlen(config.apiKey) > 0);
    u8g.drawStr(5, 50, apiConfigured ? "API: Configurada" : "API: Pendente");
}

// ============ FUNÇÕES DE APRESENTAÇÃO ============

void showPresentation() {
    // Garantir que bateria seja lida antes de exibir qualquer tela
    lerSensorBateria();
    
    // Atualiza tela automaticamente a cada PRESENTATION_DELAY
    unsigned long now = millis();
    if (now - lastPresentationUpdate >= PRESENTATION_DELAY) {
        presentationScreen = (presentationScreen + 1) % 6; // Alterna entre 0, 1, 2, 3, 4 e 5
        lastPresentationUpdate = now;
    }

    if (presentationScreen == 0) {
        showClinicaScreen();
    } else if (presentationScreen == 1) {
        showInnersoftScreen();
    } else if (presentationScreen == 2) {
        showClockScreen();
    } else if (presentationScreen == 3) {
        showEnergiaScreen();
    } else if (presentationScreen == 4) {
        showBateriaScreen();
    } else {
        showNetworkStatusScreen();
    }
}

void showClinicaScreen() {
    // Usar showMessage() para exibir informações da Clínica
    showMessage("LOCAL", 
                "Clinica de", 
                "Radiologia e", 
                "Ultrassonografia");
}

void showInnersoftScreen() {
    // Usar showMessage() para exibir informações da Innersoft
    showMessage("EQUIPAMENTO", 
                "SENTINELA IS-2560", 
                "InnersoftTecnologia","Versão 1.0.14");
}

void togglePresentationMode() {
    presentationMode = !presentationMode;
    presentationScreen = 0;
    lastPresentationUpdate = millis();
    
    if (presentationMode) {
        Serial.println(F("\n[INFO] Modo de apresentação ATIVADO"));
        Serial.println(F("[INFO] Exibindo telas da Clínica e Innersoft"));
    } else {
        Serial.println(F("\n[INFO] Modo de apresentação DESATIVADO"));
    }
    
    updateDisplay();
}

// ============ NTP E RELÓGIO ============

unsigned long sendNTPPacket(IPAddress& address) {
    memset(packetBuffer, 0, NTP_PACKET_SIZE);
    
    // Inicializar valores necessários para o pacote NTP
    packetBuffer[0] = 0b11100011; // LI, VN, Mode
    packetBuffer[1] = 0;          // Stratum
    packetBuffer[2] = 6;          // Polling Interval
    packetBuffer[3] = 0xEC;       // Precision
    
    // 8 bytes de zero para Root Delay & Root Dispersion
    packetBuffer[12] = 49;
    packetBuffer[13] = 0x4E;
    packetBuffer[14] = 49;
    packetBuffer[15] = 52;
    
    // Enviar pacote
    Udp.beginPacket(address, 123);
    Udp.write(packetBuffer, NTP_PACKET_SIZE);
    Udp.endPacket();
    
    return millis();
}

bool updateNTPTime() {
    Serial.print(F("[NTP] Conectando a servidor NTP ("));
    Serial.print(timeServer);
    Serial.println(F(")"));
    
    unsigned long sendTime = sendNTPPacket(timeServer);
    delay(1000);
    
    int cb = Udp.parsePacket();
    if (cb) {
        Serial.println(F("[NTP] Pacote recebido!"));
        Udp.read(packetBuffer, NTP_PACKET_SIZE);
        
        // Timestamp está nos bytes 40-43
        unsigned long highWord = word(packetBuffer[40], packetBuffer[41]);
        unsigned long lowWord = word(packetBuffer[42], packetBuffer[43]);
        unsigned long secsSince1900 = highWord << 16 | lowWord;
        
        // Converter de 1900 para 1970 (Unix epoch)
        const unsigned long seventyYears = 2208988800UL;
        unsigned long baseEpoch = secsSince1900 - seventyYears;
        
        // Aplicar timezone
        baseEpoch += (config.timezoneOffset * 3600);
        
        // Salvar o epoch base e o momento da sincronização
        epochTime = baseEpoch;
        lastTimeSync = millis();
        ntpSynced = true;
        
        Serial.print(F("[NTP] Hora sincronizada: "));
        printDateTime(epochTime);
        Serial.println();
        
        return true;
    } else {
        Serial.println(F("[NTP] Timeout - nenhum pacote recebido"));
        return false;
    }
}

void updateLocalTime() {
    if (ntpSynced) {
        // Não atualizar epochTime aqui - ele só muda quando recebe novo pacote NTP
        // O tempo atual será calculado dinamicamente quando necessário
    }
}

const char* getDayNamePT(unsigned long epoch) {
    // Segunda = 0, Domingo = 6
    unsigned long days = epoch / 86400;
    int dayOfWeek = (days + 4) % 7; // 1 Jan 1970 foi quinta (4)
    
    const char* daysPT[] = {"Domingo", "Segunda", "Terça", "Quarta", "Quinta", "Sexta", "Sábado"};
    return daysPT[dayOfWeek];
}

const char* getMonthNamePT(int month) {
    const char* monthsPT[] = {
        "Jan", "Fev", "Mar", "Abr", "Mai", "Jun",
        "Jul", "Ago", "Set", "Out", "Nov", "Dez"
    };
    return monthsPT[month - 1];
}

void formatDateTimePT(unsigned long epoch, char* buffer, size_t bufSize) {
    // Calcular data/hora
    unsigned long days = epoch / 86400;
    unsigned long seconds = epoch % 86400;
    
    int hour = seconds / 3600;
    int minute = (seconds % 3600) / 60;
    int second = seconds % 60;
    
    // Calcular data (aproximado, mas funcional)
    int year = 1970;
    int month = 1;
    int day = 1;
    
    // Algoritmo simplificado para calcular data
    unsigned long tempDays = days;
    while (tempDays >= 365) {
        bool isLeap = (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0));
        int daysInYear = isLeap ? 366 : 365;
        if (tempDays >= daysInYear) {
            tempDays -= daysInYear;
            year++;
        } else {
            break;
        }
    }
    
    int daysInMonth[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (year % 4 == 0 && (year % 100 != 0 || year % 400 == 0)) {
        daysInMonth[1] = 29; // Ano bissexto
    }
    
    while (tempDays >= daysInMonth[month - 1]) {
        tempDays -= daysInMonth[month - 1];
        month++;
        if (month > 12) {
            month = 1;
            year++;
        }
    }
    day = tempDays + 1;
    
    // Formatar: "Seg, 22 Nov 2025 - 15:30" (sem segundos)
    snprintf(buffer, bufSize, "%s, %02d %s %04d - %02d:%02d",
             getDayNamePT(epoch), day, getMonthNamePT(month), year, hour, minute);
}

void printDateTime(unsigned long epoch) {
    char buffer[60];
    formatDateTimePT(epoch, buffer, sizeof(buffer));
    Serial.print(buffer);
}

void showClockScreen() {
    u8g.firstPage();
    do {
        // Calcular largura da caixa (máximo 120 pixels para margens)
        int boxWidth = 120;
        int boxHeight = 50;
        int boxX = (128 - boxWidth) / 2;
        int boxY = (64 - boxHeight) / 2;
        
        // Desenhar caixa (borda)
        u8g.drawFrame(boxX, boxY, boxWidth, boxHeight);
        
        // Desenhar título (centralizado, UPPERCASE)
        u8g.setFont(u8g_font_6x10);
        char titleBuf[21];
        strcpy(titleBuf, "HORARIO");
        int titleLen = strlen(titleBuf);
        int titleX = boxX + (boxWidth - (titleLen * 6)) / 2;
        u8g.drawStr(titleX, boxY + 10, titleBuf);
        
        // Linha separadora abaixo do título
        u8g.drawHLine(boxX + 2, boxY + 12, boxWidth - 4);
        
        if (ntpSynced) {
            // Calcular tempo atual baseado no último sync + tempo decorrido
            unsigned long elapsed = (millis() - lastTimeSync) / 1000;
            unsigned long currentEpoch = epochTime + elapsed;
            
            char dateTimeStr[60];
            formatDateTimePT(currentEpoch, dateTimeStr, sizeof(dateTimeStr));
            
            // Quebrar em linhas para o display
            char datePart[25];
            char timePart[15];
            
            // Extrair data (até o "-")
            int dashPos = -1;
            for (int i = 0; i < strlen(dateTimeStr); i++) {
                if (dateTimeStr[i] == '-') {
                    dashPos = i;
                    break;
                }
            }
            
            if (dashPos > 0) {
                strncpy(datePart, dateTimeStr, dashPos - 1);
                datePart[dashPos - 1] = '\0';
                strcpy(timePart, dateTimeStr + dashPos + 2);
            } else {
                strcpy(datePart, dateTimeStr);
                strcpy(timePart, "");
            }
            
            // Converter data para UPPERCASE
            for (int i = 0; datePart[i]; i++) {
                datePart[i] = toupper(datePart[i]);
            }
            
            // Exibir data (fonte pequena, centralizada)
            u8g.setFont(u8g_font_5x7);
            int dateLen = strlen(datePart);
            int dateX = boxX + (boxWidth - (dateLen * 5)) / 2;
            u8g.drawStr(dateX, boxY + 22, datePart);
            
            // Exibir hora (fonte GRANDE, centralizada) - descer mais 4 pixels
            u8g.setFont(u8g_font_9x15B);
            int timeLen = strlen(timePart);
            int timeX = boxX + (boxWidth - (timeLen * 9)) / 2; // 9 pixels por caractere na fonte 9x15B
            u8g.drawStr(timeX, boxY + 38, timePart); // Descer mais 4 pixels (era 34, agora 38)
            
            // Status (fonte pequena, centralizada)
            u8g.setFont(u8g_font_5x7);
            char statusBuf[21];
            strcpy(statusBuf, "Sincronizado");
            for (int i = 0; statusBuf[i]; i++) {
                statusBuf[i] = toupper(statusBuf[i]);
            }
            int statusLen = strlen(statusBuf);
            int statusX = boxX + (boxWidth - (statusLen * 5)) / 2;
            u8g.drawStr(statusX, boxY + 50, statusBuf);
            
        } else {
            // Mensagem de aguardando sincronização
            u8g.setFont(u8g_font_5x7);
            char msg1[21] = "Aguardando";
            char msg2[21] = "sincronizacao";
            char msg3[21] = "NTP...";
            
            // Converter para UPPERCASE
            for (int i = 0; msg1[i]; i++) msg1[i] = toupper(msg1[i]);
            for (int i = 0; msg2[i]; i++) msg2[i] = toupper(msg2[i]);
            for (int i = 0; msg3[i]; i++) msg3[i] = toupper(msg3[i]);
            
            // Centralizar e exibir
            int msg1Len = strlen(msg1);
            int msg1X = boxX + (boxWidth - (msg1Len * 5)) / 2;
            u8g.drawStr(msg1X, boxY + 22, msg1);
            
            int msg2Len = strlen(msg2);
            int msg2X = boxX + (boxWidth - (msg2Len * 5)) / 2;
            u8g.drawStr(msg2X, boxY + 32, msg2);
            
            int msg3Len = strlen(msg3);
            int msg3X = boxX + (boxWidth - (msg3Len * 5)) / 2;
            u8g.drawStr(msg3X, boxY + 42, msg3);
        }
        
    } while (u8g.nextPage());
}

// ============ VERIFICAÇÃO DE REDE ============

bool checkLinkStatus() {
    // Verificar se há link físico no Ethernet
    // Ethernet.linkStatus() retorna: 0 = desconectado, 1 = 10Mbps, 2 = 100Mbps
    int linkStatus = Ethernet.linkStatus();
    
    // Também verificar se há IP configurado (mais confiável)
    IPAddress localIP = Ethernet.localIP();
    bool hasIP = (localIP != IPAddress(0, 0, 0, 0));
    
    // Considerar link OK se tiver link físico OU se tiver IP configurado
    return (linkStatus > 0) || hasIP;
}

bool checkInternetConnectivity() {
    // Tentar conectar a um servidor confiável (Google DNS)
    // O client.connect() já tem timeout interno (padrão ~5 segundos)
    EthernetClient client;
    IPAddress testServer(8, 8, 8, 8); // Google DNS
    
    // Tentar conectar na porta 53 (DNS)
    // Se conseguir conectar, significa que há rota para internet
    if (client.connect(testServer, 53)) {
        client.stop();
        return true;
    }
    
    // Se não conectou, pode ser timeout ou sem rota
    // Garantir que o cliente está fechado
    if (client.connected()) {
        client.stop();
    }
    
    return false;
}

void checkNetworkStatus() {
    // Verificar link (físico ou IP configurado)
    hasLink = checkLinkStatus();
    
    if (hasLink) {
        // Se tem link, verificar internet
        hasInternet = checkInternetConnectivity();
        
        if (hasInternet) {
            networkStatus = NET_CONNECTED;
        } else {
            networkStatus = NET_NO_INTERNET;
        }
    } else {
        hasInternet = false;
        networkStatus = NET_DISCONNECTED;
    }
}

// ============ MONITORAMENTO DE ENERGIA ============

void lerSensoresEnergia() {
    // Ler sensores a cada SAMPLE_INTERVAL
    if (millis() - lastSensorRead < SAMPLE_INTERVAL) {
        return;
    }
    lastSensorRead = millis();
    
    // Ler sensores analógicos (A1 e A2)
    // Circuito: 5V entrada -> Resistor 82kΩ -> Pino analógico -> GND
    // Com tensão presente: leitura ADC alta (> threshold)
    // Sem tensão: leitura ADC baixa (< threshold)
    
    int leituraRedeRaw = analogRead(PIN_REDE_CONCESSIONARIA);
    int leituraNobreakRaw = analogRead(PIN_NOBREAK_SAIDA);
    
    // Aplicar filtro de média móvel para reduzir ruído
    redeFilterBuffer[redeFilterIndex] = leituraRedeRaw;
    redeFilterIndex = (redeFilterIndex + 1) % ENERGIA_FILTER_SAMPLES;
    if (!redeFilterInitialized && redeFilterIndex == 0) {
        redeFilterInitialized = true; // Buffer preenchido pela primeira vez
    }
    
    nobreakFilterBuffer[nobreakFilterIndex] = leituraNobreakRaw;
    nobreakFilterIndex = (nobreakFilterIndex + 1) % ENERGIA_FILTER_SAMPLES;
    if (!nobreakFilterInitialized && nobreakFilterIndex == 0) {
        nobreakFilterInitialized = true; // Buffer preenchido pela primeira vez
    }
    
    // Calcular média móvel
    int somaRede = 0, somaNobreak = 0;
    int samples = redeFilterInitialized ? ENERGIA_FILTER_SAMPLES : redeFilterIndex;
    for (int i = 0; i < samples; i++) {
        somaRede += redeFilterBuffer[i];
    }
    int leituraRede = somaRede / samples;
    
    samples = nobreakFilterInitialized ? ENERGIA_FILTER_SAMPLES : nobreakFilterIndex;
    for (int i = 0; i < samples; i++) {
        somaNobreak += nobreakFilterBuffer[i];
    }
    int leituraNobreak = somaNobreak / samples;
    
    // Aplicar histerese para evitar oscilações
    // Se está OFF: precisa passar de THRESHOLD_ON para ligar
    // Se está ON: precisa passar de THRESHOLD_OFF para desligar
    if (!redeConcessionariaAtual) {
        // Atualmente OFF - só liga se passar do threshold alto
        redeConcessionariaAtual = (leituraRede > ENERGIA_THRESHOLD_ON);
    } else {
        // Atualmente ON - só desliga se passar do threshold baixo
        redeConcessionariaAtual = (leituraRede > ENERGIA_THRESHOLD_OFF);
    }
    
    if (!nobreakSaidaAtual) {
        // Atualmente OFF - só liga se passar do threshold alto
        nobreakSaidaAtual = (leituraNobreak > ENERGIA_THRESHOLD_ON);
    } else {
        // Atualmente ON - só desliga se passar do threshold baixo
        nobreakSaidaAtual = (leituraNobreak > ENERGIA_THRESHOLD_OFF);
    }
    
    // DEBUG: Mostrar leituras (opcional, pode remover depois)
    static unsigned long lastDebug = 0;
    if (millis() - lastDebug >= 5000) { // Debug a cada 5 segundos
        lastDebug = millis();
        Serial.print(F("[ENERGIA] ADC Rede: "));
        Serial.print(leituraRedeRaw);
        Serial.print(F(" (filtrado: "));
        Serial.print(leituraRede);
        Serial.print(F(") ["));
        Serial.print(redeConcessionariaAtual ? F("OK") : F("AUSENTE"));
        Serial.print(F("] | ADC Nobreak: "));
        Serial.print(leituraNobreakRaw);
        Serial.print(F(" (filtrado: "));
        Serial.print(leituraNobreak);
        Serial.print(F(") ["));
        Serial.print(nobreakSaidaAtual ? F("OK") : F("AUSENTE"));
        Serial.println(F("]"));
    }
}

void processarMudancasEnergia() {
    // Processar mudanças na rede concessionária
    if (redeConcessionariaAtual != redeConcessionariaAnterior) {
        // Mudança detectada - aplicar debounce
        unsigned long agora = millis();
        
        if (agora - lastRedeChange >= DEBOUNCE_DELAY) {
            // Mudança confirmada após debounce
            if (redeConcessionariaAtual) {
                // Restauração da rede
                redeRestauracoes++;
                Serial.println(F("\n[ENERGIA] ⚡ REDE CONCESSIONÁRIA RESTAURADA!"));
                Serial.print(F("[INFO] Total de restaurações: "));
                Serial.println(redeRestauracoes);

                // Enviar notificação WhatsApp
                notificarRestauracaoRede();
            } else {
                // Queda da rede
                redeQuedas++;
                Serial.println(F("\n[ENERGIA] ⚠️ QUEDA NA REDE CONCESSIONÁRIA!"));
                Serial.print(F("[INFO] Total de quedas: "));
                Serial.println(redeQuedas);

                // Enviar notificação WhatsApp
                notificarFaltaRede();
            }

            redeConcessionariaAnterior = redeConcessionariaAtual;
            lastRedeChange = agora;
        }
    } else {
        // Sem mudança - resetar timer de debounce
        lastRedeChange = millis();
    }
    
    // Processar mudanças no nobreak
    if (nobreakSaidaAtual != nobreakSaidaAnterior) {
        // Mudança detectada - aplicar debounce
        unsigned long agora = millis();
        
        if (agora - lastNobreakChange >= DEBOUNCE_DELAY) {
            // Mudança confirmada após debounce
            if (nobreakSaidaAtual) {
                // Restauração do nobreak
                nobreakRestauracoes++;
                Serial.println(F("\n[ENERGIA] ⚡ NOBREAK RESTAURADO!"));
                Serial.print(F("[INFO] Total de restaurações: "));
                Serial.println(nobreakRestauracoes);

                // Enviar notificação WhatsApp
                notificarRestauracaoNobreak();
            } else {
                // Queda do nobreak
                nobreakQuedas++;
                Serial.println(F("\n[ENERGIA] ⚠️ QUEDA NO NOBREAK!"));
                Serial.print(F("[INFO] Total de quedas: "));
                Serial.println(nobreakQuedas);

                // Enviar notificação WhatsApp
                notificarFalhaNobreak();
            }

            nobreakSaidaAnterior = nobreakSaidaAtual;
            lastNobreakChange = agora;
        }
    } else {
        // Sem mudança - resetar timer de debounce
        lastNobreakChange = millis();
    }
}

// ============ MONITORAMENTO DE BATERIA ============

void lerSensorBateria() {
    // Ler sensor a cada BATERIA_READ_INTERVAL
    // Forçar primeira leitura imediatamente
    if (!primeiraLeituraBateria && (millis() - lastBateriaRead < BATERIA_READ_INTERVAL)) {
        return;
    }
    primeiraLeituraBateria = false;
    lastBateriaRead = millis();

    // Ler pino analógico
    int leituraAnalogica = analogRead(PIN_BATERIA_VOLTAGEM);

    // DEBUG: Mostrar leitura ADC
    Serial.print(F("[DEBUG] ADC: "));
    Serial.print(leituraAnalogica);
    Serial.print(F(" | "));

    // Verificar se sensor está conectado
    // Se leitura muito baixa (< 10), sensor desconectado
    if (leituraAnalogica < 10) {
        bateriaConectada = false;
        tensaoBateria = 0.0;
        strcpy(tensaoBateriaStr, "0.0");
        statusBateria = BAT_DESCONECTADA;
        Serial.println(F("Sensor DESCONECTADO"));
        return;
    }

    bateriaConectada = true;

    // Converter para tensão (0-5V)
    float tensao5V = (leituraAnalogica * 5.0) / 1023.0;

    // DEBUG: Mostrar tensão no pino
    Serial.print(F("V_pino: "));
    Serial.print(tensao5V, 3);
    Serial.print(F("V | "));

    // IMPORTANTE: Ajustar fator de multiplicação conforme divisor de tensão
    // Usando fator 9.2 (resistores 82k/10k)
    // Fator = (82k + 10k) / 10k = 9.2
    tensaoBateria = tensao5V * 9.2;

    // Atualizar string da tensão (para exibição no display)
    // dtostrf(width=5, precision=1): "21.8" ou "24.5" (máximo 5 caracteres)
    dtostrf(tensaoBateria, 5, 1, tensaoBateriaStr);
    // Remover espaços à esquerda se houver (dtostrf pode adicionar espaços)
    // Encontrar primeiro caractere não-espaco
    int i = 0;
    while (tensaoBateriaStr[i] == ' ' && i < 7) i++;
    if (i > 0) {
        // Mover string para esquerda removendo espaços
        int j = 0;
        while (tensaoBateriaStr[i + j] != '\0' && (i + j) < 7) {
            tensaoBateriaStr[j] = tensaoBateriaStr[i + j];
            j++;
        }
        tensaoBateriaStr[j] = '\0';
    }

    // DEBUG: Mostrar tensão calculada
    Serial.print(F("V_bat: "));
    Serial.print(tensaoBateria, 2);
    Serial.println(F("V"));

    // Determinar status da bateria
    if (tensaoBateria >= BATERIA_COMPLETA) {
        statusBateria = BAT_COMPLETA;
    } else if (tensaoBateria >= BATERIA_BOA) {
        statusBateria = BAT_BOA;
    } else if (tensaoBateria >= BATERIA_FRACA) {
        statusBateria = BAT_FRACA;
    } else {
        statusBateria = BAT_CRITICA;
    }
}

const char* getStatusBateriaStr() {
    switch (statusBateria) {
        case BAT_DESCONECTADA: return "DESCONECTADA";
        case BAT_CRITICA:      return "CRITICA";
        case BAT_FRACA:        return "FRACA";
        case BAT_BOA:          return "BOA";
        case BAT_COMPLETA:     return "COMPLETA";
        default:               return "ERRO";
    }
}

void logStatusBateria() {
    static BateriaStatus lastLoggedStatus = BAT_DESCONECTADA;
    static unsigned long lastBateriaLog = 0;
    const unsigned long BATERIA_LOG_INTERVAL = 60000; // Log a cada 60 segundos

    // Log sempre que status mudar OU a cada 60 segundos
    if (statusBateria != lastLoggedStatus || (millis() - lastBateriaLog >= BATERIA_LOG_INTERVAL)) {
        lastBateriaLog = millis();

        if (!bateriaConectada) {
            Serial.println(F("\n[STATUS BATERIAS] ⚠️ Sensor DESCONECTADO"));
            Serial.println(F("[INFO] Conecte divisor de tensão no pino A0"));
        } else {
            Serial.print(F("\n[BATERIA] Tensão: "));
            Serial.print(tensaoBateria, 2);
            Serial.print(F("V | Status: "));
            Serial.println(getStatusBateriaStr());

            // Alertas específicos
            if (statusBateria == BAT_CRITICA) {
                Serial.println(F("[ALERTA] 🔴 BATERIA CRÍTICA! Risco de desligamento!"));
            } else if (statusBateria == BAT_FRACA) {
                Serial.println(F("[AVISO] ⚠️ Bateria fraca. Verifique sistema."));
            } else if (statusBateria == BAT_COMPLETA) {
                Serial.println(F("[INFO] ✅ Bateria completa/carregando"));
            }
        }

        lastLoggedStatus = statusBateria;
    }
}

/**
 * Processa mudanças no status da bateria e envia notificações
 */
void processarMudancasBateria() {
    // Só processar se bateria estiver conectada
    if (!bateriaConectada) {
        statusBateriaAnterior = statusBateria;
        return;
    }

    // Verificar mudanças no status da bateria
    if (statusBateria != statusBateriaAnterior) {
        // Mudança detectada - aplicar debounce
        unsigned long agora = millis();
        
        if (agora - lastBateriaChange >= DEBOUNCE_DELAY) {
            // Mudança confirmada após debounce
            if (statusBateria == BAT_CRITICA) {
                // Bateria crítica
                Serial.println(F("\n[BATERIA] ⚠️ BATERIA CRÍTICA DETECTADA!"));
                Serial.print(F("[INFO] Tensão: "));
                Serial.print(tensaoBateria, 2);
                Serial.println(F("V"));
                
                // Enviar notificação WhatsApp
                notificarBateriaCritica();
                // Marcar timestamp da notificação
                lastBateriaCriticaNotification = agora;
            } else if (statusBateria == BAT_FRACA && statusBateriaAnterior != BAT_CRITICA) {
                // Bateria fraca (só notificar se não estava crítica antes)
                Serial.println(F("\n[BATERIA] ⚠️ BATERIA FRACA DETECTADA!"));
                Serial.print(F("[INFO] Tensão: "));
                Serial.print(tensaoBateria, 2);
                Serial.println(F("V"));
                
                // Enviar notificação WhatsApp
                notificarBateriaFraca();
                // Marcar timestamp da notificação
                lastBateriaFracaNotification = agora;
            } else if ((statusBateria == BAT_BOA || statusBateria == BAT_COMPLETA) && 
                       (statusBateriaAnterior == BAT_CRITICA || statusBateriaAnterior == BAT_FRACA)) {
                // Bateria recuperou (de crítica/fraca para boa/completa)
                Serial.println(F("\n[BATERIA] ✅ BATERIA RECUPERADA!"));
                Serial.print(F("[INFO] Tensão: "));
                Serial.print(tensaoBateria, 2);
                Serial.println(F("V"));
            }

            statusBateriaAnterior = statusBateria;
            lastBateriaChange = agora;
            
            // Se ficou crítica ou fraca, marcar timestamp da notificação
            if (statusBateria == BAT_CRITICA) {
                lastBateriaCriticaNotification = agora;
            } else if (statusBateria == BAT_FRACA) {
                lastBateriaFracaNotification = agora;
            }
        }
    } else {
        // Sem mudança de status - verificar se precisa enviar notificação periódica
        unsigned long agora = millis();
        
        // Se bateria está crítica e já passou o intervalo desde a última notificação
        if (statusBateria == BAT_CRITICA && 
            sistemaInicializado &&
            (agora - lastBateriaCriticaNotification >= BATERIA_CRITICA_NOTIFICATION_INTERVAL)) {
            
            Serial.println(F("\n[BATERIA] ⚠️ BATERIA AINDA CRÍTICA - Enviando notificação periódica"));
            Serial.print(F("[INFO] Tensão: "));
            Serial.print(tensaoBateria, 2);
            Serial.println(F("V"));
            
            // Enviar notificação periódica
            notificarBateriaCritica();
            lastBateriaCriticaNotification = agora;
        }
        
        // Se bateria está fraca e já passou o intervalo desde a última notificação
        if (statusBateria == BAT_FRACA && 
            sistemaInicializado &&
            (agora - lastBateriaFracaNotification >= BATERIA_FRACA_NOTIFICATION_INTERVAL)) {
            
            Serial.println(F("\n[BATERIA] ⚠️ BATERIA AINDA FRACA - Enviando notificação periódica"));
            Serial.print(F("[INFO] Tensão: "));
            Serial.print(tensaoBateria, 2);
            Serial.println(F("V"));
            
            // Enviar notificação periódica
            notificarBateriaFraca();
            lastBateriaFracaNotification = agora;
        }
        
        // Sem mudança - resetar timer de debounce
        lastBateriaChange = millis();
    }
}

void showEnergiaScreen() {
    // Usar showMessage() para exibir status de energia
    char line1[21];
    char line2[21];
    char line3[21];
    char line4[21];
    
    // Linha 1: Status da Rede Concessionária
    if (redeConcessionariaAtual) {
        strcpy(line1, "Rede: OK");
    } else {
        strcpy(line1, "Rede: AUSENTE");
    }
    
    // Linha 2: Status do Nobreak
    if (nobreakSaidaAtual) {
        strcpy(line2, "Nobreak: OK");
    } else {
        strcpy(line2, "Nobreak: FALTA");
    }
    
    // Linha 3: Status da Bateria
    // Garantir leitura antes de exibir
    if (bateriaConectada && strcmp(tensaoBateriaStr, "0.0") == 0) {
        primeiraLeituraBateria = true;
        lerSensorBateria();
    }
    if (bateriaConectada) {
        sprintf(line3, "Bat: %sV %s", tensaoBateriaStr, getStatusBateriaStr());
    } else {
        strcpy(line3, "Bat: N/C");
    }

    // Linha 4: Quedas
    sprintf(line4, "Quedas R:%lu N:%lu", redeQuedas, nobreakQuedas);

    // Exibir usando showMessage()
    showMessage("ENERGIA", line1, line2, line3, line4);
}

void showBateriaScreen() {
    // Tela dedicada à bateria com mais detalhes
    char line1[21];
    char line2[21];
    char line3[21];
    char line4[21];

    // Garantir leitura antes de exibir
    if (bateriaConectada && strcmp(tensaoBateriaStr, "0.0") == 0) {
        primeiraLeituraBateria = true;
        lerSensorBateria();
    }
    
    if (!bateriaConectada) {
        strcpy(line1, "Sensor:");
        strcpy(line2, "DESCONECTADO");
        strcpy(line3, "Conecte divisor");
        strcpy(line4, "de tensao em A0");
    } else {
        // Linha 1: Tensão (usar string já formatada)
        sprintf(line1, "Tensao: %sV", tensaoBateriaStr);

        // Linha 2: Status
        sprintf(line2, "Status: %s", getStatusBateriaStr());

        // Linha 3: Barra gráfica de nível
        strcpy(line3, ""); // Será desenhada com drawBox

        // Linha 4: Percentual aproximado (20V=0%, 28V=100%)
        int percentual = map(constrain((int)(tensaoBateria * 10), 200, 280), 200, 280, 0, 100);
        sprintf(line4, "Nivel: ~%d%%", percentual);
    }

    showMessage("BATERIA", line1, line2, line3, line4);

    // Desenhar barra gráfica se conectada
    if (bateriaConectada) {
        int nivelBarra = map(constrain((int)(tensaoBateria * 10), 200, 280), 200, 280, 0, 100);
        u8g.drawFrame(10, 40, 104, 8);  // Borda da barra
        u8g.drawBox(11, 41, nivelBarra, 6);  // Nível (máx 102 pixels)
    }
}

void showNetworkStatusScreen() {
    // Usar showMessage() para exibir status da rede de forma organizada
    char line1[21];
    char line2[21];
    char line3[21];
    char line4[21];
    
    // Linha 1: Status do Link Ethernet
    if (hasLink) {
        strcpy(line1, "Link Ethernet: OK");
    } else {
        strcpy(line1, "Link Ethernet: FALHA");
    }
    
    // Linha 2: Status da Internet
    if (hasInternet) {
        strcpy(line2, "Internet: CONECTADO");
    } else if (hasLink) {
        strcpy(line2, "Internet: SEM ACESSO");
    } else {
        strcpy(line2, "Internet: INDISPONIVEL");
    }
    
    // Linha 3: IP atual
    IPAddress ip = Ethernet.localIP();
    if (ip != IPAddress(0, 0, 0, 0)) {
        sprintf(line3, "IP: %d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
    } else {
        strcpy(line3, "IP: Nao configurado");
    }
    
    // Linha 4: Status da rede elétrica
    if (redeConcessionariaAtual) {
        strcpy(line4, "Rede Eletrica: OK");
    } else {
        strcpy(line4, "Rede Eletrica: FALTA");
    }
    
    // Exibir usando showMessage()
    showMessage("REDE ETHERNET", line1, line2, line3, line4);
}

// ============ NOTIFICAÇÕES WHATSAPP ============

/**
 * Escapa caracteres especiais para JSON
 * Converte \n em \\n, " em \", etc.
 */
void escapeJsonString(const char* input, char* output, size_t outputSize) {
    size_t j = 0;
    for (size_t i = 0; input[i] != '\0' && j < outputSize - 1; i++) {
        switch (input[i]) {
            case '\n':
                if (j + 1 < outputSize - 1) {
                    output[j++] = '\\';
                    output[j++] = 'n';
                }
                break;
            case '\r':
                if (j + 1 < outputSize - 1) {
                    output[j++] = '\\';
                    output[j++] = 'r';
                }
                break;
            case '\t':
                if (j + 1 < outputSize - 1) {
                    output[j++] = '\\';
                    output[j++] = 't';
                }
                break;
            case '"':
                if (j + 1 < outputSize - 1) {
                    output[j++] = '\\';
                    output[j++] = '"';
                }
                break;
            case '\\':
                if (j + 1 < outputSize - 1) {
                    output[j++] = '\\';
                    output[j++] = '\\';
                }
                break;
            default:
                // Caracteres de controle (0x00-0x1F) são ignorados ou substituídos
                if (input[i] >= 32 || input[i] == '\n' || input[i] == '\r' || input[i] == '\t') {
                    output[j++] = input[i];
                }
                break;
        }
    }
    output[j] = '\0';
}

/**
 * Envia mensagem WhatsApp via WAHA API para um contato específico
 *
 * @param phoneNumber Número do telefone (formato: 87991130207)
 * @param message Mensagem a ser enviada
 * @return true se enviado com sucesso, false caso contrário
 */
bool sendWhatsAppMessage(const char* phoneNumber, const char* message) {
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[WHATSAPP] WhatsApp desabilitado. Use o menu [W] para habilitar."));
        return false;
    }
    
    // Verificar se configuração está carregada
    if (!configLoaded) {
        Serial.println(F("[WHATSAPP] Erro: Configuração não carregada"));
        return false;
    }

    // Verificar se URL da API está configurada
    if (strlen(config.webhookUrl) == 0) {
        Serial.println(F("[WHATSAPP] Erro: URL da API não configurada"));
        return false;
    }

    // Verificar se chave API está configurada
    if (strlen(config.apiKey) == 0) {
        Serial.println(F("[WHATSAPP] Erro: Chave API não configurada"));
        return false;
    }

    // Verificar se tem internet (apenas aviso, não bloqueia o envio)
    // A verificação pode falhar mesmo com internet, então tentamos enviar sempre
    if (!hasInternet) {
        Serial.println(F("[WHATSAPP] AVISO: Verificação de internet não detectou conexão"));
        Serial.println(F("[WHATSAPP] Tentando enviar mesmo assim (pode haver internet)..."));
    }

    // Parsear URL para extrair host, porta e path
    char urlCopy[129];
    strncpy(urlCopy, config.webhookUrl, sizeof(urlCopy) - 1);
    urlCopy[sizeof(urlCopy) - 1] = '\0';

    // Remover "http://" ou "https://"
    char* hostStart = urlCopy;
    if (strncmp(urlCopy, "http://", 7) == 0) {
        hostStart = urlCopy + 7;
    } else if (strncmp(urlCopy, "https://", 8) == 0) {
        hostStart = urlCopy + 8;
    }

    // Encontrar fim do host (primeira '/' ou ':')
    char* pathStart = strchr(hostStart, '/');
    char* portStart = strchr(hostStart, ':');

    char host[65];
    int port = 80;
    char path[65] = "/";

    // Processar host e porta
    if (portStart != NULL && (pathStart == NULL || portStart < pathStart)) {
        // Tem porta especificada
        size_t hostLen = portStart - hostStart;
        strncpy(host, hostStart, hostLen);
        host[hostLen] = '\0';

        port = atoi(portStart + 1);

        if (pathStart != NULL) {
            strncpy(path, pathStart, sizeof(path) - 1);
            path[sizeof(path) - 1] = '\0';
        }
    } else if (pathStart != NULL) {
        // Sem porta, mas tem path
        size_t hostLen = pathStart - hostStart;
        strncpy(host, hostStart, hostLen);
        host[hostLen] = '\0';

        strncpy(path, pathStart, sizeof(path) - 1);
        path[sizeof(path) - 1] = '\0';
    } else {
        // Só host
        strncpy(host, hostStart, sizeof(host) - 1);
        host[sizeof(host) - 1] = '\0';
    }

    Serial.print(F("[WHATSAPP] Conectando em "));
    Serial.print(host);
    Serial.print(F(":"));
    Serial.println(port);

    // Conectar ao servidor com timeout curto (3 segundos máximo)
    // Timeout curto para não travar o menu quando não há rede
    EthernetClient client;
    unsigned long connectStart = millis();
    unsigned long connectTimeout = 3000; // 3 segundos de timeout
    
    // Tentar conectar com timeout
    bool connected = false;
    while ((millis() - connectStart) < connectTimeout && !connected) {
        connected = client.connect(host, port);
        if (!connected) {
            delay(50); // Pequeno delay antes de tentar novamente
            // Verificar se Serial está disponível (para não travar menu)
            if (Serial.available()) {
                // Se há entrada serial, abortar conexão para não travar o menu
                Serial.println(F("[WHATSAPP] Conexão abortada - entrada serial detectada"));
                client.stop();
                return false;
            }
        }
    }
    
    if (!connected) {
        Serial.println(F("[WHATSAPP] Erro: Timeout ao conectar ao servidor (3s)"));
        Serial.println(F("[WHATSAPP] Verifique a conexão de rede"));
        client.stop();
        return false;
    }

    Serial.println(F("[WHATSAPP] Conectado! Enviando requisição..."));

    // Montar chatId no formato correto
    // Entrada: "87991130207" (DDD + 9 + número)
    // Saída: "558791130207@c.us" (55 + DDD + número sem o 9)
    char chatId[25];
    char phoneFormatted[15];

    // Se número tem 11 dígitos (DDD + 9 + 8 dígitos), remover o 9
    if (strlen(phoneNumber) == 11 && phoneNumber[2] == '9') {
        // Copiar DDD (2 primeiros dígitos)
        phoneFormatted[0] = phoneNumber[0];
        phoneFormatted[1] = phoneNumber[1];
        // Pular o '9' e copiar os 8 dígitos restantes
        strcpy(phoneFormatted + 2, phoneNumber + 3);
    } else {
        // Caso contrário, usar número como está
        strcpy(phoneFormatted, phoneNumber);
    }

    snprintf(chatId, sizeof(chatId), "55%s@c.us", phoneFormatted);

    Serial.print(F("[WHATSAPP] ChatId: "));
    Serial.println(chatId);

    // Session sempre "default" (WAHA Core só suporta "default")
    const char* session = "default";

    // Escapar mensagem para JSON (converter \n em \\n, etc.)
    char escapedMessage[512];
    escapeJsonString(message, escapedMessage, sizeof(escapedMessage));

    // Montar corpo JSON (sem quebras de linha no JSON para evitar problemas)
    char jsonBody[512];
    snprintf(jsonBody, sizeof(jsonBody),
        "{\"chatId\":\"%s\",\"text\":\"%s\",\"session\":\"%s\",\"linkPreview\":false}",
        chatId, escapedMessage, session);

    int contentLength = strlen(jsonBody);

    // Enviar requisição HTTP POST
    client.print(F("POST "));
    client.print(path);
    client.println(F(" HTTP/1.1"));

    client.print(F("Host: "));
    client.println(host);

    client.println(F("Content-Type: application/json"));

    client.print(F("X-API-Key: "));
    client.println(config.apiKey);

    client.print(F("Content-Length: "));
    client.println(contentLength);

    client.println(F("Connection: close"));
    client.println();

    client.print(jsonBody);

    Serial.println(F("[WHATSAPP] Requisição enviada, aguardando resposta..."));

    // Aguardar resposta
    unsigned long timeout = millis();
    while (client.connected() && !client.available()) {
        if (millis() - timeout > 5000) {
            Serial.println(F("[WHATSAPP] Timeout aguardando resposta"));
            client.stop();
            return false;
        }
        delay(10);
    }

    // Ler resposta
    bool success = false;
    while (client.available()) {
        String line = client.readStringUntil('\n');
        Serial.print(F("[WHATSAPP] "));
        Serial.println(line);

        // Verificar código de status HTTP
        if (line.startsWith("HTTP/1.1 200") || line.startsWith("HTTP/1.1 201")) {
            success = true;
        }
    }

    client.stop();

    if (success) {
        Serial.print(F("[WHATSAPP] ✅ Mensagem enviada para "));
        Serial.println(phoneNumber);
    } else {
        Serial.print(F("[WHATSAPP] ❌ Falha ao enviar para "));
        Serial.println(phoneNumber);
    }

    return success;
}

/**
 * Envia mensagem WhatsApp para todos os contatos cadastrados
 *
 * @param message Mensagem a ser enviada
 * @return Quantidade de envios bem-sucedidos
 */
int sendWhatsAppToAllContacts(const char* message) {
    int successCount = 0;

    Serial.println(F("\n[WHATSAPP] Enviando notificação para todos os contatos..."));

    for (int i = 0; i < MAX_CONTACTS; i++) {
        // Verificar se contato está configurado (tem telefone)
        if (strlen(config.contacts[i].phone) > 0) {
            Serial.print(F("[WHATSAPP] Enviando para: "));
            Serial.print(config.contacts[i].name);
            Serial.print(F(" ("));
            Serial.print(config.contacts[i].phone);
            Serial.println(F(")"));

            if (sendWhatsAppMessage(config.contacts[i].phone, message)) {
                successCount++;
                Serial.println(F("[OK] Mensagem enviada com sucesso!"));
            } else {
                Serial.println(F("[ERRO] Falha ao enviar mensagem"));
            }

            // Intervalo de 10 segundos entre envios (exceto no último)
            if (i < MAX_CONTACTS - 1) {
                // Verificar se há mais contatos
                bool temMaisContatos = false;
                for (int j = i + 1; j < MAX_CONTACTS; j++) {
                    if (strlen(config.contacts[j].phone) > 0) {
                        temMaisContatos = true;
                        break;
                    }
                }
                
                if (temMaisContatos) {
                    Serial.println(F("[INFO] Aguardando 10 segundos antes do próximo envio..."));
                    delay(10000); // 10 segundos
                }
            }
        }
    }

    Serial.print(F("[WHATSAPP] Total enviado: "));
    Serial.print(successCount);
    Serial.println(F(" mensagens"));

    return successCount;
}

/**
 * Função de teste via Serial - Envia mensagem de teste para todos os contatos
 */
void testWhatsAppSerial() {
    Serial.println(F("\n=== TESTE DE ENVIO WHATSAPP ===\n"));
    
    // Verificar se configuração está carregada
    if (!configLoaded) {
        Serial.println(F("[ERRO] Configuração não carregada!"));
        Serial.println(F("[INFO] Use opção [7] para carregar da EEPROM"));
        return;
    }
    
    // Verificar se URL e API Key estão configurados
    if (strlen(config.webhookUrl) == 0) {
        Serial.println(F("[ERRO] URL do Webhook não configurada!"));
        Serial.println(F("[INFO] Use opção [3] para configurar API/Webhook"));
        return;
    }
    
    if (strlen(config.apiKey) == 0) {
        Serial.println(F("[ERRO] API Key não configurada!"));
        Serial.println(F("[INFO] Use opção [3] para configurar API/Webhook"));
        return;
    }
    
    // Verificar se há contatos cadastrados
    int contatosConfigurados = 0;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) {
            contatosConfigurados++;
        }
    }
    
    if (contatosConfigurados == 0) {
        Serial.println(F("[ERRO] Nenhum contato cadastrado!"));
        Serial.println(F("[INFO] Use opção [2] para configurar contatos"));
        return;
    }
    
    Serial.print(F("[INFO] Contatos encontrados: "));
    Serial.println(contatosConfigurados);
    Serial.print(F("[INFO] URL: "));
    Serial.println(config.webhookUrl);
    Serial.print(F("[INFO] Session: "));
    Serial.println(F("default (fixo)"));
    Serial.println();
    
    // Verificar conexão com internet
    if (!hasInternet) {
        Serial.println(F("[AVISO] Sem conexão com internet!"));
        Serial.println(F("[INFO] Tentando enviar mesmo assim..."));
    }
    
    // Montar mensagem de teste
    char mensagem[256];
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        unsigned long elapsed = (millis() - lastTimeSync) / 1000;
        unsigned long currentEpoch = epochTime + elapsed;
        formatDateTimePT(currentEpoch, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }
    
    snprintf(mensagem, sizeof(mensagem),
        "✅ TESTE SENTINELA\n\n"
        "🔔 Mensagem de Teste\n"
        "Sistema de notificações funcionando corretamente!\n\n"
        "📅 %s\n"
        "🏢 %s\n\n"
        "Este é um teste do sistema de alertas.",
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );
    
    Serial.println(F("[INFO] Iniciando envio de mensagens de teste..."));
    Serial.println(F("[INFO] Intervalo entre envios: 10 segundos"));
    Serial.println();
    
    // Enviar para todos os contatos
    int sucessos = sendWhatsAppToAllContacts(mensagem);
    
    Serial.println();
    Serial.println(F("=== RESULTADO DO TESTE ==="));
    Serial.print(F("Total de contatos: "));
    Serial.println(contatosConfigurados);
    Serial.print(F("Mensagens enviadas: "));
    Serial.println(sucessos);
    Serial.print(F("Falhas: "));
    Serial.println(contatosConfigurados - sucessos);
    
    if (sucessos == contatosConfigurados) {
        Serial.println(F("\n[SUCESSO] ✅ Todas as mensagens foram enviadas!"));
    } else if (sucessos > 0) {
        Serial.println(F("\n[AVISO] ⚠️ Algumas mensagens falharam"));
    } else {
        Serial.println(F("\n[ERRO] ❌ Nenhuma mensagem foi enviada"));
    }
}

/**
 * Notifica falta de energia da rede concessionária
 */
void notificarFaltaRede() {
    // Não enviar notificações durante inicialização (primeiros 10 segundos)
    if (!sistemaInicializado) {
        Serial.println(F("[NOTIFICAÇÃO] Sistema em inicialização - notificação ignorada"));
        return;
    }
    
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[NOTIFICAÇÃO] WhatsApp desabilitado. Notificação não enviada."));
        return;
    }
    
    char mensagem[256];

    // Obter timestamp atual
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    snprintf(mensagem, sizeof(mensagem),
        "🚨 ALERTA SENTINELA\n\n"
        "⚡ FALTA DE ENERGIA\n"
        "Rede Concessionária: AUSENTE\n\n"
        "📅 %s\n"
        "🏢 %s",
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    sendWhatsAppToAllContacts(mensagem);
}

/**
 * Notifica restauração da rede concessionária
 */
void notificarRestauracaoRede() {
    // Não enviar notificações durante inicialização (primeiros 10 segundos)
    if (!sistemaInicializado) {
        Serial.println(F("[NOTIFICAÇÃO] Sistema em inicialização - notificação ignorada"));
        return;
    }
    
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[NOTIFICAÇÃO] WhatsApp desabilitado. Notificação não enviada."));
        return;
    }
    
    char mensagem[256];

    // Obter timestamp atual
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    snprintf(mensagem, sizeof(mensagem),
        "✅ Sistema SENTINELA\n\n"
        "⚡ ENERGIA NORMALIZADA\n"
        "Rede Concessionária: RESTAURADA\n\n"
        "📅 %s\n"
        "🏢 %s",
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    sendWhatsAppToAllContacts(mensagem);
}

/**
 * Notifica falha no nobreak
 */
void notificarFalhaNobreak() {
    // Não enviar notificações durante inicialização (primeiros 10 segundos)
    if (!sistemaInicializado) {
        Serial.println(F("[NOTIFICAÇÃO] Sistema em inicialização - notificação ignorada"));
        return;
    }
    
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[NOTIFICAÇÃO] WhatsApp desabilitado. Notificação não enviada."));
        return;
    }
    
    char mensagem[256];

    // Obter timestamp atual
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    char statusBat[20];
    if (bateriaConectada) {
        snprintf(statusBat, sizeof(statusBat), "%.1fV", tensaoBateria);
    } else {
        strcpy(statusBat, "N/C");
    }

    snprintf(mensagem, sizeof(mensagem),
        "🔴 SENTINELA -ALERTA CRÍTICO\n\n"
        "⚠️ NOBREAK - FALHA\n"
        "Saída do Nobreak: SEM ENERGIA\n"
        "Bateria: %s\n\n"
        "📅 %s\n"
        "🏢 %s\n\n"
        "⚡ Sistema em risco de desligamento!",
        statusBat,
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    sendWhatsAppToAllContacts(mensagem);
}

/**
 * Notifica restauração do nobreak
 */
void notificarRestauracaoNobreak() {
    // Não enviar notificações durante inicialização (primeiros 10 segundos)
    if (!sistemaInicializado) {
        Serial.println(F("[NOTIFICAÇÃO] Sistema em inicialização - notificação ignorada"));
        return;
    }
    
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[NOTIFICAÇÃO] WhatsApp desabilitado. Notificação não enviada."));
        return;
    }
    
    char mensagem[256];

    // Obter timestamp atual
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    snprintf(mensagem, sizeof(mensagem),
        "✅ SENTINELA - RESTAURACAO\n\n"
        "🔋 NOBREAK - RESTAURADO\n"
        "SAIDA DO NOBREAK: NORMALIZADA\n\n"
        "📅 %s\n"
        "🏢 %s",
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    sendWhatsAppToAllContacts(mensagem);
}

/**
 * Notifica bateria fraca
 */
void notificarBateriaFraca() {
    // Não enviar notificações durante inicialização (primeiros 10 segundos)
    if (!sistemaInicializado) {
        Serial.println(F("[NOTIFICAÇÃO] Sistema em inicialização - notificação ignorada"));
        return;
    }
    
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[NOTIFICAÇÃO] WhatsApp desabilitado. Notificação não enviada."));
        return;
    }
    
    char mensagem[256];

    // Obter timestamp atual
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    snprintf(mensagem, sizeof(mensagem),
        "⚠️ AVISO SENTINELA\n\n"
        "🔋 BATERIA FRACA\n"
        "Tensão: %.1fV\n"
        "Status: FRACA (20-22V)\n\n"
        "📅 %s\n"
        "🏢 %s\n\n"
        "⚡ Recomenda-se verificar baterias!",
        tensaoBateria,
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    sendWhatsAppToAllContacts(mensagem);
}

/**
 * Notifica bateria crítica
 */
void notificarBateriaCritica() {
    // Não enviar notificações durante inicialização (primeiros 10 segundos)
    if (!sistemaInicializado) {
        Serial.println(F("[NOTIFICAÇÃO] Sistema em inicialização - notificação ignorada"));
        return;
    }
    
    // Verificar se WhatsApp está habilitado
    if (!config.whatsappEnabled) {
        Serial.println(F("[NOTIFICAÇÃO] WhatsApp desabilitado. Notificação não enviada."));
        return;
    }
    
    char mensagem[256];

    // Obter timestamp atual
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    snprintf(mensagem, sizeof(mensagem),
        "⚠️ ALERTA SENTINELA\n\n"
        "🔋 BATERIA CRÍTICA\n"
        "Tensão: %.1fV\n"
        "Status: CRÍTICO (< 20V)\n\n"
        "📅 %s\n"
        "🏢 %s\n\n"
        "⚡ Risco de desligamento iminente!",
        tensaoBateria,
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    sendWhatsAppToAllContacts(mensagem);
}

// ============ SERVIDOR HTTP ============

// Função removida - autenticação agora é feita em handleHTTPRequest

void sendHTTPAuthRequest(EthernetClient& client) {
    client.println(F("HTTP/1.1 401 Unauthorized"));
    client.println(F("WWW-Authenticate: Basic realm=\"Sentinela Config\""));
    client.println(F("Content-Type: text/html"));
    client.println(F("Connection: close"));
    client.println();
    
    client.println(F("<!DOCTYPE html><html><head>"));
    client.println(F("<title>401 - Acesso Negado</title>"));
    client.println(F("<meta charset='UTF-8'>"));
    client.println(F("<meta name='viewport' content='width=device-width, initial-scale=1'>"));
    sendCSS(client);
    client.println(F("</head><body>"));
    
    client.println(F("<div class='header'>"));
    client.println(F("<h1>SENTINELA IS-2560</h1>"));
    client.println(F("</div>"));
    
    client.println(F("<div class='container'>"));
    client.println(F("<div class='card' style='text-align: center; padding: 40px;'>"));
    client.println(F("<h2 style='color: #dc3545; font-size: 36px; margin-bottom: 20px;'>🔒 401</h2>"));
    client.println(F("<p style='font-size: 18px; color: #6c757d; margin-bottom: 15px;'>Acesso Negado</p>"));
    client.println(F("<p style='color: #856404; background: #fff3cd; padding: 15px; border-radius: 5px; border-left: 4px solid #ffc107; margin: 20px 0;'>"));
    client.println(F("Autenticação necessária. Por favor, informe usuário e senha."));
    client.println(F("</p>"));
    client.println(F("<p style='color: #2c3e50; margin-top: 30px;'><strong>Usuário:</strong> admin (ou deixe vazio)<br>"));
    client.println(F("<strong>Senha:</strong> sentinel@2560</p>"));
    client.println(F("</div></div>"));
    
    client.println(F("</body></html>"));
}

void handleHTTPRequest(EthernetClient& client) {
    String request = "";
    String authHeader = "";
    bool authFound = false;
    
    // Ler requisição completa
    while (client.available()) {
        String line = client.readStringUntil('\n');
        line.trim();
        request += line + "\n";
        
        // Procurar cabeçalho de autenticação
        if (line.startsWith("Authorization: Basic ")) {
            authHeader = line.substring(21);
            authFound = true;
        }
        
        // Fim dos cabeçalhos
        if (line.length() == 0) break;
        
        if (request.length() > 500) break; // Limitar tamanho
    }
    
    // Verificar autenticação
    // Base64 de "admin:sentinel@2560" = "YWRtaW46c2VudGluZWxAMjU2MA=="
    // Base64 de ":sentinel@2560" (sem user) = "OnNlbnRpbmVsQDI1NjA="
    if (!authFound || (authHeader != "YWRtaW46c2VudGluZWxAMjU2MA==" && authHeader != "OnNlbnRpbmVsQDI1NjA=")) {
        sendHTTPAuthRequest(client);
        return;
    }
    
    // Processar requisição
    if (request.indexOf("GET / ") >= 0 || request.indexOf("GET /index") >= 0) {
        sendDashboardPage(client);
    } else if (request.indexOf("GET /config") >= 0) {
        sendConfigPage(client);
    } else if (request.indexOf("POST /config") >= 0) {
        processConfigPost(client, request);
    } else if (request.indexOf("GET /api/status") >= 0) {
        sendAPIStatus(client);
    } else if (request.indexOf("POST /api/test-whatsapp") >= 0) {
        testWhatsAppAPI(client, request);
    } else {
        send404Page(client);
    }
}

void testWhatsAppAPI(EthernetClient& client, String& request) {
    // Enviar mensagem de teste para todos os contatos cadastrados
    Serial.println(F("\n[HTTP] Teste de WhatsApp solicitado via API"));

    // Cabeçalho HTTP
    client.println(F("HTTP/1.1 200 OK"));
    client.println(F("Content-Type: application/json"));
    client.println(F("Connection: close"));
    client.println();

    // Verificar se configuração está carregada
    if (!configLoaded) {
        client.println(F("{\"success\":false,\"error\":\"Configuração não carregada\"}"));
        return;
    }

    // Verificar se há contatos cadastrados
    int contatosConfigurados = 0;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) {
            contatosConfigurados++;
        }
    }

    if (contatosConfigurados == 0) {
        client.println(F("{\"success\":false,\"error\":\"Nenhum contato cadastrado\"}"));
        return;
    }

    // Enviar mensagem de teste
    char mensagem[256];
    char timestamp[25];
    if (ntpSynced && epochTime > 0) {
        formatDateTimePT(epochTime, timestamp, sizeof(timestamp));
    } else {
        strcpy(timestamp, "Data/hora não sincronizada");
    }

    snprintf(mensagem, sizeof(mensagem),
        "✅ TESTE SENTINELA\n\n"
        "🔔 Mensagem de Teste\n"
        "Sistema de notificações funcionando corretamente!\n\n"
        "📅 %s\n"
        "🏢 %s\n\n"
        "Este é um teste do sistema de alertas.",
        timestamp,
        strlen(config.empresaNome) > 0 ? config.empresaNome : "Não configurado"
    );

    int sucessos = sendWhatsAppToAllContacts(mensagem);

    // Resposta JSON
    client.print(F("{\"success\":true,\"message\":\"Teste enviado\",\"contacts\":"));
    client.print(contatosConfigurados);
    client.print(F(",\"sent\":"));
    client.print(sucessos);
    client.println(F("}"));

    Serial.print(F("[HTTP] Teste concluído: "));
    client.print(sucessos);
    Serial.print(F(" de "));
    Serial.print(contatosConfigurados);
    Serial.println(F(" mensagens enviadas"));
}

void sendCSS(EthernetClient& client) {
    client.println(F("<style>"));
    client.println(F("* { margin: 0; padding: 0; box-sizing: border-box; }"));
    client.println(F("body { font-family: 'Segoe UI', Tahoma, Geneva, Verdana, sans-serif; background: #f5f5f5; color: #333; }"));
    client.println(F(".header { background: #0066cc; color: white; padding: 15px 20px; box-shadow: 0 2px 5px rgba(0,0,0,0.1); }"));
    client.println(F(".header h1 { font-size: 24px; font-weight: 600; }"));
    client.println(F(".header .subtitle { font-size: 14px; opacity: 0.9; margin-top: 5px; }"));
    client.println(F(".nav { background: #2c3e50; padding: 10px 20px; }"));
    client.println(F(".nav a { color: white; text-decoration: none; margin-right: 20px; padding: 8px 15px; display: inline-block; border-radius: 3px; }"));
    client.println(F(".nav a:hover { background: #34495e; }"));
    client.println(F(".nav a.active { background: #0066cc; }"));
    client.println(F(".container { max-width: 1200px; margin: 20px auto; padding: 0 20px; }"));
    client.println(F(".card { background: white; border-radius: 8px; padding: 20px; margin-bottom: 20px; box-shadow: 0 2px 8px rgba(0,0,0,0.1); }"));
    client.println(F(".card h2 { color: #0066cc; font-size: 20px; margin-bottom: 15px; border-bottom: 2px solid #e0e0e0; padding-bottom: 10px; }"));
    client.println(F(".info-grid { display: grid; grid-template-columns: repeat(auto-fit, minmax(250px, 1fr)); gap: 15px; }"));
    client.println(F(".info-item { padding: 15px; background: #f8f9fa; border-left: 4px solid #0066cc; border-radius: 4px; }"));
    client.println(F(".info-item strong { color: #2c3e50; display: block; margin-bottom: 5px; font-size: 14px; }"));
    client.println(F(".info-item span { color: #0066cc; font-size: 16px; font-weight: 600; }"));
    client.println(F(".status-badge { display: inline-block; padding: 5px 12px; border-radius: 20px; font-size: 12px; font-weight: 600; }"));
    client.println(F(".status-ok { background: #d4edda; color: #155724; }"));
    client.println(F(".status-warn { background: #fff3cd; color: #856404; }"));
    client.println(F(".btn { display: inline-block; padding: 10px 20px; background: #0066cc; color: white; text-decoration: none; border-radius: 5px; margin: 5px; transition: background 0.3s; }"));
    client.println(F(".btn:hover { background: #0052a3; }"));
    client.println(F(".btn-secondary { background: #6c757d; }"));
    client.println(F(".btn-secondary:hover { background: #5a6268; }"));
    client.println(F("table { width: 100%; border-collapse: collapse; margin-top: 15px; }"));
    client.println(F("table th { background: #0066cc; color: white; padding: 12px; text-align: left; }"));
    client.println(F("table td { padding: 12px; border-bottom: 1px solid #e0e0e0; }"));
    client.println(F("table tr:hover { background: #f8f9fa; }"));
    client.println(F(".footer { text-align: center; padding: 20px; color: #6c757d; font-size: 12px; }"));
    client.println(F("form { margin: 20px 0; }"));
    client.println(F(".form-group { margin-bottom: 15px; }"));
    client.println(F(".form-group label { display: block; margin-bottom: 5px; color: #2c3e50; font-weight: 600; }"));
    client.println(F(".form-group input, .form-group select { width: 100%; padding: 10px; border: 1px solid #ddd; border-radius: 4px; font-size: 14px; }"));
    client.println(F(".form-group input:focus, .form-group select:focus { outline: none; border-color: #0066cc; }"));
    client.println(F(".form-row { display: grid; grid-template-columns: repeat(auto-fit, minmax(200px, 1fr)); gap: 15px; }"));
    client.println(F(".alert { padding: 15px; border-radius: 5px; margin: 15px 0; }"));
    client.println(F(".alert-success { background: #d4edda; color: #155724; border-left: 4px solid #28a745; }"));
    client.println(F(".alert-error { background: #f8d7da; color: #721c24; border-left: 4px solid #dc3545; }"));
    client.println(F(".section { margin-bottom: 30px; }"));
    client.println(F(".section-title { color: #0066cc; font-size: 18px; margin-bottom: 15px; padding-bottom: 10px; border-bottom: 2px solid #e0e0e0; }"));
    client.println(F("@media (max-width: 768px) { .info-grid { grid-template-columns: 1fr; } .form-row { grid-template-columns: 1fr; } }"));
    client.println(F("</style>"));
}

void sendDashboardPage(EthernetClient& client) {
    client.println(F("HTTP/1.1 200 OK"));
    client.println(F("Content-Type: text/html"));
    client.println(F("Connection: close"));
    client.println();
    
    client.println(F("<!DOCTYPE html><html><head>"));
    client.println(F("<title>Sentinela - Dashboard</title>"));
    client.println(F("<meta charset='UTF-8'>"));
    client.println(F("<meta name='viewport' content='width=device-width, initial-scale=1'>"));
    sendCSS(client);
    client.println(F("</head><body>"));
    
    // Header
    client.println(F("<div class='header'>"));
    client.println(F("<h1>SENTINELA IS-2560</h1>"));
    client.println(F("<div class='subtitle'>Sistema de Monitoramento de Energia - Innersoft Tecnologia</div>"));
    client.println(F("</div>"));
    
    // Navigation
    client.println(F("<div class='nav'>"));
    client.println(F("<a href='/' class='active'>Dashboard</a>"));
    client.println(F("<a href='/config'>Configurações</a>"));
    client.println(F("<a href='/api/status'>API</a>"));
    client.println(F("</div>"));
    
    // Container
    client.println(F("<div class='container'>"));
    
    // Status Card
    client.println(F("<div class='card'>"));
    client.println(F("<h2>Status do Sistema</h2>"));
    client.println(F("<div class='info-grid'>"));
    
    // EEPROM
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>EEPROM</strong>"));
    client.print(F("<span class='status-badge "));
    client.print(configLoaded ? F("status-ok") : F("status-warn"));
    client.print(F("'>"));
    client.print(configLoaded ? F("Configurado") : F("Padrão"));
    client.println(F("</span></div>"));
    
    // Rede
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Rede</strong>"));
    client.print(F("<span>"));
    client.print(config.network.useDHCP ? F("DHCP") : F("IP Estático"));
    if (!config.network.useDHCP) {
        client.print(F(" - "));
        for (int i = 0; i < 4; i++) {
            client.print(config.network.ip[i]);
            if (i < 3) client.print('.');
        }
    }
    client.println(F("</span></div>"));
    
    // Contatos
    int contactCount = 0;
    for (int i = 0; i < MAX_CONTACTS; i++) {
        if (strlen(config.contacts[i].phone) > 0) contactCount++;
    }
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Contatos WhatsApp</strong>"));
    client.print(F("<span>"));
    client.print(contactCount);
    client.print(F("/"));
    client.print(MAX_CONTACTS);
    client.println(F("</span></div>"));
    
    // Heartbeat
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Heartbeat</strong>"));
    client.print(F("<span>"));
    client.print(config.heartbeatInterval / 1000);
    client.println(F(" segundos</span></div>"));
    
    client.println(F("</div></div>")); // Fecha info-grid e card
    
    // Contatos Card (se houver)
    if (contactCount > 0) {
        client.println(F("<div class='card'>"));
        client.println(F("<h2>Contatos Cadastrados</h2>"));
        client.println(F("<table>"));
        client.println(F("<tr><th>#</th><th>Telefone</th><th>Nome</th></tr>"));
        int idx = 1;
        for (int i = 0; i < MAX_CONTACTS; i++) {
            if (strlen(config.contacts[i].phone) > 0) {
                client.print(F("<tr><td>"));
                client.print(idx++);
                client.print(F("</td><td>"));
                client.print(config.contacts[i].phone);
                client.print(F("</td><td>"));
                client.print(config.contacts[i].name);
                client.println(F("</td></tr>"));
            }
        }
        client.println(F("</table></div>"));
    }

    // Card de Monitoramento de Energia (TEMPO REAL)
    client.println(F("<div class='card'>"));
    client.println(F("<h2>Monitoramento de Energia <span id='status-indicator' style='font-size:12px;color:#28a745;'>●</span></h2>"));
    client.println(F("<div class='info-grid'>"));

    // Rede Concessionária
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Rede Concessionária</strong>"));
    client.println(F("<span id='rede-status' class='status-badge status-ok'>Carregando...</span>"));
    client.println(F("</div>"));

    // Nobreak
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Nobreak Saída</strong>"));
    client.println(F("<span id='nobreak-status' class='status-badge status-ok'>Carregando...</span>"));
    client.println(F("</div>"));

    // Bateria - Tensão
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Bateria Tensão</strong>"));
    client.println(F("<span id='bateria-tensao'>--</span>"));
    client.println(F("</div>"));

    // Bateria - Status
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Bateria Status</strong>"));
    client.println(F("<span id='bateria-status' class='status-badge status-warn'>--</span>"));
    client.println(F("</div>"));

    // Quedas de Rede
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Quedas Rede</strong>"));
    client.println(F("<span id='quedas-rede'>0</span>"));
    client.println(F("</div>"));

    // Quedas de Nobreak
    client.println(F("<div class='info-item'>"));
    client.println(F("<strong>Quedas Nobreak</strong>"));
    client.println(F("<span id='quedas-nobreak'>0</span>"));
    client.println(F("</div>"));

    client.println(F("</div></div>")); // Fecha info-grid e card

    client.println(F("</div>")); // Fecha container

    // Footer
    client.println(F("<div class='footer'>"));
    client.println(F("Sentinela IS-2560 &copy; 2025 - Innersoft Tecnologia"));
    client.println(F("</div>"));

    // JavaScript para atualização em tempo real
    client.println(F("<script>"));
    client.println(F("function updateStatus(){"));
    client.println(F("var x=new XMLHttpRequest();"));
    client.println(F("x.onload=function(){"));
    client.println(F("if(x.status==200){"));
    client.println(F("try{"));
    client.println(F("var d=JSON.parse(x.responseText);"));

    // Atualizar Rede
    client.println(F("var r=document.getElementById('rede-status');"));
    client.println(F("r.className='status-badge '+(d.energia.rede?'status-ok':'status-error');"));
    client.println(F("r.textContent=d.energia.rede?'✓ OK':'✗ FALTA';"));

    // Atualizar Nobreak
    client.println(F("var n=document.getElementById('nobreak-status');"));
    client.println(F("n.className='status-badge '+(d.energia.nobreak?'status-ok':'status-error');"));
    client.println(F("n.textContent=d.energia.nobreak?'✓ OK':'✗ FALTA';"));

    // Atualizar Bateria Tensão
    client.println(F("var bt=document.getElementById('bateria-tensao');"));
    client.println(F("if(d.bateria.conectada){"));
    client.println(F("bt.innerHTML='<span>'+d.bateria.tensao.toFixed(2)+' V</span>';"));
    client.println(F("}else{"));
    client.println(F("bt.innerHTML='<span class=\"status-badge status-warn\">N/C</span>';"));
    client.println(F("}"));

    // Atualizar Bateria Status
    client.println(F("var bs=document.getElementById('bateria-status');"));
    client.println(F("if(!d.bateria.conectada){"));
    client.println(F("bs.className='status-badge status-warn';bs.textContent='DESCONECTADA';"));
    client.println(F("}else{"));
    client.println(F("var st=d.bateria.status;"));
    client.println(F("if(st=='CRITICA'){bs.className='status-badge status-error';}"));
    client.println(F("else if(st=='FRACA'){bs.className='status-badge status-warn';}"));
    client.println(F("else{bs.className='status-badge status-ok';}"));
    client.println(F("bs.textContent=st;"));
    client.println(F("}"));

    // Atualizar Quedas
    client.println(F("document.getElementById('quedas-rede').textContent=d.energia.redeQuedas;"));
    client.println(F("document.getElementById('quedas-nobreak').textContent=d.energia.nobreakQuedas;"));

    // Indicador online
    client.println(F("document.getElementById('status-indicator').style.color='#28a745';"));

    client.println(F("}catch(e){console.error(e);}"));
    client.println(F("}else{"));
    client.println(F("document.getElementById('status-indicator').style.color='#dc3545';"));
    client.println(F("}"));
    client.println(F("};"));
    client.println(F("x.open('GET','/api/status',true);"));
    client.println(F("x.send();"));
    client.println(F("}"));
    client.println(F("updateStatus();"));
    client.println(F("setInterval(updateStatus,2000);"));  // Atualizar a cada 2 segundos
    client.println(F("</script>"));

    client.println(F("</body></html>"));
}

void sendConfigPage(EthernetClient& client) {
    // Sempre tentar carregar dados da EEPROM antes de exibir a página
    // Isso garante que os valores exibidos sejam os mais recentes salvos
    bool loaded = loadConfigFromEEPROM();
    if (loaded) {
        configLoaded = true;
        configChanged = false;
        Serial.println(F("[WEB] Dados carregados da EEPROM para exibição"));
    } else {
        Serial.println(F("[WEB] EEPROM não disponível, usando valores atuais"));
    }
    
    client.println(F("HTTP/1.1 200 OK"));
    client.println(F("Content-Type: text/html"));
    client.println(F("Connection: close"));
    client.println();
    
    client.println(F("<!DOCTYPE html><html><head>"));
    client.println(F("<title>Sentinela - Configurações</title>"));
    client.println(F("<meta charset='UTF-8'>"));
    client.println(F("<meta name='viewport' content='width=device-width, initial-scale=1'>"));
    sendCSS(client);
    client.println(F("</head><body>"));
    
    // Header
    client.println(F("<div class='header'>"));
    client.println(F("<h1>SENTINELA IS-2560</h1>"));
    client.println(F("<div class='subtitle'>Sistema de Monitoramento de Energia - Innersoft Tecnologia</div>"));
    client.println(F("</div>"));
    
    // Navigation
    client.println(F("<div class='nav'>"));
    client.println(F("<a href='/'>Dashboard</a>"));
    client.println(F("<a href='/config' class='active'>Configurações</a>"));
    client.println(F("<a href='/api/status'>API</a>"));
    client.println(F("</div>"));
    
    // Container
    client.println(F("<div class='container'>"));
    
    // Formulário principal
    client.println(F("<form method='POST' action='/config'>"));
    
    // Seção 1: Rede
    client.println(F("<div class='card section'>"));
    client.println(F("<h2 class='section-title'>🌐 Configuração de Rede</h2>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>Modo de Rede:</label>"));
    client.print(F("<select name='network_mode'>"));
    client.print(F("<option value='dhcp'"));
    if (config.network.useDHCP) client.print(F(" selected"));
    client.println(F(">DHCP (Automático)</option>"));
    client.print(F("<option value='static'"));
    if (!config.network.useDHCP) client.print(F(" selected"));
    client.println(F(">IP Estático</option>"));
    client.println(F("</select>"));
    client.println(F("</div>"));
    
    client.println(F("<div id='static_ip' style='display: "));
    client.print(config.network.useDHCP ? F("none") : F("block"));
    client.println(F(";'>"));
    client.println(F("<div class='form-row'>"));
    client.println(F("<div class='form-group'><label>IP:</label>"));
    client.print(F("<input type='text' name='ip' value='"));
    client.print(config.network.ip[0]);
    client.print('.');
    client.print(config.network.ip[1]);
    client.print('.');
    client.print(config.network.ip[2]);
    client.print('.');
    client.print(config.network.ip[3]);
    client.println(F("' placeholder='192.168.1.100'></div>"));
    
    client.println(F("<div class='form-group'><label>Gateway:</label>"));
    client.print(F("<input type='text' name='gateway' value='"));
    client.print(config.network.gateway[0]);
    client.print('.');
    client.print(config.network.gateway[1]);
    client.print('.');
    client.print(config.network.gateway[2]);
    client.print('.');
    client.print(config.network.gateway[3]);
    client.println(F("' placeholder='192.168.1.1'></div>"));
    client.println(F("</div>"));
    
    client.println(F("<div class='form-row'>"));
    client.println(F("<div class='form-group'><label>Subnet:</label>"));
    client.print(F("<input type='text' name='subnet' value='"));
    client.print(config.network.subnet[0]);
    client.print('.');
    client.print(config.network.subnet[1]);
    client.print('.');
    client.print(config.network.subnet[2]);
    client.print('.');
    client.print(config.network.subnet[3]);
    client.println(F("' placeholder='255.255.255.0'></div>"));
    
    client.println(F("<div class='form-group'><label>DNS:</label>"));
    client.print(F("<input type='text' name='dns' value='"));
    client.print(config.network.dns[0]);
    client.print('.');
    client.print(config.network.dns[1]);
    client.print('.');
    client.print(config.network.dns[2]);
    client.print('.');
    client.print(config.network.dns[3]);
    client.println(F("' placeholder='8.8.8.8'></div>"));
    client.println(F("</div></div>"));
    client.println(F("</div>"));
    client.flush(); // Força envio do buffer

    // Seção 2: Contatos WhatsApp
    client.println(F("<div class='card section'>"));
    client.println(F("<h2 class='section-title'>📱 Contatos WhatsApp</h2>"));
    client.println(F("<p style='color: #6c757d; margin-bottom: 15px;'>"));
    client.println(F("ℹ️ <b>Formato:</b> DDD + 9 + número (ex: 87991130207)<br>"));
    client.println(F("O sistema converterá automaticamente para o formato do WhatsApp."));
    client.println(F("</p>"));
    for (int i = 0; i < MAX_CONTACTS; i++) {
        client.print(F("<div class='form-row'>"));
        client.print(F("<div class='form-group'><label>Contato "));
        client.print(i + 1);
        client.println(F(" - Telefone:</label>"));
        client.print(F("<input type='text' name='contact_phone_"));
        client.print(i);
        client.print(F("' value='"));
        client.print(config.contacts[i].phone);
        client.println(F("' placeholder='87991130207' maxlength='11' pattern='[0-9]{11}'></div>"));

        client.print(F("<div class='form-group'><label>Contato "));
        client.print(i + 1);
        client.println(F(" - Nome:</label>"));
        client.print(F("<input type='text' name='contact_name_"));
        client.print(i);
        client.print(F("' value='"));
        client.print(config.contacts[i].name);
        client.println(F("' placeholder='Nome do contato' maxlength='50'></div>"));
        client.println(F("</div>"));
    }
    client.println(F("</div>"));
    client.flush(); // Força envio do buffer

    // Seção 3: Dados da Empresa
    client.println(F("<div class='card section'>"));
    client.println(F("<h2 class='section-title'>🏢 Dados da Empresa</h2>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>CPF ou CNPJ:</label>"));
    client.print(F("<input type='text' name='empresa_cpfcnpj' value='"));
    client.print(config.empresaCpfCnpj);
    client.println(F("' placeholder='00000000000 ou 00000000000000' maxlength='18'>"));
    client.println(F("</div>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>Nome ou Razão Social:</label>"));
    client.print(F("<input type='text' name='empresa_nome' value='"));
    client.print(config.empresaNome);
    client.println(F("' placeholder='Nome da empresa ou razão social' maxlength='100'>"));
    client.println(F("</div>"));
    client.println(F("</div>"));
    client.flush(); // Força envio do buffer

    // Seção 4: API/Webhook
    client.println(F("<div class='card section'>"));
    client.println(F("<h2 class='section-title'>🔗 API/Webhook WAHA</h2>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>URL do Webhook:</label>"));
    client.print(F("<input type='text' name='webhook_url' value='"));
    client.print(config.webhookUrl);
    client.println(F("' placeholder='http://chatfacil.net.br:3000/api/sendText' maxlength='128'>"));
    client.println(F("</div>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>API Key (X-API-Key):</label>"));
    client.print(F("<input type='password' name='api_key' value='"));
    client.print(config.apiKey);
    client.println(F("' placeholder='innersoft2025_waha_api_key_secure' maxlength='64'>"));
    client.println(F("</div>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>Session WAHA:</label>"));
    client.print(F("<input type='text' name='waha_session' value='"));
    client.print(config.wahaSession);
    client.println(F("' placeholder='default' maxlength='20' readonly>"));
    client.println(F("<small style='color: #6c757d;'>Sempre 'default' (WAHA Core)</small>"));
    client.println(F("</div>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>Status WhatsApp:</label>"));
    client.print(F("<label class='switch'><input type='checkbox' name='whatsapp_enabled' "));
    if (config.whatsappEnabled) {
        client.print(F("checked"));
    }
    client.println(F("><span class='slider'></span></label>"));
    client.println(F("<small style='color: #6c757d;'>Habilitar/Desabilitar envio de mensagens WhatsApp</small>"));
    client.println(F("</div>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<button type='button' onclick='testWhatsApp()' class='btn btn-secondary' style='width: 100%;'>"));
    client.println(F("📱 Testar Envio WhatsApp"));
    client.println(F("</button>"));
    client.println(F("<div id='test-result' style='margin-top: 10px; padding: 10px; border-radius: 5px; display: none;'></div>"));
    client.println(F("</div>"));
    client.println(F("</div>"));
    client.flush(); // Força envio do buffer

    // Seção 5: Heartbeat
    client.println(F("<div class='card section'>"));
    client.println(F("<h2 class='section-title'>💓 Heartbeat</h2>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>Intervalo (segundos):</label>"));
    client.print(F("<input type='number' name='heartbeat' value='"));
    client.print(config.heartbeatInterval / 1000);
    client.println(F("' min='1' max='3600' placeholder='300'>"));
    client.println(F("<small style='color: #6c757d;'>Intervalo entre heartbeats (1 a 3600 segundos)</small>"));
    client.println(F("</div>"));
    client.println(F("</div>"));
    
    // Seção 6: Fuso Horário
    client.println(F("<div class='card section'>"));
    client.println(F("<h2 class='section-title'>🕐 Fuso Horário</h2>"));
    client.println(F("<div class='form-group'>"));
    client.println(F("<label>Fuso Horário do Brasil:</label>"));
    client.println(F("<select name='timezone'>"));
    
    // Opções de fuso horário do Brasil
    int currentTz = config.timezoneOffset;
    client.print(F("<option value='-2'"));
    if (currentTz == -2) client.print(F(" selected"));
    client.println(F(">Fernando de Noronha (UTC-2)</option>"));
    
    client.print(F("<option value='-3'"));
    if (currentTz == -3) client.print(F(" selected"));
    client.println(F(">Brasília - Horário de Brasília (UTC-3)</option>"));
    
    client.print(F("<option value='-4'"));
    if (currentTz == -4) client.print(F(" selected"));
    client.println(F(">Manaus - Amazonas (UTC-4)</option>"));
    
    client.print(F("<option value='-5'"));
    if (currentTz == -5) client.print(F(" selected"));
    client.println(F(">Rio Branco - Acre (UTC-5)</option>"));
    
    client.println(F("</select>"));
    client.println(F("</div>"));
    client.println(F("</div>"));
    client.flush(); // Força envio do buffer

    // Botões de ação
    client.println(F("<div class='card'>"));
    client.print(F("<p style='color: #6c757d; margin-bottom: 15px;'>Status: "));
    if (configLoaded) {
        client.println(F("<span style='color: #28a745; font-weight: 600;'>✓ Configuração carregada da EEPROM</span></p>"));
    } else {
        client.println(F("<span style='color: #ffc107; font-weight: 600;'>⚠ Usando configuração padrão (EEPROM não configurada)</span></p>"));
    }
    if (configChanged) {
        client.println(F("<p style='color: #856404; background: #fff3cd; padding: 10px; border-radius: 5px; margin-bottom: 15px;'>"));
        client.println(F("⚠️ Há alterações não salvas. Clique em 'Salvar' para gravar na EEPROM."));
        client.println(F("</p>"));
    }
    client.println(F("<div style='display: flex; gap: 10px; flex-wrap: wrap;'>"));
    client.println(F("<button type='submit' name='action' value='save' class='btn'>💾 Salvar na EEPROM</button>"));
    client.println(F("<button type='submit' name='action' value='load' class='btn btn-secondary'>📥 Recarregar da EEPROM</button>"));
    client.println(F("<button type='submit' name='action' value='reset' class='btn btn-secondary'>🔄 Reset para Padrões</button>"));
    client.println(F("</div>"));
    client.println(F("</div>"));
    
    client.println(F("</form>"));
    
    // JavaScript para mostrar/ocultar IP estático e testar WhatsApp
    client.println(F("<script>"));
    client.println(F("console.log('[SENTINELA] JavaScript carregado');"));
    client.println(F("document.querySelector('[name=network_mode]').addEventListener('change', function() {"));
    client.println(F("  console.log('[NET] Modo alterado para:', this.value);"));
    client.println(F("  document.getElementById('static_ip').style.display = this.value === 'static' ? 'block' : 'none';"));
    client.println(F("});"));

    // Adicionar listener para o formulário de configuração
    client.println(F("document.addEventListener('DOMContentLoaded', function() {"));
    client.println(F("  console.log('[FORM] DOM carregado');"));
    client.println(F("  var form = document.querySelector('form');"));
    client.println(F("  if (form) {"));
    client.println(F("    form.addEventListener('submit', function(e) {"));
    client.println(F("      console.log('[FORM] Enviando formulário...');"));
    client.println(F("      var formData = new FormData(this);"));
    client.println(F("      console.log('[FORM] Dados do formulário:');"));
    client.println(F("      for (var pair of formData.entries()) {"));
    client.println(F("        console.log('  - ' + pair[0] + ':', pair[1]);"));
    client.println(F("      }"));
    client.println(F("    });"));
    client.println(F("  }"));
    client.println(F("});"));

    client.println(F("function testWhatsApp() {"));
    client.println(F("  console.log('[WHATSAPP] Iniciando teste...');"));
    client.println(F("  var resultDiv = document.getElementById('test-result');"));
    client.println(F("  resultDiv.style.display = 'block';"));
    client.println(F("  resultDiv.style.background = '#cce5ff';"));
    client.println(F("  resultDiv.style.color = '#004085';"));
    client.println(F("  resultDiv.innerHTML = '⏳ Enviando mensagem de teste...';"));
    client.println(F("  console.log('[WHATSAPP] Fazendo requisição POST para /api/test-whatsapp');"));
    client.println(F("  fetch('/api/test-whatsapp', { method: 'POST' })"));
    client.println(F("    .then(r => {"));
    client.println(F("      console.log('[WHATSAPP] Resposta recebida, status:', r.status);"));
    client.println(F("      return r.json();"));
    client.println(F("    })"));
    client.println(F("    .then(data => {"));
    client.println(F("      console.log('[WHATSAPP] Dados JSON:', data);"));
    client.println(F("      if (data.success) {"));
    client.println(F("        console.log('[WHATSAPP] ✅ Sucesso! Enviado:', data.sent, 'de', data.contacts);"));
    client.println(F("        resultDiv.style.background = '#d4edda';"));
    client.println(F("        resultDiv.style.color = '#155724';"));
    client.println(F("        resultDiv.innerHTML = '✅ Teste enviado! ' + data.sent + ' de ' + data.contacts + ' mensagens enviadas.';"));
    client.println(F("      } else {"));
    client.println(F("        console.error('[WHATSAPP] ❌ Erro:', data.error);"));
    client.println(F("        resultDiv.style.background = '#f8d7da';"));
    client.println(F("        resultDiv.style.color = '#721c24';"));
    client.println(F("        resultDiv.innerHTML = '❌ Erro: ' + data.error;"));
    client.println(F("      }"));
    client.println(F("    })"));
    client.println(F("    .catch(err => {"));
    client.println(F("      console.error('[WHATSAPP] ❌ Exceção:', err);"));
    client.println(F("      resultDiv.style.background = '#f8d7da';"));
    client.println(F("      resultDiv.style.color = '#721c24';"));
    client.println(F("      resultDiv.innerHTML = '❌ Falha na requisição: ' + err;"));
    client.println(F("    });"));
    client.println(F("}"));
    client.println(F("</script>"));
    
    client.println(F("</div>")); // Fecha container
    
    // Footer
    client.println(F("<div class='footer'>"));
    client.println(F("Sentinela IS-2560 &copy; 2025 - Innersoft Tecnologia"));
    client.println(F("</div>"));
    
    client.println(F("</body></html>"));
}

void processConfigPost(EthernetClient& client, String& request) {
    // Ler Content-Length
    int contentLength = 0;
    int contentLengthPos = request.indexOf("Content-Length: ");
    if (contentLengthPos >= 0) {
        String lengthStr = request.substring(contentLengthPos + 16);
        lengthStr = lengthStr.substring(0, lengthStr.indexOf('\n'));
        lengthStr.trim();
        contentLength = lengthStr.toInt();
    }
    
    // Ler body do POST
    String body = "";
    int bodyStart = request.indexOf("\r\n\r\n");
    if (bodyStart >= 0) {
        body = request.substring(bodyStart + 4);
    }
    
    // Ler dados restantes se necessário (aguardar um pouco para dados chegarem)
    delay(100);
    unsigned long timeout = millis() + 2000;
    while (client.available() && body.length() < contentLength && millis() < timeout) {
        char c = client.read();
        if (c >= 32 || c == '\n' || c == '\r') { // Ignorar caracteres de controle inválidos
            body += c;
        }
    }
    
    // Debug: Mostrar body recebido
    Serial.println(F("\n[WEB] POST recebido:"));
    Serial.print(F("Content-Length: "));
    Serial.println(contentLength);
    Serial.print(F("Body length: "));
    Serial.println(body.length());
    Serial.println(F("Body:"));
    Serial.println(body);
    Serial.println(F("---"));

    // Parsear dados do formulário
    String action = "";
    bool success = false;
    String errorMsg = "";

    // Processar cada campo
    int pos = 0;
    while (pos < body.length()) {
        int ampPos = body.indexOf('&', pos);
        String pair = (ampPos > 0) ? body.substring(pos, ampPos) : body.substring(pos);
        pos = (ampPos > 0) ? ampPos + 1 : body.length();
        
        int eqPos = pair.indexOf('=');
        if (eqPos > 0) {
            String key = pair.substring(0, eqPos);
            String value = pair.substring(eqPos + 1);
            // Decodificar URL encoding
            value.replace("+", " ");
            value.replace("%20", " ");
            value.replace("%21", "!");
            value.replace("%40", "@");
            value.replace("%23", "#");
            value.replace("%24", "$");
            value.replace("%25", "%");
            value.replace("%5E", "^");
            value.replace("%26", "&");
            value.replace("%2A", "*");
            value.replace("%28", "(");
            value.replace("%29", ")");
            value.replace("%2B", "+");
            value.replace("%3A", ":");
            value.replace("%2F", "/");
            value.replace("%3F", "?");
            value.replace("%3D", "=");
            value.replace("%2C", ",");
            value.replace("%2E", ".");
            value.replace("%3B", ";");
            value.replace("%27", "'");
            value.replace("%22", "\"");
            value.replace("%2D", "-");
            value.replace("%5F", "_");
            
            // Debug: Log cada campo processado
            Serial.print(F("[PARSE] "));
            Serial.print(key);
            Serial.print(F(" = "));
            Serial.println(value);

            // Processar campos
            if (key == "action") {
                action = value;
            } else if (key == "network_mode") {
                config.network.useDHCP = (value == "dhcp");
                configChanged = true;
            } else if (key == "ip") {
                parseIPAddress(value, config.network.ip);
                configChanged = true;
            } else if (key == "gateway") {
                parseIPAddress(value, config.network.gateway);
                configChanged = true;
            } else if (key == "subnet") {
                parseIPAddress(value, config.network.subnet);
                configChanged = true;
            } else if (key == "dns") {
                parseIPAddress(value, config.network.dns);
                configChanged = true;
            } else if (key.startsWith("contact_phone_")) {
                int idx = key.substring(14).toInt();
                if (idx >= 0 && idx < MAX_CONTACTS) {
                    value.toCharArray(config.contacts[idx].phone, sizeof(config.contacts[idx].phone));
                    configChanged = true;
                }
            } else if (key.startsWith("contact_name_")) {
                int idx = key.substring(13).toInt();
                if (idx >= 0 && idx < MAX_CONTACTS) {
                    value.toCharArray(config.contacts[idx].name, sizeof(config.contacts[idx].name));
                    configChanged = true;
                }
            } else if (key == "webhook_url") {
                value.toCharArray(config.webhookUrl, sizeof(config.webhookUrl));
                configChanged = true;
            } else if (key == "api_key") {
                value.toCharArray(config.apiKey, sizeof(config.apiKey));
                configChanged = true;
            } else if (key == "waha_session") {
                // Se vazio, usar "default"
                if (value.length() == 0) {
                    strcpy(config.wahaSession, "default");
                } else {
                    value.toCharArray(config.wahaSession, sizeof(config.wahaSession));
                }
                configChanged = true;
            } else if (key == "whatsapp_enabled") {
                config.whatsappEnabled = (value == "on" || value == "true" || value == "1");
                configChanged = true;
            } else if (key == "heartbeat") {
                unsigned long seconds = value.toInt();
                if (seconds > 0 && seconds <= 3600) {
                    config.heartbeatInterval = seconds * 1000;
                    configChanged = true;
                }
            } else if (key == "timezone") {
                int tz = value.toInt();
                // Validar apenas fusos do Brasil
                if (tz == -2 || tz == -3 || tz == -4 || tz == -5) {
                    config.timezoneOffset = tz;
                    configChanged = true;
                }
            } else if (key == "empresa_cpfcnpj") {
                value.toCharArray(config.empresaCpfCnpj, sizeof(config.empresaCpfCnpj));
                configChanged = true;
            } else if (key == "empresa_nome") {
                value.toCharArray(config.empresaNome, sizeof(config.empresaNome));
                configChanged = true;
            }
        }
    }
    
    // Executar ação
    if (action == "save") {
        // Aplicar todas as configurações do formulário antes de salvar
        Serial.println(F("\n[WEB] Salvando configuração na EEPROM..."));
        Serial.print(F("  - Contatos: "));
        for (int i = 0; i < MAX_CONTACTS; i++) {
            if (strlen(config.contacts[i].phone) > 0) {
                Serial.print(config.contacts[i].phone);
                Serial.print(F(" ("));
                Serial.print(config.contacts[i].name);
                Serial.print(F("), "));
            }
        }
        Serial.println();
        Serial.print(F("  - Webhook: "));
        Serial.println(config.webhookUrl);
        Serial.print(F("  - API Key: "));
        Serial.println(config.apiKey);
        Serial.print(F("  - WAHA Session: "));
        Serial.println(config.wahaSession);
        Serial.print(F("  - Heartbeat: "));
        Serial.print(config.heartbeatInterval / 1000);
        Serial.println(F("s"));
        Serial.print(F("  - Timezone: "));
        Serial.println(config.timezoneOffset);
        Serial.print(F("  - Empresa: "));
        Serial.print(config.empresaCpfCnpj);
        Serial.print(F(" - "));
        Serial.println(config.empresaNome);

        saveConfigToEEPROM();
        configLoaded = true;
        configChanged = false;
        success = true;
        Serial.println(F("[WEB] Configuração salva com sucesso!"));
    } else if (action == "load") {
        // Carregar da EEPROM e descartar mudanças não salvas
        configLoaded = loadConfigFromEEPROM();
        if (configLoaded) {
            configChanged = false;
            success = true;
            // Atualizar display após carregar
            updateDisplay();
        } else {
            success = false;
            errorMsg = "Falha ao carregar da EEPROM. Verifique se há configuração válida salva.";
        }
    } else if (action == "reset") {
        // Resetar para padrões (não salva automaticamente)
        setDefaultConfig();
        configLoaded = false;
        configChanged = true;
        success = true;
        errorMsg = "Configuração resetada para padrões. Clique em 'Salvar' para gravar na EEPROM.";
    } else {
        // Apenas atualizar valores em memória (não salvar ainda)
        configChanged = true;
        success = true;
        errorMsg = "Configuração atualizada em memória. Clique em 'Salvar' para gravar na EEPROM.";
    }
    
    // Enviar resposta
    sendConfigResponse(client, success, errorMsg, action);
}

void parseIPAddress(String ipStr, byte* ip) {
    int parts[4];
    int partIdx = 0;
    int lastPos = 0;
    
    for (int i = 0; i <= ipStr.length() && partIdx < 4; i++) {
        if (i == ipStr.length() || ipStr.charAt(i) == '.') {
            parts[partIdx++] = ipStr.substring(lastPos, i).toInt();
            lastPos = i + 1;
        }
    }
    
    if (partIdx == 4) {
        for (int i = 0; i < 4; i++) {
            ip[i] = parts[i];
        }
    }
}

void sendConfigResponse(EthernetClient& client, bool success, String errorMsg, String action) {
    client.println(F("HTTP/1.1 200 OK"));
    client.println(F("Content-Type: text/html"));
    client.println(F("Connection: close"));
    client.println();
    
    client.println(F("<!DOCTYPE html><html><head>"));
    client.println(F("<title>Sentinela - Configurações</title>"));
    client.println(F("<meta charset='UTF-8'>"));
    client.println(F("<meta name='viewport' content='width=device-width, initial-scale=1'>"));
    client.println(F("<meta http-equiv='refresh' content='2;url=/config'>"));
    sendCSS(client);
    client.println(F("</head><body>"));
    
    // Header
    client.println(F("<div class='header'>"));
    client.println(F("<h1>SENTINELA IS-2560</h1>"));
    client.println(F("</div>"));
    
    // Navigation
    client.println(F("<div class='nav'>"));
    client.println(F("<a href='/'>Dashboard</a>"));
    client.println(F("<a href='/config' class='active'>Configurações</a>"));
    client.println(F("</div>"));
    
    // Container
    client.println(F("<div class='container'>"));
    client.println(F("<div class='card'>"));
    
    if (success) {
        client.println(F("<div class='alert alert-success'>"));
        if (action == "save") {
            client.println(F("<strong>✓ Sucesso!</strong> Configuração salva na EEPROM."));
        } else if (action == "load") {
            client.println(F("<strong>✓ Sucesso!</strong> Configuração carregada da EEPROM."));
        } else if (action == "reset") {
            client.println(F("<strong>✓ Sucesso!</strong> Configuração resetada para padrões."));
        } else {
            client.println(F("<strong>✓ Sucesso!</strong> Configuração atualizada."));
        }
        client.println(F("</div>"));
    } else {
        client.println(F("<div class='alert alert-error'>"));
        client.print(F("<strong>✗ Erro!</strong> "));
        if (errorMsg.length() > 0) {
            client.print(errorMsg);
        } else {
            client.print(F("Falha ao processar configuração."));
        }
        client.println(F("</div>"));
    }
    
    client.println(F("<p>Redirecionando para página de configurações...</p>"));
    client.println(F("<p><a href='/config' class='btn'>Voltar agora</a></p>"));
    client.println(F("</div></div>"));
    
    // Footer
    client.println(F("<div class='footer'>"));
    client.println(F("Sentinela IS-2560 &copy; 2025 - Innersoft Tecnologia"));
    client.println(F("</div>"));
    
    client.println(F("</body></html>"));
}

void sendAPIStatus(EthernetClient& client) {
    client.println(F("HTTP/1.1 200 OK"));
    client.println(F("Content-Type: application/json"));
    client.println(F("Connection: close"));
    client.println();

    client.print(F("{\"status\":\"ok\",\"configLoaded\":"));
    client.print(configLoaded ? F("true") : F("false"));
    client.print(F(",\"network\":\""));
    client.print(config.network.useDHCP ? F("DHCP") : F("STATIC"));

    // Energia
    client.print(F("\",\"energia\":{"));
    client.print(F("\"rede\":"));
    client.print(redeConcessionariaAtual ? F("true") : F("false"));
    client.print(F(",\"nobreak\":"));
    client.print(nobreakSaidaAtual ? F("true") : F("false"));
    client.print(F(",\"redeQuedas\":"));
    client.print(redeQuedas);
    client.print(F(",\"nobreakQuedas\":"));
    client.print(nobreakQuedas);

    // Bateria
    client.print(F("},\"bateria\":{"));
    client.print(F("\"conectada\":"));
    client.print(bateriaConectada ? F("true") : F("false"));
    if (bateriaConectada) {
        client.print(F(",\"tensao\":"));
        client.print(tensaoBateria, 2);
        client.print(F(",\"status\":\""));
        client.print(getStatusBateriaStr());
        client.print(F("\""));
    }
    client.println(F("}}"));
}

void send404Page(EthernetClient& client) {
    client.println(F("HTTP/1.1 404 Not Found"));
    client.println(F("Content-Type: text/html"));
    client.println(F("Connection: close"));
    client.println();
    
    client.println(F("<!DOCTYPE html><html><head>"));
    client.println(F("<title>404 - Página não encontrada</title>"));
    client.println(F("<meta charset='UTF-8'>"));
    client.println(F("<meta name='viewport' content='width=device-width, initial-scale=1'>"));
    sendCSS(client);
    client.println(F("</head><body>"));
    
    client.println(F("<div class='header'>"));
    client.println(F("<h1>SENTINELA IS-2560</h1>"));
    client.println(F("</div>"));
    
    client.println(F("<div class='container'>"));
    client.println(F("<div class='card' style='text-align: center; padding: 40px;'>"));
    client.println(F("<h2 style='color: #dc3545; font-size: 48px; margin-bottom: 20px;'>404</h2>"));
    client.println(F("<p style='font-size: 18px; color: #6c757d; margin-bottom: 30px;'>Página não encontrada</p>"));
    client.println(F("<a href='/' class='btn'>← Voltar ao Dashboard</a>"));
    client.println(F("</div></div>"));
    
    client.println(F("</body></html>"));
}

void toggleViewMode() {
    viewMode = !viewMode;
    viewScreen = 0;
    lastViewUpdate = millis();
    
    if (viewMode) {
        Serial.println(F("\n[INFO] Modo de visualização no display ATIVADO"));
        Serial.println(F("[INFO] As configurações serão exibidas em 5 telas"));
        Serial.println(F("[INFO] Use [V] novamente para desativar"));
    } else {
        Serial.println(F("\n[INFO] Modo de visualização no display DESATIVADO"));
    }
    
    updateDisplay();
}

// ============ SETUP E LOOP ============

void setup() {
    // Aguardar um pouco para permitir que o bootloader termine
    delay(100);
    
    Serial.begin(9600);
    
    // Aguardar conexão serial ou timeout (para não bloquear upload)
    unsigned long serialTimeout = millis() + 2000;
    while (!Serial && millis() < serialTimeout) {
        delay(10);
    }
    
    delay(500); // Pequeno delay adicional

    Serial.println(F("\n\n"));
    Serial.println(F("╔════════════════════════════════════════════════╗"));
    Serial.println(F("║  SENTINELA - Gerenciador de Configuração       ║"));
    Serial.println(F("║  Versão 1.0 - 22/11/2025                       ║"));
    Serial.println(F("╚════════════════════════════════════════════════╝"));
    Serial.println();

    // Mostrar mensagem inicial no display
    showBootMessage("Inicializando...", "v1.0 - 22/11/2025");

    // Configurar pinos dos sensores de energia
    // Sensores analógicos A1 (Rede) e A2 (Nobreak)
    // Circuito: 5V entrada -> Resistor 82kΩ -> Pino analógico (A1/A2) -> GND
    // Com tensão presente: leitura ADC alta (> ENERGIA_THRESHOLD)
    // Sem tensão: leitura ADC baixa (< ENERGIA_THRESHOLD)
    // Não precisa pinMode para pinos analógicos (analogRead funciona direto)
    
    // Ler estado inicial dos sensores analógicos
    lerSensoresEnergia();
    redeConcessionariaAnterior = redeConcessionariaAtual;
    nobreakSaidaAnterior = nobreakSaidaAtual;

    Serial.println(F("[ENERGIA] Sensores inicializados (Analógicos A1/A2 + resistor 82kΩ):"));
    Serial.print(F("  - Rede Concessionária: "));
    Serial.println(redeConcessionariaAtual ? F("OK (ADC > threshold)") : F("SEM ENERGIA (ADC < threshold)"));
    Serial.print(F("  - Nobreak Saída: "));
    Serial.println(nobreakSaidaAtual ? F("OK (ADC > threshold)") : F("SEM ENERGIA (ADC < threshold)"));
    Serial.println();

    // Mostrar status dos sensores no display
    showBootMessage("Sensores OK",
                   redeConcessionariaAtual ? "Rede: OK" : "Rede: FALHA",
                   nobreakSaidaAtual ? "Nobreak: OK" : "Nobreak: FALHA");
    delay(1000);

    // Tentar carregar da EEPROM
    showBootMessage("Carregando config", "EEPROM...");
    configLoaded = loadConfigFromEEPROM();

    if (!configLoaded) {
        Serial.println(F("\n[AVISO] Nenhuma configuração válida encontrada."));
        Serial.println(F("[INFO] Aplicando configuração padrão..."));
        showBootMessage("Config padrao", "EEPROM vazia");
        delay(1000);
        setDefaultConfig();
    } else {
        showBootMessage("Config OK", "EEPROM carregada");
        delay(800);
    }

    // Inicializar Ethernet
    Serial.println(F("\n[INIT] Inicializando Ethernet..."));
    showBootMessage("Iniciando Ethernet", "SPI...");

    // Inicializar SPI (necessário para Ethernet Shield W5500)
    Serial.println(F("[INFO] Inicializando SPI..."));
    SPI.begin();
    delay(500); // Aguardar inicialização do SPI
    
    byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xEE };
    Serial.print(F("[INFO] MAC Address: "));
    for (int i = 0; i < 6; i++) {
        if (mac[i] < 0x10) Serial.print('0');
        Serial.print(mac[i], HEX);
        if (i < 5) Serial.print(':');
    }
    Serial.println();
    
    // Verificar link físico antes de tentar DHCP
    Serial.println(F("[INFO] Verificando link físico..."));
    delay(1000); // Aguardar inicialização do shield

    Serial.print(F("[CONFIG] Modo de rede: "));
    Serial.println(config.network.useDHCP ? F("DHCP") : F("IP Estático"));

    if (config.network.useDHCP) {
        Serial.println(F("[DHCP] Tentando obter IP via DHCP..."));
        Serial.println(F("[INFO] Timeout: 30 segundos"));
        showBootMessage("Conectando rede", "DHCP (30s)...");

        // Tentar DHCP com timeout de 30 segundos
        if (Ethernet.begin(mac, 30000) == 0) {
            Serial.println(F("[ERRO] Falha ao obter IP via DHCP!"));
            Serial.println(F("[INFO] Verificando link físico..."));
            int linkStatus = Ethernet.linkStatus();
            if (linkStatus == 0) {
                Serial.println(F("[ERRO] Sem link físico detectado!"));
                Serial.println(F("[INFO] Verifique o cabo Ethernet"));
            } else {
                Serial.print(F("[INFO] Link detectado: "));
                Serial.print(linkStatus == 1 ? F("10Mbps") : F("100Mbps"));
                Serial.println();
                Serial.println(F("[INFO] Servidor DHCP pode não estar respondendo"));
            }
        } else {
            Serial.print(F("[OK] IP obtido: "));
            Serial.println(Ethernet.localIP());
            Serial.print(F("[INFO] Gateway: "));
            Serial.println(Ethernet.gatewayIP());
            Serial.print(F("[INFO] Subnet: "));
            Serial.println(Ethernet.subnetMask());

            char ipStr[20];
            sprintf(ipStr, "%d.%d.%d.%d", Ethernet.localIP()[0], Ethernet.localIP()[1],
                                          Ethernet.localIP()[2], Ethernet.localIP()[3]);
            showBootMessage("DHCP OK!", ipStr);
            delay(1000);
        }
    } else {
        Serial.println(F("[STATIC] Configurando IP estático..."));
        showBootMessage("Conectando rede", "IP Estatico...");

        IPAddress ip(config.network.ip[0], config.network.ip[1],
                     config.network.ip[2], config.network.ip[3]);
        IPAddress gateway(config.network.gateway[0], config.network.gateway[1],
                          config.network.gateway[2], config.network.gateway[3]);
        IPAddress subnet(config.network.subnet[0], config.network.subnet[1],
                         config.network.subnet[2], config.network.subnet[3]);
        IPAddress dns(config.network.dns[0], config.network.dns[1],
                      config.network.dns[2], config.network.dns[3]);

        Serial.print(F("[STATIC] IP: "));
        Serial.println(ip);
        Serial.print(F("[STATIC] Gateway: "));
        Serial.println(gateway);

        Serial.println(F("[STATIC] Chamando Ethernet.begin()..."));
        Ethernet.begin(mac, ip, dns, gateway, subnet);
        Serial.println(F("[STATIC] Ethernet.begin() concluído!"));
        Serial.print(F("[OK] IP estático configurado: "));
        Serial.println(ip);

        char ipStr[20];
        sprintf(ipStr, "%d.%d.%d.%d", ip[0], ip[1], ip[2], ip[3]);
        showBootMessage("IP Estatico OK!", ipStr);
        delay(1000);
    }
    
    // Iniciar servidor HTTP
    server.begin();
    Serial.print(F("[HTTP] Servidor iniciado na porta 80"));
    Serial.print(F("\n[HTTP] Senha de acesso: "));
    Serial.println(HTTP_PASSWORD);
    
    // Inicializar cliente NTP
    Udp.begin(localPort);
    Serial.println(F("[NTP] Cliente UDP inicializado"));
    Serial.print(F("[NTP] Fuso horário: UTC"));
    if (config.timezoneOffset >= 0) Serial.print('+');
    Serial.println(config.timezoneOffset);

    // Tentar sincronizar NTP imediatamente
    // Serial.println(F("[NTP] Tentando sincronizar..."));
    // updateNTPTime(); // COMENTADO: Sincroniza automaticamente no loop após inicialização

    showBootMessage("Iniciando HTTP", "Porta 80");
    delay(800);

    showBootMessage("Sistema pronto!", "Monitorando...");
    delay(1500);

    // Forçar primeira leitura da bateria antes de atualizar display
    lerSensorBateria();
    
    updateDisplay();
    showMenu();
    
    // Marcar tempo de inicialização (aguardar 10 segundos antes de permitir notificações)
    tempoInicializacao = millis();
    sistemaInicializado = false;
    Serial.println(F("[INFO] Sistema em modo de inicialização (10s) - notificações desabilitadas"));
}

void loop() {
    if (Serial.available()) {
        String input = readLine();
        Serial.println(input);

        if (input == "1") {
            configureNetwork();
            showMenu();
        } else if (input == "2") {
            configureContacts();
            showMenu();
        } else if (input == "3") {
            configureAPI();
            showMenu();
        } else if (input == "4") {
            configureHeartbeat();
            showMenu();
        } else if (input == "E" || input == "e") {
            configureEmpresa();
            showMenu();
        } else if (input == "Z" || input == "z") {
            configureTimezone();
            showMenu();
        } else if (input == "T" || input == "t") {
            testWhatsAppSerial();
            showMenu();
        } else if (input == "5") {
            printCurrentConfig();
            showMenu();
        } else if (input == "6") {
            saveConfigToEEPROM();
            updateDisplay();
            showMenu();
        } else if (input == "7") {
            configLoaded = loadConfigFromEEPROM();
            updateDisplay();
            showMenu();
        } else if (input == "8") {
            setDefaultConfig();
            Serial.println(F("\n[AVISO] Use opção [6] para salvar na EEPROM!"));
            showMenu();
        } else if (input == "9") {
            listContacts();
            showMenu();
        } else if (input == "W" || input == "w") {
            toggleWhatsApp();
            showMenu();
        } else if (input == "V" || input == "v") {
            toggleViewMode();
            showMenu();
        } else if (input == "P" || input == "p") {
            togglePresentationMode();
            showMenu();
        } else if (input == "X" || input == "x") {
            softwareReset();
            // Não chega aqui - sistema reinicia
        } else if (input == "R" || input == "r") {
            factoryReset();
            showMenu();
        } else if (input == "0") {
            Serial.println(F("\n[INFO] Saindo do menu de configuração..."));
            if (configChanged && !configLoaded) {
                Serial.println(F("[AVISO] Há mudanças não salvas!"));
                Serial.println(F("[INFO] Use opção [6] para salvar."));
            }
        } else {
            Serial.println(F("\n[ERRO] Opção inválida!"));
            showMenu();
        }

        updateDisplay();
    }
    
    // Atualiza display continuamente
    if (presentationMode || viewMode) {
        updateDisplay();
    }
    
    // Atualizar tempo local
    updateLocalTime();
    
    // Verificar status de rede periodicamente
    if (millis() - lastNetworkCheck >= NETWORK_CHECK_INTERVAL) {
        lastNetworkCheck = millis();
        checkNetworkStatus();
        
        // Log no Serial
        Serial.print(F("[NET] Status: "));
        switch (networkStatus) {
            case NET_DISCONNECTED:
                Serial.println(F("Sem link físico"));
                break;
            case NET_NO_INTERNET:
                Serial.println(F("Link OK, mas sem internet"));
                break;
            case NET_CONNECTED:
                Serial.println(F("Link OK e internet OK"));
                break;
        }
    }
    
    // Monitorar sensores de energia
    lerSensoresEnergia();
    processarMudancasEnergia();

    // Verificar se sistema já inicializou (10 segundos após setup)
    if (!sistemaInicializado && (millis() - tempoInicializacao) >= 10000) {
        sistemaInicializado = true;
        Serial.println(F("[INFO] Sistema inicializado - notificações habilitadas"));
        
        // Se bateria já está crítica ou fraca desde o início, enviar notificação imediatamente
        if (bateriaConectada) {
            if (statusBateria == BAT_CRITICA) {
                Serial.println(F("[BATERIA] Bateria já está crítica - enviando notificação inicial"));
                notificarBateriaCritica();
                lastBateriaCriticaNotification = millis();
            } else if (statusBateria == BAT_FRACA) {
                Serial.println(F("[BATERIA] Bateria já está fraca - enviando notificação inicial"));
                notificarBateriaFraca();
                lastBateriaFracaNotification = millis();
            }
        }
    }

    // Monitorar bateria
    lerSensorBateria();
    logStatusBateria();
    processarMudancasBateria();

    // Sincronizar NTP periodicamente (só se tiver internet)
    if (millis() - lastNTPUpdate >= NTP_UPDATE_INTERVAL) {
        lastNTPUpdate = millis();
        if (hasInternet && Ethernet.localIP() != IPAddress(0, 0, 0, 0)) {
            updateNTPTime();
        }
    }
    
    // Processar requisições HTTP
    EthernetClient client = server.available();
    if (client) {
        Serial.println(F("\n[HTTP] Nova requisição recebida"));
        handleHTTPRequest(client);
        client.stop();
    }

    // Atualizar display periodicamente (a cada 2 segundos)
    // IMPORTANTE: Ler bateria antes de atualizar display para garantir string atualizada
    static unsigned long lastDisplayUpdate = 0;
    if (millis() - lastDisplayUpdate >= 2000) {
        lastDisplayUpdate = millis();
        // Garantir que a bateria foi lida antes de atualizar display
        lerSensorBateria();
        updateDisplay();
    }

    delay(100);
}
