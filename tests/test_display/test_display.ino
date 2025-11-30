/*
 * Teste DIAGNÓSTICO do Display LCD ST7920 128x64
 * Projeto: Sentinela - Sistema de Monitoramento de Energia
 * Data: 22 de novembro de 2025
 *
 * Este código testa progressivamente o display e reporta via Serial
 *
 * Pinagem:
 * - VSS  → GND
 * - VDD  → 5V
 * - VO   → Trimpot (ajuste de contraste)
 * - PSB  → GND (modo Serial) *** IMPORTANTE ***
 * - RS   → Pino 4
 * - R/W  → Pino 5
 * - E    → Pino 6
 * - RST  → Pino 7 (ou deixar desconectado)
 * - BLK  → GND
 * - BLA  → 5V
 */

#include <U8glib.h>

// Configuração ST7920 em modo Serial (SPI emulado via software)
// Baseado no exemplo oficial GraphicsTest.ino
// Linha 60: U8GLIB_ST7920_128X64_1X u8g(18, 16, 17);	// SPI Com: SCK = en = 18, MOSI = rw = 16, CS = di = 17
//
// Para sua pinagem:
// SCK = EN = E (pino 6)
// MOSI = RW = R/W (pino 5)
// CS = DI = RS (pino 4)
//
U8GLIB_ST7920_128X64_1X u8g(6, 5, 4);  // SCK=E=6, MOSI=RW=5, CS=RS=4

// Variáveis de controle
unsigned long loopCount = 0;
unsigned long lastReport = 0;
bool displayOK = false;

void setup() {
    // LED onboard como indicador de funcionamento
    pinMode(13, OUTPUT);

    // Inicializa Serial PRIMEIRO
    Serial.begin(9600);
    delay(2000);  // Aguarda Serial estabilizar

    Serial.println(F(""));
    Serial.println(F("================================================"));
    Serial.println(F("  DIAGNÓSTICO - Display ST7920 128x64"));
    Serial.println(F("  Projeto: Sentinela"));
    Serial.println(F("================================================"));
    Serial.println(F(""));

    Serial.println(F("[INFO] Verificando pinagem:"));
    Serial.println(F("  - PSB -> GND (modo Serial)"));
    Serial.println(F("  - RS  -> Pino 4"));
    Serial.println(F("  - R/W -> Pino 5"));
    Serial.println(F("  - E   -> Pino 6"));
    Serial.println(F("  - RST -> Pino 7 ou desconectado"));
    Serial.println(F(""));

    Serial.println(F("[INFO] Aguardando 3 segundos..."));
    for (int i = 3; i > 0; i--) {
        digitalWrite(13, HIGH);
        delay(250);
        digitalWrite(13, LOW);
        delay(250);
        Serial.print(i);
        Serial.print(F("... "));
    }
    Serial.println(F(""));

    Serial.println(F("[INIT] Inicializando display U8glib..."));

    // Tenta desenhar pela primeira vez
    Serial.println(F("[TEST] Tentando primeira renderização..."));
    u8g.firstPage();
    int pageCount = 0;
    do {
        pageCount++;
        drawTestPattern();
    } while (u8g.nextPage());

    Serial.print(F("[INFO] Páginas renderizadas: "));
    Serial.println(pageCount);

    if (pageCount > 0) {
        Serial.println(F("[OK] Display inicializado com sucesso!"));
        displayOK = true;
        digitalWrite(13, HIGH);
    } else {
        Serial.println(F("[ERRO] Display não respondeu!"));
        Serial.println(F(""));
        Serial.println(F("Verifique:"));
        Serial.println(F("  1. PSB está conectado ao GND?"));
        Serial.println(F("  2. Trimpot de contraste está ajustado?"));
        Serial.println(F("  3. Alimentação 5V está OK?"));
        Serial.println(F("  4. Backlight está aceso?"));
    }

    Serial.println(F(""));
    Serial.println(F("================================================"));
    Serial.println(F("Iniciando loop de teste..."));
    Serial.println(F("Monitorando a cada 5 segundos"));
    Serial.println(F("================================================"));
    Serial.println(F(""));
}

