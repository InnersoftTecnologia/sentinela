# SD Card e JSON no Arduino

## 📋 Resumo

**Sim, é possível!** O Arduino pode:
- ✅ Usar SD Card (biblioteca `SD.h`)
- ✅ Gravar arquivos JSON
- ✅ Ler arquivos JSON
- ⚠️ **NÃO** tem banco de dados relacional tradicional (SQL)
- ✅ Pode simular banco de dados com arquivos JSON estruturados

---

## 🔌 Hardware Necessário

### Ethernet Shield W5500 (seu caso)
- **SD Card Slot:** Já integrado no shield
- **Pino CS do SD:** Geralmente **pino 4** (padrão)
- **Pino CS do Ethernet:** Pino 10 ou 53
- **Formato:** FAT32 (formate o cartão antes de usar)

### Outras Opções
- **Módulo SD Card standalone:** Usa SPI (pinos 11, 12, 13 + CS)
- **MicroSD Card Adapter:** Conecta via SPI

---

## 📚 Bibliotecas Necessárias

```cpp
#include <SD.h>              // Biblioteca padrão do Arduino
#include <SPI.h>             // Comunicação SPI (já incluída no SD.h)
#include <ArduinoJson.h>     // Para manipular JSON (já no projeto)
```

---

## 🎯 Limitações do Arduino

### ❌ O que NÃO é possível:
1. **Banco de dados SQL** (MySQL, PostgreSQL, SQLite)
2. **Queries complexas** (JOIN, GROUP BY, etc.)
3. **Transações ACID** completas
4. **Índices automáticos**
5. **Concorrência** (múltiplos acessos simultâneos)

### ✅ O que É possível:
1. **Arquivos JSON** (leitura/escrita)
2. **Estrutura de dados** personalizada
3. **Logs** em arquivos de texto
4. **Backup de configurações**
5. **Histórico de eventos**
6. **Simulação de banco** com arquivos JSON organizados

---

## 💡 Estratégias de Uso

### 1. **Arquivo Único JSON** (Simples)
```json
{
  "eventos": [
    {"timestamp": 1234567890, "tipo": "queda_rede", "status": "ok"},
    {"timestamp": 1234567891, "tipo": "restauracao", "status": "ok"}
  ],
  "config": {
    "empresa": "Clinica de Radiologia",
    "ip": "10.10.10.17"
  }
}
```

**Vantagens:**
- ✅ Simples de implementar
- ✅ Fácil de ler/escrever
- ✅ Compatível com APIs web

**Desvantagens:**
- ❌ Precisa reescrever arquivo inteiro para atualizar
- ❌ Pode ficar lento com muitos dados
- ❌ Risco de corrupção se interrompido durante escrita

### 2. **Múltiplos Arquivos JSON** (Recomendado)
```
/sd/
  ├── config.json          # Configurações
  ├── eventos/
  │   ├── 2025-11-22.json  # Eventos do dia
  │   └── 2025-11-23.json
  ├── logs/
  │   └── sistema.log      # Logs de sistema
  └── backup/
      └── config_backup.json
```

**Vantagens:**
- ✅ Organização melhor
- ✅ Escrita mais rápida (apenas um arquivo)
- ✅ Fácil backup seletivo
- ✅ Menor risco de corrupção

**Desvantagens:**
- ❌ Mais complexo de gerenciar
- ❌ Precisa gerenciar múltiplos arquivos

### 3. **Arquivo de Log Rotativo** (Para eventos)
```
/sd/
  ├── eventos_001.json  # Arquivo atual
  ├── eventos_002.json  # Quando 001 fica cheio
  └── eventos_003.json  # Rotação automática
```

**Vantagens:**
- ✅ Controle de tamanho
- ✅ Histórico preservado
- ✅ Fácil limpeza de dados antigos

---

## 📝 Exemplo Prático: Gravar Eventos em JSON

### Exemplo 1: Gravar um Evento

