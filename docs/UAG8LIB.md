# Guia de Pinagem - Display LCD ST7920 128x64

## Visão Geral

Este guia detalha a conexão e configuração do **Display LCD ST7920 128x64** para o projeto Sentinela. Este display utiliza comunicação serial e requer a biblioteca **U8glib**.

---

## 1. Pinagem do Display

### 1.1 Alimentação e Backlight

| Pino Display | Descrição | Conexão Arduino |
|--------------|-----------|-----------------|
| **VSS** | GND | GND |
| **VDD** | Alimentação +5V | 5V |
| **VO** | Contraste | Trimpot/Potenciômetro (ajuste de contraste) |
| **BLK** | Catodo do LED Backlight | GND |
| **BLA** | Anodo do LED Backlight | 5V |

**Nota:** O backlight é um LED, onde:
- **BLK (K)** = Catodo → GND
- **BLA (A)** = Anodo → 5V

### 1.2 Pinos de Controle Serial

| Pino Display | Descrição | Pino Arduino | Função |
|--------------|-----------|--------------|--------|
| **PSB** | Parallel/Serial Bus | GND | Define modo Serial |
| **RS** | Register Select | 4 | Seleção de registro |
| **R/W** | Read/Write | 5 | Leitura/Escrita |
| **E** | Enable | 6 | Habilitação |
| **RST** | Reset | 7 | Reset (opcional) |

**Importante:** 
- O pino **PSB** deve estar conectado ao **GND** para usar o modo Serial
- O pino **RST** pode ser usado, mas não é obrigatório

---

## 2. Configuração da Biblioteca

### 2.1 Instalação

Instale a biblioteca **U8glib** através do Gerenciador de Bibliotecas do Arduino IDE:
- Sketch → Incluir Biblioteca → Gerenciar Bibliotecas
- Buscar por "U8glib"
- Instalar a versão mais recente

### 2.2 Inclusão e Declaração do Objeto

```cpp
#include <U8glib.h>

// Declaração do objeto para display ST7920 128x64 em modo Serial
U8GLIB_ST7920_128x64_1X u8g(6,  // E  (Enable)
                            5,  // R/W (Read/Write)
                            4,  // RS (Register Select)
                            7); // RST (Reset - opcional)
```

---

## 3. Código Base

### 3.1 Estrutura Inicial

```cpp
#include <U8glib.h>

// -- Objetos --
U8GLIB_ST7920_128x64_1X u8g(6,  // E
                            5,  // R/W
                            4,  // RS
                            7); // RST

// -- Variáveis globais --
uint8_t draw_state = 0;

// Configurações iniciais
void setup() {
    pinMode(13, OUTPUT);
    digitalWrite(13, HIGH);  // LED onboard (opcional)
}

void loop() {
    u8g.firstPage();
    do {
        draw();
    } while (u8g.nextPage());
    
    draw_state++;
    
    if (draw_state >= 8 * 8) {
        draw_state = 0;
    }
    
    delay(741);
}
```

### 3.2 Função de Desenho Base

```cpp
void draw() {
    // Aqui você implementa o que será exibido no display
    // Exemplo:
    u8g_prepare();
    u8g_box_frame(draw_state % 8);
}
```

---

## 4. Funções Auxiliares

### 4.1 Preparação do Display

Função para configurar fonte e parâmetros básicos:

```cpp
void u8g_prepare(void) {
    u8g.setFont(u8g_font_6x10);
    u8g.setFontRefHeightExtendedText();
    u8g.setDefaultForegroundColor();
    u8g.setFontPosTop();
}
```

**Descrição:**
- Define a fonte como `6x10`
- Configura altura de referência para texto estendido
- Define cor padrão do foreground
- Posiciona fonte no topo

### 4.2 Desenho de Boxes e Frames

Função para desenhar retângulos preenchidos (boxes) e vazios (frames):

```cpp
void u8g_box_frame(uint8_t a) {
    u8g.drawStr(0, 0, "drawBox");
    u8g.drawBox(5, 10, 20, 10);        // Box em (5,10) com 20x10
    u8g.drawBox(10 + a, 15, 30, 7);    // Box animado
    
    u8g.drawStr(0, 30, "drawFrame");
    u8g.drawFrame(5, 10 + 30, 20, 10);      // Frame em (5,40) com 20x10
    u8g.drawFrame(10 + a, 15 + 30, 30, 7); // Frame animado
}
```

**Parâmetros:**
- `a`: Offset para animação (0-7)

**Funções:**
- `drawBox(x, y, width, height)`: Desenha retângulo preenchido
- `drawFrame(x, y, width, height)`: Desenha retângulo vazio (contorno)

### 4.3 Desenho de Círculos

Função para desenhar círculos preenchidos:

```cpp
void u8g_disc_circle(uint8_t a) {
    u8g.drawStr(0, 0, "drawDisc");
    u8g.drawDisc(10, 18, 9);        // Círculo fixo em (10,18) raio 9
    u8g.drawDisc(24 + a, 16, 7);   // Círculo animado
}
```

**Parâmetros:**
- `a`: Offset para animação (0-7)

**Função:**
- `drawDisc(x, y, radius)`: Desenha círculo preenchido

---

## 5. Diagrama de Conexão

```
Display ST7920          Arduino Mega 2560
─────────────────      ──────────────────
VSS              ────── GND
VDD              ────── 5V
VO               ────── Trimpot (ajuste)
PSB              ────── GND
RS               ────── Pino 4
R/W              ────── Pino 5
E                ────── Pino 6
RST              ────── Pino 7
BLK (K)          ────── GND
BLA (A)          ────── 5V
```

---

## 6. Teste Inicial

Para testar o display, use este código completo:

```cpp
#include <U8glib.h>

U8GLIB_ST7920_128x64_1X u8g(6, 5, 4, 7);

uint8_t draw_state = 0;

void setup() {
    pinMode(13, OUTPUT);
    digitalWrite(13, HIGH);
}

void loop() {
    u8g.firstPage();
    do {
        u8g_prepare();
        u8g_box_frame(draw_state % 8);
    } while (u8g.nextPage());
    
    draw_state++;
    if (draw_state >= 64) {
        draw_state = 0;
    }
    
    delay(100);
}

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
    u8g.drawFrame(5, 40, 20, 10);
    u8g.drawFrame(10 + a, 45, 30, 7);
}
```

---

## 7. Troubleshooting

### Problema: Display não liga
- **Solução:** Verifique alimentação (VDD e VSS)
- Verifique conexão do backlight (BLK e BLA)

### Problema: Display sem contraste
- **Solução:** Ajuste o trimpot conectado ao pino VO

### Problema: Nada aparece no display
- **Solução:** Verifique se PSB está em GND (modo Serial)
- Verifique conexões dos pinos RS, R/W, E e RST
- Verifique se a biblioteca U8glib está instalada corretamente

### Problema: Imagem distorcida ou incompleta
- **Solução:** Verifique se está usando `firstPage()` e `nextPage()` corretamente
- Ajuste o delay no loop principal

---

## 8. Referências

- [Biblioteca U8glib](https://github.com/olikraus/u8glib)
- [Datasheet ST7920](https://www.newhavendisplay.com/app_notes/ST7920.pdf)
- [Documentação U8glib](https://github.com/olikraus/u8glib/wiki)

---

**Última atualização:** 22 de novembro de 2025  
**Projeto:** Sentinela - Sistema de Monitoramento de Energia
