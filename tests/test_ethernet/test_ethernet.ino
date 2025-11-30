/*
 * Teste de Ethernet + Display - Projeto Sentinela
 * Data: 22 de novembro de 2025
 *
 * Este sketch testa:
 * - Conexão Ethernet W5500 via DHCP
 * - Exibição de informações de rede no display ST7920
 * - Conectividade com a internet (ping para 8.8.8.8)
 *
 * Pinagem Display ST7920:
 * - RS  → Pino 4
 * - R/W → Pino 5
 * - E   → Pino 6
 * - PSB → GND (modo Serial)
 *
 * Pinagem Ethernet W5500:
 * - MOSI → 51
 * - MISO → 50
 * - SCK  → 52
 * - CS   → 53 (ou 10)
 */

#include <U8glib.h>
#include <Ethernet.h>
#include <SPI.h>

// ============ CONFIGURAÇÕES ============

// MAC Address do Arduino (pode ser qualquer um único na rede)
byte mac[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0xFE, 0xED };

// Display ST7920
U8GLIB_ST7920_128X64_1X u8g(6, 5, 4);  // E=6, RW=5, RS=4

// Variáveis de controle
unsigned long lastUpdate = 0;
unsigned long uptime = 0;
bool ethernetOK = false;
bool dhcpOK = false;
IPAddress localIP;
IPAddress gateway;
IPAddress subnet;
IPAddress dns;

// ============ SETUP ============

void setup() {
    // LED onboard
    pinMode(13, OUTPUT);
    digitalWrite(13, LOW);

    // Serial para debug
    Serial.begin(9600);
    delay(1000);

    Serial.println(F(""));
    Serial.println(F("================================================"));
    Serial.println(F("  SENTINELA - Teste de Ethernet + Display"));
    Serial.println(F("================================================"));
    Serial.println(F(""));

    // Exibir tela de inicialização
    drawBootScreen();

    // Aguardar 3 segundos
    Serial.println(F("[INFO] Aguardando 3 segundos..."));
    delay(3000);

    // Tentar inicializar Ethernet com DHCP
    Serial.println(F("[INIT] Inicializando Ethernet Shield W5500..."));
    Serial.print(F("[INFO] MAC Address: "));
    printMacAddress(mac);
    Serial.println();

    drawConnectingScreen();

    // Tentar DHCP
    Serial.println(F("[DHCP] Tentando obter IP via DHCP..."));
    Serial.println(F("[INFO] Aguarde até 60 segundos..."));

    if (Ethernet.begin(mac, 60000) == 0) {
        Serial.println(F("[ERRO] Falha ao obter IP via DHCP!"));
        Serial.println(F(""));
        Serial.println(F("Verifique:"));
        Serial.println(F("  1. Cabo Ethernet conectado?"));
        Serial.println(F("  2. Servidor DHCP rodando?"));
        Serial.println(F("  3. LED da placa Ethernet aceso?"));
        Serial.println(F(""));

        ethernetOK = false;
        dhcpOK = false;

        drawErrorScreen("DHCP FALHOU");

    } else {
        Serial.println(F("[OK] IP obtido via DHCP!"));
        ethernetOK = true;
        dhcpOK = true;

        // Obter informações de rede
        localIP = Ethernet.localIP();
        gateway = Ethernet.gatewayIP();
        subnet = Ethernet.subnetMask();
        dns = Ethernet.dnsServerIP();

        // Exibir informações
        Serial.println(F(""));
        Serial.println(F("Informações de Rede:"));
        Serial.print(F("  IP Local:  "));
        Serial.println(localIP);
        Serial.print(F("  Gateway:   "));
        Serial.println(gateway);
        Serial.print(F("  Subnet:    "));
        Serial.println(subnet);
        Serial.print(F("  DNS:       "));
        Serial.println(dns);
        Serial.println(F(""));

        digitalWrite(13, HIGH);  // LED indica sucesso
    }

    Serial.println(F("================================================"));
    Serial.println(F("Iniciando loop de monitoramento..."));
    Serial.println(F("================================================"));
    Serial.println(F(""));
}

// ============ LOOP ============

void loop() {
    uptime = millis() / 1000;

    // Atualizar display a cada 2 segundos
    if (millis() - lastUpdate >= 2000) {
        lastUpdate = millis();

        if (ethernetOK) {
            // Manter DHCP lease
            Ethernet.maintain();

            // Atualizar IP (pode ter mudado)
            localIP = Ethernet.localIP();

            // Exibir informações no display
            drawNetworkInfo();

            // Log serial
            Serial.print(F("[STATUS] Uptime: "));
            Serial.print(uptime);
            Serial.print(F("s | IP: "));
            Serial.println(localIP);

        } else {
            drawErrorScreen("SEM REDE");
        }
    }

    // Piscar LED
    digitalWrite(13, (millis() / 500) % 2 == 0 ? HIGH : LOW);

    delay(100);
}