```cpp
#include <SD.h>
#include <ArduinoJson.h>

const int SD_CS_PIN = 4;

void setup() {
    Serial.begin(9600);
    
    // Inicializar SD Card
    if (!SD.begin(SD_CS_PIN)) {
        Serial.println(F("ERRO: SD Card não inicializado!"));
        return;
    }
    
    Serial.println(F("SD Card OK!"));
}

void loop() {
    // Simular evento de queda de energia
    gravarEvento("queda_rede", "Rede elétrica caiu");
    delay(5000);
}

void gravarEvento(String tipo, String descricao) {
    // Criar objeto JSON
    StaticJsonDocument<512> doc;
    doc["timestamp"] = millis();
    doc["tipo"] = tipo;
    doc["descricao"] = descricao;
    doc["status"] = "ok";
    
    // Abrir arquivo (append mode)
    File file = SD.open("eventos.json", FILE_WRITE);
    if (!file) {
        Serial.println(F("ERRO: Não foi possível abrir eventos.json"));
        return;
    }
    
    // Serializar JSON
    serializeJson(doc, file);
    file.println(); // Nova linha para cada evento
    
    file.close();
    Serial.println(F("Evento gravado!"));
}
```

### Exemplo 2: Ler Eventos

```cpp
void lerEventos() {
    File file = SD.open("eventos.json", FILE_READ);
    if (!file) {
        Serial.println(F("Arquivo não encontrado"));
        return;
    }
    
    // Ler linha por linha
    while (file.available()) {
        String linha = file.readStringUntil('\n');
        
        // Parsear JSON
        StaticJsonDocument<512> doc;
        DeserializationError error = deserializeJson(doc, linha);
        
        if (error) {
            Serial.print(F("Erro ao parsear: "));
            Serial.println(error.c_str());
            continue;
        }
        
        // Acessar dados
        Serial.print(F("Tipo: "));
        Serial.println(doc["tipo"].as<String>());
        Serial.print(F("Descrição: "));
        Serial.println(doc["descricao"].as<String>());
    }
    
    file.close();
}
```

### Exemplo 3: Gravar Array de Eventos

```cpp
void gravarEventoArray(String tipo, String descricao) {
    // Ler arquivo existente
    String conteudo = "";
    File fileRead = SD.open("eventos.json", FILE_READ);
    if (fileRead) {
        while (fileRead.available()) {
            conteudo += (char)fileRead.read();
        }
        fileRead.close();
    }
    
    // Parsear JSON existente
    StaticJsonDocument<2048> doc;
    if (conteudo.length() > 0) {
        deserializeJson(doc, conteudo);
    }
    
    // Criar novo evento
    JsonArray eventos = doc["eventos"].to<JsonArray>();
    JsonObject novoEvento = eventos.createNestedObject();
    novoEvento["timestamp"] = millis();
    novoEvento["tipo"] = tipo;
    novoEvento["descricao"] = descricao;
    
    // Reescrever arquivo
    File fileWrite = SD.open("eventos.json", FILE_WRITE);
    if (fileWrite) {
        serializeJson(doc, fileWrite);
        fileWrite.close();
        Serial.println(F("Evento adicionado ao array!"));
    }
}
```

---

## 🗂️ Estrutura Recomendada para o Sentinela

```
/sd/
  ├── config/
  │   └── backup.json          # Backup da configuração
  ├── eventos/
  │   ├── 2025-11-22.json     # Eventos por data
  │   └── 2025-11-23.json
  ├── logs/
  │   └── sistema.log          # Logs de sistema
  └── stats/
      └── diario.json          # Estatísticas diárias
```

### Exemplo de Estrutura JSON por Data

**eventos/2025-11-22.json:**
```json
{
  "data": "2025-11-22",
  "eventos": [
    {
      "hora": "14:30:15",
      "tipo": "queda_rede",
      "duracao_segundos": 45,
      "restaurado": true
    },
    {
      "hora": "16:20:30",
      "tipo": "queda_nobreak",
      "duracao_segundos": 10,
      "restaurado": true
    }
  ],
  "total_eventos": 2,
  "tempo_total_sem_energia": 55
}
```

---

## ⚠️ Considerações Importantes

### 1. **Tamanho do Buffer JSON**
```cpp
// Para arquivos pequenos (< 1KB)
StaticJsonDocument<512> doc;

// Para arquivos médios (1-4KB)
StaticJsonDocument<2048> doc;

// Para arquivos grandes (> 4KB)
DynamicJsonDocument doc(8192); // Usa heap (cuidado!)
```

### 2. **Gerenciamento de Memória**
- Arduino Mega tem **8KB de RAM**
- Evite buffers muito grandes
- Prefira `StaticJsonDocument` quando possível
- Use `DynamicJsonDocument` apenas quando necessário

