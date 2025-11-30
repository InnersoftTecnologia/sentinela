# SENTINELA

**Sistema Inteligente de Monitoramento de Energia e Nobreak**

[![License](https://img.shields.io/badge/License-MIT-blue.svg)](LICENSE)
[![Platform](https://img.shields.io/badge/Platform-Arduino%20Mega%202560-00979D.svg)](https://www.arduino.cc/)
[![Version](https://img.shields.io/badge/Version-3.0-green.svg)](CHANGELOG.md)

---

## 📋 Sobre o Projeto

**Sentinela** é um sistema embarcado de monitoramento inteligente de energia elétrica, desenvolvido para detectar e notificar falhas na rede da concessionária e no sistema de nobreak em tempo real. O projeto integra hardware Arduino com comunicação Ethernet, display OLED, e envio de notificações via WhatsApp (WAHA API).

### Desenvolvido por

**Innersoft Tecnologia Ltda**
**Autor:** Charles Bruno da Silva
**Data de Início:** 22 de novembro de 2025
**Status:** Produção

---

## 🎯 Funcionalidades Principais

### Monitoramento de Energia
- ✅ **Detecção de queda de energia** na rede da concessionária
- ✅ **Monitoramento de saída do nobreak** (UPS)
- ✅ **Medição de tensão das baterias** (sistema 24V)
- ✅ **Debounce inteligente** para evitar falsos positivos
- ✅ **Filtro de média móvel** para leituras analógicas estáveis

### Notificações WhatsApp
- 📱 **Alertas instantâneos** via WhatsApp (integração WAHA API)
- 🔔 **Múltiplos destinatários** (até 5 contatos configuráveis)
- 📊 **Mensagens personalizadas** por tipo de evento
- ⏰ **Notificações de restauração** quando energia é normalizada
- 🔋 **Alertas de bateria fraca/crítica** com intervalos configuráveis

### Interface Web
- 🌐 **Dashboard em tempo real** com status do sistema
- ⚙️ **Configuração completa via navegador** (sem necessidade de reprogramação)
- 🔐 **Proteção por senha** (HTTP Basic Auth)
- 📈 **Estatísticas de eventos** (quedas, restaurações, uptime)
- 🧪 **Página de testes** para validação de sensores

### Display OLED
- 📺 **Display ST7920 128x64** com informações em tempo real
- 🎨 **Modo apresentação** com alternância automática de telas
- 📊 **Indicadores visuais** de status de rede, nobreak e bateria
- ⏱️ **Sincronização NTP** com exibição de data/hora
- 🔄 **Modo visualização** com rolagem automática de informações

### Armazenamento e Configuração
- 💾 **Configuração persistente na EEPROM** com validação CRC16
- 🔄 **Sistema de migração** automática de versões de configuração
- 📝 **Terminal serial interativo** para configuração (Python)
- 🌍 **Suporte a fuso horário** configurável
- 🏢 **Dados da empresa/cliente** (CPF/CNPJ, Nome/Razão Social)

### Recursos de Rede
- 🌐 **Ethernet W5500** com suporte DHCP ou IP estático
- 🕐 **Sincronização automática de tempo** via NTP (Google Time Server)
- 📡 **Detecção de conectividade** (link físico + internet)
- 🔄 **Heartbeat configurável** para monitoramento remoto
- 🌍 **Servidor HTTP embarcado** para interface web

---

## 🔧 Hardware Necessário

### Componentes Principais

| Componente | Especificação | Quantidade |
|------------|---------------|------------|
| **Arduino Mega 2560** | ATmega2560, 16MHz, 8KB SRAM, 256KB Flash | 1 |
| **Ethernet Shield W5500** | SPI, 10/100 Mbps, com slot SD Card | 1 |
| **Display OLED ST7920** | 128x64, modo serial, biblioteca U8glib | 1 |
| **Fonte 5V** | Para sensor rede concessionária | 1 |
| **Fonte 5V** | Para sensor saída nobreak | 1 |
| **Resistor 20kΩ** | Divisor de tensão (bateria) | 1 |
| **Resistor 5kΩ** | Divisor de tensão (bateria) | 1 |
| **Capacitor 100nF** | Filtro de ruído (opcional) | 2 |
| **Baterias 12V 65Ah** | Chumbo-ácido, série (24V nominal) | 2 |

### Pinagem do Arduino Mega 2560

#### Display ST7920 (Serial Mode)
| Pino Arduino | Função | Pino Display |
|--------------|--------|--------------|
| 4 | RS | RS |
| 5 | R/W | R/W |
| 6 | E | E |
| GND | PSB | GND (modo serial) |
| 5V | VCC | 5V |
| GND | GND | GND |

#### Ethernet Shield W5500 (SPI)
| Pino Arduino | Função |
|--------------|--------|
| 50 | MISO |
| 51 | MOSI |
| 52 | SCK |
| 53 | CS (Chip Select) |
| 4 | CS SD Card (opcional) |

#### Sensores de Energia
| Pino Arduino | Função | Descrição |
|--------------|--------|-----------|
| A1 | Sensor Rede | Entrada analógica 5V (rede concessionária) |
| A2 | Sensor Nobreak | Entrada analógica 5V (saída nobreak) |
| A0 | Voltímetro | Entrada analógica 24V→5V (tensão baterias) |

### Divisor de Tensão (Bateria 24V)

```
24V ───[20kΩ]───┬───[5kΩ]─── GND
                │
                └─── A0 (máx 5V)
```

**Cálculo:**
- V_out = V_in × (R2 / (R1 + R2))
- V_out = 24V × (5kΩ / 25kΩ) = 4.8V ✅
- Tensão Real = analogRead(A0) × (5.0 / 1023.0) × 5.0

---

## 📚 Bibliotecas Necessárias

| Biblioteca | Versão | Função |
|------------|--------|--------|
| `U8glib` | 1.19.1+ | Display ST7920 128x64 |
| `Ethernet` | 2.0.0+ | Comunicação W5500 |
| `EEPROM` | Built-in | Armazenamento persistente |
| `SPI` | Built-in | Comunicação SPI |
| `EthernetUdp` | Built-in | Cliente NTP |

### Instalação via Arduino CLI

```bash
arduino-cli lib install U8glib
arduino-cli lib install Ethernet
```

---

## 🚀 Instalação e Configuração

### 1. Preparação do Hardware

1. **Conecte o Ethernet Shield W5500** ao Arduino Mega 2560
2. **Conecte o Display ST7920** conforme pinagem (RS=4, R/W=5, E=6, PSB=GND)
3. **Configure o divisor de tensão** (20kΩ + 5kΩ) para leitura de bateria
4. **Conecte os sensores de energia** nos pinos A1 e A2
5. **Conecte o cabo Ethernet** à rede local

### 2. Upload do Firmware

```bash
cd ~/Arduino/projetos/sentinela

# Compilar
arduino-cli compile --fqbn arduino:avr:mega sentinela

# Upload
arduino-cli upload -p /dev/ttyACM0 --fqbn arduino:avr:mega sentinela
```

### 3. Configuração Inicial

#### Opção 1: Terminal Serial Interativo (Python)

```bash
# Executar terminal interativo
python3 terminal.py

# Comandos disponíveis:
# [1] Configurar Rede
# [2] Configurar Contatos WhatsApp
# [3] Configurar API/Webhook
# [4] Configurar Heartbeat
# [5] Ver Configuração Atual
# [6] Salvar na EEPROM
# [7] Carregar da EEPROM
# [8] Reset para Padrões
```

#### Opção 2: Script de Configuração (Python)

```bash
python3 config_sentinela.py
```

#### Opção 3: Interface Web

1. Conecte o Arduino à rede
2. Acesse via navegador: `http://192.168.1.100` (IP padrão)
3. Usuário: `admin`
4. Senha: `sentinel@2560`
5. Configure parâmetros via formulário web
6. Clique em "Salvar Configuração"

### 4. Configuração de Rede

#### DHCP (Automático)
```
Modo: DHCP
Arduino obtém IP automaticamente do roteador
```

#### IP Estático (Padrão de Fábrica)
```
IP:      192.168.1.100
Gateway: 192.168.1.1
Subnet:  255.255.255.0
DNS:     8.8.8.8
```

---

## 🌐 API WhatsApp (WAHA)

### Configuração WAHA

```
URL: http://chatfacil.net.br:3000/api/sendText
Session: default
API Key: (configurar via interface)
```

### Formato de Contatos

```
Telefone: 11 dígitos (DDD + 9 + número)
Exemplo: 87991130207
WhatsApp ID: 5587991130207@c.us (conversão automática)
```

### Tipos de Mensagens

#### 1. Queda de Energia (Rede Concessionária)
```
🚨 ALERTA SENTINELA

⚡ QUEDA DE ENERGIA
Rede Concessionária: FALHA
Status Nobreak: OK (em operação)
Baterias: 24.3V (OK)

Data/Hora: 22/11/2025 15:30:45
```

#### 2. Falha no Nobreak
```
🔴 ALERTA CRÍTICO - SENTINELA

⚠️ FALHA NO NOBREAK
Rede Concessionária: OK
Saída Nobreak: FALHA
Baterias: 23.1V

⚡ AÇÃO NECESSÁRIA IMEDIATA!
Data/Hora: 22/11/2025 15:30:45
```

#### 3. Bateria Fraca/Crítica
```
⚠️ AVISO SENTINELA

🔋 BATERIA FRACA
Tensão: 21.5V (Mínimo: 22V)
Rede: OK
Nobreak: OK

Recomendação: Verificar baterias
Data/Hora: 22/11/2025 15:30:45
```

#### 4. Restauração de Energia
```
✅ SENTINELA - SISTEMA NORMALIZADO

⚡ Rede Concessionária: RESTAURADA
Status Nobreak: OK
Baterias: 24.8V (Carregando)

Duração da falha: 15 minutos
Data/Hora: 22/11/2025 15:45:30
```

---

## 📊 Interface Web

### Dashboard (/)

Exibe em tempo real:
- Status da rede concessionária (OK/FALHA)
- Status da saída do nobreak (OK/FALHA)
- Tensão das baterias com gauge visual
- Data/hora sincronizada via NTP
- Estatísticas de eventos (quedas, restaurações)
- Uptime do sistema
- Contadores de eventos

### Configurações (/config)

Permite configurar:
- Rede (DHCP ou Estático)
- Contatos WhatsApp (até 5)
- URL e chave da API WAHA
- Intervalo de heartbeat
- Fuso horário (UTC offset)
- Dados da empresa (CPF/CNPJ, Nome/Razão Social)
- Habilitar/desabilitar envio WhatsApp

### Testes (/test)

Funcionalidades de teste:
- Enviar mensagem WhatsApp de teste
- Simular queda de rede
- Simular falha de nobreak
- Visualizar leituras analógicas em tempo real
- Forçar sincronização NTP

---

## 🛠️ Estrutura do Projeto

```
sentinela/
├── sentinela/
│   └── sentinela.ino           # Sketch principal (código completo)
├── tests/
│   ├── test_display/
│   │   └── test_display.ino    # Teste isolado do display ST7920
│   ├── test_ethernet/
│   │   └── test_ethernet.ino   # Teste de conectividade Ethernet
│   └── test_sd/
│       └── test_sd.ino         # Teste de SD Card (futuro)
├── examples/
│   └── sd_json_logger.ino      # Exemplo de log JSON em SD Card
├── shell-scripts/
│   ├── upload.sh               # Script de upload automático
│   ├── monitor_serial.sh       # Monitor serial colorido
│   ├── setup-router.sh         # Configuração de roteamento (v1)
│   └── setup-router-v2.sh      # Configuração de roteamento (v2)
├── docs/
│   ├── CONTEXTO.md             # Contexto e visão do projeto
│   ├── PRD.md                  # Product Requirements Document
│   ├── RESUMO.md               # Resumo do progresso
│   ├── README-ROUTER.md        # Guia de roteamento
│   ├── TESTE-ETHERNET.md       # Guia de testes Ethernet
│   ├── TERMINAL-SERIAL.md      # Documentação do terminal serial
│   ├── SD_CARD_JSON.md         # Guia SD Card + JSON
│   └── CHANGELOG-CONFIG.md     # Histórico de mudanças
├── terminal.py                 # Terminal serial interativo (Python)
├── config_sentinela.py         # Script de configuração (Python)
└── README.md                   # Este arquivo
```

---

## 🔍 Monitoramento de Energia

### Estados do Sistema

| Estado | Rede | Nobreak | Descrição |
|--------|------|---------|-----------|
| **NORMAL** | ✅ OK | ✅ OK | Sistema operando normalmente |
| **REDE_FALHA** | ❌ FALHA | ✅ OK | Nobreak assumiu (em bateria) |
| **NOBREAK_FALHA** | ✅ OK | ❌ FALHA | Problema no nobreak (CRÍTICO!) |
| **CRÍTICO** | ❌ FALHA | ❌ FALHA | Ambos em falha (emergência) |

### Thresholds de Tensão da Bateria

```cpp
BATERIA_CRITICA:   < 20.0V  // Notificação imediata
BATERIA_FRACA:     < 22.0V  // Aviso preventivo
BATERIA_BOA:       22-26V   // Operação normal
BATERIA_COMPLETA:  > 26.0V  // Carregando
```

### Debounce e Filtros

```cpp
DEBOUNCE_DELAY:          2000ms   // 2 segundos
SAMPLE_INTERVAL:         100ms    // Leitura a cada 100ms
ENERGIA_FILTER_SAMPLES:  5        // Média móvel de 5 amostras
ENERGIA_THRESHOLD_ON:    600      // ADC > 600 = energia presente
ENERGIA_THRESHOLD_OFF:   300      // ADC < 300 = energia ausente
```

---

## ⚙️ Configuração Avançada

### Estrutura de Dados EEPROM

```cpp
struct SentinelaConfig {
    char magic[5];                  // "SENT" (validação)
    uint16_t version;               // Versão da config (atual: 3)
    NetworkConfig network;          // Config de rede (17 bytes)
    Contact contacts[5];            // 5 contatos (315 bytes)
    char webhookUrl[129];           // URL WAHA (128 + null)
    char apiKey[65];                // API Key (64 + null)
    char wahaSession[21];           // Session WAHA (20 + null)
    bool whatsappEnabled;           // Flag habilitar WhatsApp
    unsigned long heartbeatInterval;// Intervalo heartbeat (ms)
    int8_t timezoneOffset;          // Fuso horário (UTC-3 = -3)
    char empresaCpfCnpj[19];        // CPF/CNPJ (18 + null)
    char empresaNome[101];          // Nome/Razão Social (100 + null)
    uint16_t crc;                   // CRC16 para validação
};
```

### Migração Automática de Versões

O sistema detecta automaticamente versões antigas de configuração e aplica migração:

- **v1 → v2:** Adiciona campo `wahaSession`
- **v2 → v3:** Adiciona campo `whatsappEnabled`

---

## 🧪 Testes

### Teste de Display

```bash
cd tests/test_display
arduino-cli compile --fqbn arduino:avr:mega .
arduino-cli upload -p /dev/ttyACM0 --fqbn arduino:avr:mega .
```

### Teste de Ethernet

```bash
cd tests/test_ethernet
arduino-cli compile --fqbn arduino:avr:mega .
arduino-cli upload -p /dev/ttyACM0 --fqbn arduino:avr:mega .
timeout 30 cat /dev/ttyACM0  # Monitorar serial
```

### Monitor Serial

```bash
# Opção 1: Script colorido
./shell-scripts/monitor_serial.sh

# Opção 2: Arduino CLI
arduino-cli monitor -p /dev/ttyACM0 -c baudrate=9600

# Opção 3: Terminal interativo
python3 terminal.py
```

---

## 📡 Sincronização NTP

O sistema sincroniza automaticamente com o servidor NTP do Google:

```
Servidor: time.google.com (216.239.35.0)
Porta: 123 (UDP)
Intervalo: 30 segundos
Fuso Horário: Configurável (padrão: UTC-3 Brasília)
```

---

## 🔐 Segurança

### Autenticação HTTP

- **Usuário:** `admin`
- **Senha:** `sentinel@2560` (alterar em produção)
- **Método:** HTTP Basic Authentication

### Proteção de Dados

- API Key armazenada na EEPROM (não em código)
- Validação CRC16 para integridade de configuração
- Telefones mascarados na interface web

---

## 📈 Estatísticas e Logs

O sistema mantém contadores persistentes de:

- ✅ Total de quedas de rede
- ✅ Total de restaurações de rede
- ✅ Total de quedas de nobreak
- ✅ Total de restaurações de nobreak
- ✅ Uptime do sistema
- ✅ Tempo total sem energia
- ✅ Última falha detectada (timestamp)

---

## 🐛 Troubleshooting

### Display não mostra nada

1. Verificar contraste (potenciômetro no display)
2. Confirmar PSB conectado ao GND (modo serial)
3. Verificar pinagem (RS=4, R/W=5, E=6)
4. Testar com `tests/test_display/`

### Ethernet não conecta

1. Verificar cabo de rede conectado
2. Confirmar pino CS correto (53)
3. Testar DHCP vs. IP Estático
4. Executar `tests/test_ethernet/`

### WhatsApp não envia

1. Verificar URL da API WAHA
2. Confirmar API Key válida
3. Verificar conectividade com internet
4. Habilitar envio WhatsApp no config (`whatsappEnabled = true`)
5. Testar via página `/test`

### Leituras de bateria instáveis

1. Verificar divisor de tensão (20kΩ + 5kΩ)
2. Adicionar capacitor 100nF no pino A0
3. Aumentar `ENERGIA_FILTER_SAMPLES`
4. Calibrar via interface web

---

## 🤝 Contribuindo

Contribuições são bem-vindas! Para contribuir:

1. Fork o repositório
2. Crie uma branch para sua feature (`git checkout -b feature/MinhaFeature`)
3. Commit suas mudanças (`git commit -m 'Adiciona MinhaFeature'`)
4. Push para a branch (`git push origin feature/MinhaFeature`)
5. Abra um Pull Request

---

## 📝 Licença

Este projeto é licenciado sob a [Licença MIT](LICENSE).

Copyright (c) 2025 **Innersoft Tecnologia Ltda**
Autor: **Charles Bruno da Silva**

---

## 📞 Suporte

Para suporte técnico ou dúvidas:

- **Email:** contato@innersoft.com.br
- **Website:** https://innersoft.com.br
- **GitHub Issues:** [Reportar problema](https://github.com/innersoft/sentinela/issues)

---

## 🙏 Agradecimentos

- Comunidade Arduino pela plataforma e bibliotecas
- Projeto U8glib pelo suporte a displays gráficos
- WAHA Team pela API de WhatsApp
- Todos os contribuidores e testadores

---

## 📌 Roadmap

### Versão 3.x (Atual)
- ✅ Monitoramento de energia (rede + nobreak)
- ✅ Notificações WhatsApp
- ✅ Interface web completa
- ✅ Display OLED ST7920
- ✅ Sincronização NTP
- ✅ Terminal serial interativo

### Versão 4.0 (Planejado)
- [ ] Suporte a SD Card (log JSON)
- [ ] Gráficos históricos de eventos
- [ ] API REST para integração
- [ ] Suporte a múltiplos sensores
- [ ] Alertas por Telegram/Email
- [ ] App mobile (opcional)

---

**Desenvolvido com dedicação por Innersoft Tecnologia Ltda**
**Monitoramento inteligente para sistemas críticos** 🚀

