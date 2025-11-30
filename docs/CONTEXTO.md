# Contexto do Projeto Sentinela

**Data de Início:** 22 de novembro de 2025
**Desenvolvedor:** cbruno
**Hardware:** Arduino Mega 2560 + Ethernet Shield W5500

## Visão Geral

O **Sentinela** é uma solução de monitoramento inteligente de energia elétrica e nobreak, com notificações via WhatsApp e interface web para configuração.

## Objetivo do Projeto

Monitorar a estabilidade da rede elétrica em dois pontos críticos:
1. **Rede da concessionária** (entrada principal)
2. **Saída do nobreak** (energia backup)

Enviar alertas via WhatsApp quando houver falhas ou quedas de energia em qualquer um dos pontos monitorados.

## Arquitetura do Sistema

### Hardware

#### Arduino Mega 2560
- Microcontrolador principal
- Conectado via USB (/dev/ttyACM0)
- Porta Serial: 9600 baud

#### Ethernet Shield W5500
- Comunicação de rede
- IP estático configurável
- Conexão com servidor WAHA

#### Display OLED 128x64
- Biblioteca: U8g2lib
- Interface: I2C ou SPI
- Exibição em tempo real do status

#### Sensores de Energia (2x)
- **Sensor 1:** Fonte 5V na rede da concessionária
- **Sensor 2:** Fonte 5V na saída do nobreak
- Monitoramento: Presença/ausência de tensão

#### Voltímetro de Bateria (Opcional)
- Monitoramento: 2 baterias 65Ah em série (24V)
- Divisor de tensão para leitura analógica
- Proteção: Redução 24V → 5V (pino analógico)

### Software

#### Bibliotecas Necessárias
- `Ethernet.h` - Comunicação rede W5500
- `EEPROM.h` - Armazenamento de configurações
- `U8g2lib.h` - Display OLED 128x64
- `ArduinoJson.h` - Manipulação de JSON para API
- `WebServer` (ou equivalente) - Interface HTTP de configuração

#### Funcionalidades Core

1. **Monitoramento de Energia**
   - Leitura contínua dos 2 sensores (rede + nobreak)
   - Detecção de falhas/quedas
   - Monitoramento de tensão das baterias (24V)

2. **Interface Web de Configuração**
   - Página HTML para configuração
   - Cadastro de números de telefone (formato: 87991130207)
   - Armazenamento em EEPROM
   - Configuração de IP, gateway, etc.

3. **Notificação via WhatsApp**
   - Integração com WAHA (chatfacil.net.br)
   - Envio de POST request quando detectar falha
   - Mensagens customizadas por tipo de falha

4. **Display OLED**
   - Status da rede concessionária
   - Status da saída do nobreak
   - Voltímetro das baterias (24V)
   - Indicadores visuais (ícones/símbolos)

#### Estrutura de Dados (EEPROM)

```cpp
struct Config {
  char telefone1[15];    // (87991130207)
  char telefone2[15];    // Opcional
  char telefone3[15];    // Opcional
  IPAddress ip;
  IPAddress gateway;
  IPAddress subnet;
  IPAddress dns;
  byte mac[6];
  char waha_server[50];  // chatfacil.net.br
  char waha_token[100];
  uint16_t checksum;     // Validação
};
```

## Integração WAHA (WhatsApp API)

### Servidor
- **URL:** chatfacil.net.br
- **Método:** POST
- **Autenticação:** Token/API Key

### Payload de Exemplo
```json
{
  "chatId": "5587991130207@c.us",
  "text": "🚨 ALERTA SENTINELA\n\nFalha detectada: Rede Concessionária\nData/Hora: 22/11/2025 10:30:45\nStatus Nobreak: OK\nBaterias: 24.5V"
}
```

## Pinagem do Arduino Mega 2560

### Ethernet Shield W5500 (SPI)
- MOSI: 51
- MISO: 50
- SCK: 52
- CS: 53 (ou 10, dependendo do shield)

### Display OLED 128x64 (I2C)
- SDA: 20
- SCL: 21

### Sensores de Energia
- Sensor Rede Concessionária: Pino Digital 2
- Sensor Saída Nobreak: Pino Digital 3

### Voltímetro Bateria
- Entrada Analógica: A0
- Divisor de tensão: 24V → 5V (resistores 15kΩ + 5kΩ)

## Interface Web de Configuração

### Páginas
1. **Dashboard** (`/`)
   - Status em tempo real
   - Última atualização
   - Histórico de eventos

2. **Configurações** (`/config`)
   - Números de telefone WhatsApp
   - Configurações de rede
   - Servidor WAHA

3. **Testes** (`/test`)
   - Testar envio WhatsApp
   - Simular falhas
   - Verificar sensores

## Fluxo de Operação

1. **Inicialização**
   - Carregar configurações da EEPROM
   - Inicializar Ethernet Shield
   - Inicializar Display OLED
   - Configurar pinos de entrada/saída

2. **Loop Principal**
   - Monitorar sensor rede concessionária
   - Monitorar sensor saída nobreak
   - Ler tensão das baterias (A0)
   - Atualizar display OLED
   - Processar requisições HTTP
   - Enviar alertas se necessário

3. **Detecção de Falha**
   - Debounce (evitar falsos positivos)
   - Identificar tipo de falha
   - Enviar POST para WAHA
   - Registrar evento
   - Atualizar display

## Critérios de Alerta

### Rede Concessionária
- **Falha:** Ausência de 5V no sensor 1
- **Mensagem:** "Queda de energia na rede principal"
- **Prioridade:** ALTA

### Saída Nobreak
- **Falha:** Ausência de 5V no sensor 2
- **Mensagem:** "Falha na saída do nobreak"
- **Prioridade:** CRÍTICA

### Baterias
- **Aviso:** Tensão < 22V (bateria fraca)
- **Alerta:** Tensão < 20V (bateria crítica)
- **Prioridade:** MÉDIA/ALTA

## Estrutura de Arquivos

```
~/Arduino/projetos/sentinela/
├── CONTEXTO.md                 # Este arquivo
├── PRD.md                      # Product Requirements Document
├── sentinela.ino               # Sketch principal
├── config.h                    # Configurações e constantes
├── networking.cpp/.h           # Funções Ethernet/HTTP
├── display.cpp/.h              # Funções do display OLED
├── sensors.cpp/.h              # Leitura de sensores
├── notifications.cpp/.h        # Envio de notificações WAHA
├── eeprom_manager.cpp/.h       # Gerenciamento EEPROM
└── web_interface.h             # HTML da interface web
```

## Configuração Inicial Padrão

```cpp
IP: 192.168.1.178
Gateway: 192.168.1.1
Subnet: 255.255.255.0
DNS: 192.168.1.1
MAC: DE:AD:BE:EF:FE:EE

WAHA Server: chatfacil.net.br
Telefones: (vazios - configurar via web)
```

## Próximos Passos

1. [ ] Criar PRD detalhado
2. [ ] Implementar sketch base (inicialização)
3. [ ] Configurar Ethernet Shield W5500
4. [ ] Implementar leitura de sensores
5. [ ] Integrar display OLED U8g2
6. [ ] Desenvolver interface web
7. [ ] Implementar gerenciamento EEPROM
8. [ ] Integrar API WAHA
9. [ ] Testes e validação
10. [ ] Documentação final

---

**Desenvolvedor:** cbruno
**Status:** Planejamento
**Próxima Sessão:** Desenvolvimento via Cursor IDE