### 3. **Corrupção de Arquivos**
- **Problema:** Se Arduino resetar durante escrita, arquivo pode corromper
- **Solução:** 
  - Use arquivos temporários
  - Escreva em `.tmp`, depois renomeie
  - Ou use checksum/validação JSON

### 4. **Performance**
- **Leitura:** Rápida (depende do tamanho)
- **Escrita:** Pode ser lenta (especialmente reescrevendo arquivo inteiro)
- **Recomendação:** Use append mode quando possível

---

## 🔧 Funções Úteis

### Verificar se SD Card está presente
```cpp
bool sdCardPresente() {
    return SD.begin(SD_CS_PIN);
}
```

### Listar arquivos
```cpp
void listarArquivos() {
    File root = SD.open("/");
    while (true) {
        File entry = root.openNextFile();
        if (!entry) break;
        
        Serial.print(entry.name());
        if (!entry.isDirectory()) {
            Serial.print(F(" ("));
            Serial.print(entry.size());
            Serial.println(F(" bytes)"));
        }
        entry.close();
    }
}
```

### Criar diretório
```cpp
// Nota: SD.h não suporta criar diretórios diretamente
// Você precisa criar arquivos com caminho completo:
// SD.open("eventos/2025-11-22.json", FILE_WRITE);
```

### Verificar espaço livre
```cpp
// Infelizmente, SD.h não fornece função direta
// Você precisa calcular manualmente ou usar biblioteca externa
```

---

## 🚀 Integração com o Projeto Sentinela

### Casos de Uso Sugeridos:

1. **Log de Eventos de Energia**
   - Gravar cada queda/restauração
   - Timestamp, duração, tipo de evento

2. **Backup de Configuração**
   - Fazer backup automático da EEPROM
   - Permitir restore via web

3. **Estatísticas Diárias**
   - Total de quedas por dia
   - Tempo total sem energia
   - Média de duração

4. **Histórico para Dashboard Web**
   - API pode ler JSON do SD
   - Exibir gráficos e estatísticas

---

## 📦 Exemplo Completo: Sistema de Log

```cpp
#include <SD.h>
#include <ArduinoJson.h>

const int SD_CS_PIN = 4;

class EventLogger {
private:
    String getDataAtual() {
        // Retorna "2025-11-22"
        // Implementar com RTC ou NTP
        return "2025-11-22";
    }
    
public:
    bool iniciar() {
        return SD.begin(SD_CS_PIN);
    }
    
    void logarEvento(String tipo, String descricao) {
        String arquivo = "eventos/" + getDataAtual() + ".json";
        
        // Ler arquivo existente
        String conteudo = "";
        File file = SD.open(arquivo, FILE_READ);
        if (file) {
            while (file.available()) {
                conteudo += (char)file.read();
            }
            file.close();
        }
        
        // Parsear ou criar novo
        StaticJsonDocument<2048> doc;
        if (conteudo.length() > 0) {
            deserializeJson(doc, conteudo);
        } else {
            doc["data"] = getDataAtual();
            doc["eventos"] = JsonArray();
        }
        
        // Adicionar novo evento
        JsonObject evento = doc["eventos"].createNestedObject();
        evento["hora"] = "14:30:15"; // Implementar com RTC
        evento["tipo"] = tipo;
        evento["descricao"] = descricao;
        evento["timestamp"] = millis();
        
        // Reescrever
        file = SD.open(arquivo, FILE_WRITE);
        if (file) {
            serializeJsonPretty(doc, file);
            file.close();
        }
    }
};

EventLogger logger;

void setup() {
    Serial.begin(9600);
    if (logger.iniciar()) {
        Serial.println(F("SD Card OK!"));
    }
}

void loop() {
    logger.logarEvento("queda_rede", "Rede elétrica caiu");
    delay(10000);
}
```

---

## ✅ Conclusão

**Sim, é totalmente viável usar SD Card com JSON no Arduino!**

**Recomendações:**
1. ✅ Use arquivos JSON organizados por data/tipo
2. ✅ Prefira `StaticJsonDocument` para economizar RAM
3. ✅ Implemente validação de JSON ao ler
4. ✅ Use append mode quando possível (mais rápido)
5. ✅ Faça backup periódico de arquivos importantes

**Para o Sentinela:**
- Log de eventos de energia
- Backup de configuração
- Estatísticas e histórico
- Integração com dashboard web

---

**Última atualização:** 22 de novembro de 2025