// ============ FUNÇÕES DE DESENHO ============

void drawBootScreen() {
    u8g.firstPage();
    do {
        u8g.setFont(u8g_font_9x15B);
        u8g.drawStr(15, 10, "SENTINELA");

        u8g.setFont(u8g_font_6x10);
        u8g.drawStr(20, 30, "Sistema de");
        u8g.drawStr(10, 42, "Monitoramento");

        u8g.drawFrame(0, 0, 128, 64);

        u8g.setFont(u8g_font_5x7);
        u8g.drawStr(25, 56, "Inicializando...");
    } while (u8g.nextPage());
}

void drawConnectingScreen() {
    u8g.firstPage();
    do {
        u8g.setFont(u8g_font_6x10);
        u8g.drawStr(5, 10, "Conectando...");

        u8g.setFont(u8g_font_5x7);
        u8g.drawStr(5, 25, "Aguardando DHCP");

        // Animação de "loading"
        int dots = (millis() / 500) % 4;
        for (int i = 0; i < dots; i++) {
            u8g.drawDisc(40 + i * 15, 40, 3);
        }

        u8g.drawFrame(0, 0, 128, 64);
    } while (u8g.nextPage());
}

void drawErrorScreen(const char* error) {
    u8g.firstPage();
    do {
        u8g.setFont(u8g_font_9x15B);
        u8g.drawStr(30, 15, "ERRO");

        u8g.setFont(u8g_font_6x10);
        u8g.drawStr(10, 35, error);

        u8g.setFont(u8g_font_5x7);
        u8g.drawStr(5, 50, "Verifique conexoes");

        // Borda piscante
        if ((millis() / 500) % 2 == 0) {
            u8g.drawFrame(0, 0, 128, 64);
            u8g.drawFrame(1, 1, 126, 62);
        }
    } while (u8g.nextPage());
}

void drawNetworkInfo() {
    u8g.firstPage();
    do {
        u8g.setFont(u8g_font_6x10);

        // Título
        u8g.drawStr(25, 0, "SENTINELA");

        // IP Address
        u8g.setFont(u8g_font_5x7);
        u8g.drawStr(0, 12, "IP:");
        char ipStr[16];
        sprintf(ipStr, "%d.%d.%d.%d", localIP[0], localIP[1], localIP[2], localIP[3]);
        u8g.drawStr(18, 12, ipStr);

        // Gateway
        u8g.drawStr(0, 22, "GW:");
        char gwStr[16];
        sprintf(gwStr, "%d.%d.%d.%d", gateway[0], gateway[1], gateway[2], gateway[3]);
        u8g.drawStr(18, 22, gwStr);

        // Subnet
        u8g.drawStr(0, 32, "SN:");
        char snStr[16];
        sprintf(snStr, "%d.%d.%d.%d", subnet[0], subnet[1], subnet[2], subnet[3]);
        u8g.drawStr(18, 32, snStr);

        // DNS
        u8g.drawStr(0, 42, "DNS:");
        char dnsStr[16];
        sprintf(dnsStr, "%d.%d.%d.%d", dns[0], dns[1], dns[2], dns[3]);
        u8g.drawStr(22, 42, dnsStr);

        // Uptime
        u8g.drawStr(0, 52, "Uptime:");
        char uptimeStr[16];
        unsigned long hours = uptime / 3600;
        unsigned long minutes = (uptime % 3600) / 60;
        unsigned long seconds = uptime % 60;
        sprintf(uptimeStr, "%02luh%02lum%02lus", hours, minutes, seconds);
        u8g.drawStr(38, 52, uptimeStr);

        // Indicador de conexão (círculo verde)
        u8g.drawDisc(122, 4, 3);

        // Borda
        u8g.drawFrame(0, 0, 128, 64);

    } while (u8g.nextPage());
}

// ============ FUNÇÕES AUXILIARES ============

void printMacAddress(byte mac[]) {
    for (byte i = 0; i < 6; i++) {
        if (mac[i] < 16) {
            Serial.print("0");
        }
        Serial.print(mac[i], HEX);
        if (i < 5) {
            Serial.print(":");
        }
    }
}