void loop() {
    loopCount++;

    // Pisca LED para indicar que está rodando
    digitalWrite(13, (loopCount % 2 == 0) ? HIGH : LOW);

    // Renderiza display
    u8g.firstPage();
    do {
        drawTestPattern();
    } while (u8g.nextPage());

    // Reporta status a cada 5 segundos
    unsigned long now = millis();
    if (now - lastReport >= 5000) {
        lastReport = now;

        Serial.print(F("[STATUS] Loop #"));
        Serial.print(loopCount);
        Serial.print(F(" | Uptime: "));
        Serial.print(now / 1000);
        Serial.print(F("s | Display: "));
        Serial.println(displayOK ? F("OK") : F("SEM RESPOSTA"));

        if (!displayOK) {
            Serial.println(F("  -> Verifique o display e ajuste o contraste!"));
        }
    }

    delay(500);  // Delay de meio segundo
}

// ============ FUNÇÕES DE TESTE (do exemplo oficial) ============

void u8g_prepare(void) {
    u8g.setFont(u8g_font_6x10);
    u8g.setFontRefHeightExtendedText();
    u8g.setDefaultForegroundColor();
    u8g.setFontPosTop();
}

void u8g_box_frame(uint8_t a) {
    u8g.drawStr(0, 0, "drawBox");
    u8g.drawBox(5, 10, 20, 10);
    u8g.drawBox(10 + a, 15, 30, 7);
    u8g.drawStr(0, 30, "drawFrame");
    u8g.drawFrame(5, 10 + 30, 20, 10);
    u8g.drawFrame(10 + a, 15 + 30, 30, 7);
}

void u8g_disc_circle(uint8_t a) {
    u8g.drawStr(0, 0, "drawDisc");
    u8g.drawDisc(10, 18, 9);
    u8g.drawDisc(24 + a, 16, 7);
    u8g.drawStr(0, 30, "drawCircle");
    u8g.drawCircle(10, 18 + 30, 9);
    u8g.drawCircle(24 + a, 16 + 30, 7);
}

void u8g_r_frame(uint8_t a) {
    u8g.drawStr(0, 0, "drawRFrame/Box");
    u8g.drawRFrame(5, 10, 40, 30, a + 1);
    u8g.drawRBox(50, 10, 25, 40, a + 1);
}

void u8g_string(uint8_t a) {
    u8g.drawStr(30 + a, 31, " 0");
    u8g.drawStr90(30, 31 + a, " 90");
    u8g.drawStr180(30 - a, 31, " 180");
    u8g.drawStr270(30, 31 - a, " 270");
}

void u8g_line(uint8_t a) {
    u8g.drawStr(0, 0, "drawLine");
    u8g.drawLine(7 + a, 10, 40, 55);
    u8g.drawLine(7 + a * 2, 10, 60, 55);
    u8g.drawLine(7 + a * 3, 10, 80, 55);
    u8g.drawLine(7 + a * 4, 10, 100, 55);
}

void u8g_triangle(uint8_t a) {
    uint16_t offset = a;
    u8g.drawStr(0, 0, "drawTriangle");
    u8g.drawTriangle(14, 7, 45, 30, 10, 40);
    u8g.drawTriangle(14 + offset, 7 - offset, 45 + offset, 30 - offset, 57 + offset, 10 - offset);
    u8g.drawTriangle(57 + offset * 2, 10, 45 + offset * 2, 30, 86 + offset * 2, 53);
    u8g.drawTriangle(10 + offset, 40 + offset, 45 + offset, 30 + offset, 86 + offset, 53 + offset);
}

void u8g_ascii_1() {
    char s[2] = " ";
    uint8_t x, y;
    u8g.drawStr(0, 0, "ASCII page 1");
    for (y = 0; y < 6; y++) {
        for (x = 0; x < 16; x++) {
            s[0] = y * 16 + x + 32;
            u8g.drawStr(x * 7, y * 10 + 10, s);
        }
    }
}

void u8g_ascii_2() {
    char s[2] = " ";
    uint8_t x, y;
    u8g.drawStr(0, 0, "ASCII page 2");
    for (y = 0; y < 6; y++) {
        for (x = 0; x < 16; x++) {
            s[0] = y * 16 + x + 160;
            u8g.drawStr(x * 7, y * 10 + 10, s);
        }
    }
}

void drawTestPattern() {
    u8g_prepare();

    // Cicla entre diferentes testes gráficos
    switch ((loopCount / 10) % 7) {
        case 0: u8g_box_frame(loopCount % 8); break;
        case 1: u8g_disc_circle(loopCount % 8); break;
        case 2: u8g_r_frame(loopCount % 8); break;
        case 3: u8g_string(loopCount % 8); break;
        case 4: u8g_line(loopCount % 8); break;
        case 5: u8g_triangle(loopCount % 8); break;
        case 6: u8g_ascii_1(); break;
    }
}
