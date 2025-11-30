# Changelog - Config Manager

**Data:** 22 de novembro de 2025
**Versão:** 1.2

---

## ✅ Novas Funcionalidades Implementadas

### 1. Opção [9] - Listar Contatos

Função dedicada para exibir os contatos cadastrados de forma limpa e formatada.

**Recursos:**
- Exibe telefone formatado: `(87) 99113-0207`
- Mostra nome completo de cada contato
- Indica slots vazios com mensagem amigável
- Interface consistente com o resto do sistema

**Exemplo de saída:**
```
╔════════════════════════════════════════════════╗
║         CONTATOS CADASTRADOS                   ║
╠════════════════════════════════════════════════╣
║ [1] (87) 99113-0207                            ║
║     Carlos Bruno                               ║
║                                                ║
║ [2] (87) 99113-0207                            ║
║     Bruno Silva                                ║
║                                                ║
╚════════════════════════════════════════════════╝
```

**Código adicionado:**
- Função `listContacts()` em [config_manager.ino:479-530](config_manager/config_manager.ino#L479-L530)
- Handler no loop principal: linha 684

---

### 2. Opção [R] - Reset de Fábrica

Função de reset completo da EEPROM com confirmação obrigatória.

**Recursos:**
- Apaga **TODOS** os 539 bytes de configuração da EEPROM
- Requer confirmação explícita digitando `SIM`
- Exibe aviso detalhado sobre dados que serão perdidos
- Aplica configuração padrão automaticamente após reset
- Interface visual com alertas destacados

**Dados apagados:**
- Configurações de rede (DHCP/IP estático)
- Todos os 5 contatos WhatsApp
- URL do webhook e API Key
- Configuração de heartbeat
- Magic number e CRC16

**Exemplo de uso:**
```
[R] → Reset de Fábrica
Digite 'SIM' para confirmar: SIM

[RESET] Apagando EEPROM...
[OK] EEPROM apagada com sucesso!
[INFO] Aplicando configuração padrão...

╔════════════════════════════════════════════════╗
║        RESET DE FÁBRICA CONCLUÍDO              ║
╠════════════════════════════════════════════════╣
║                                                ║
║  O dispositivo foi restaurado para os          ║
║  valores padrão de fábrica.                    ║
║                                                ║
║  Use a opção [6] para salvar a nova            ║
║  configuração na EEPROM.                       ║
║                                                ║
╚════════════════════════════════════════════════╝
```

**Código adicionado:**
- Função `factoryReset()` em [config_manager.ino:532-582](config_manager/config_manager.ino#L532-L582)
- Handler no loop principal: linha 686-688
- Suporta `R` ou `r` (case insensitive)

---

## 📊 Estatísticas Atualizadas

### Uso de Memória
- **Flash:** 27,520 bytes (10%) - aumento de ~600 bytes
- **RAM:** 1,216 bytes (14%) - sem alteração significativa
- **EEPROM:** 539 bytes (13%)

### Menu Atualizado
```
╔════════════════════════════════════════════════╗
║     SENTINELA - Configuração v1.0              ║
╠════════════════════════════════════════════════╣
║                                                ║
║  [1] Configurar Rede                           ║
║  [2] Configurar Contatos WhatsApp              ║
║  [3] Configurar API/Webhook                    ║
║  [4] Configurar Heartbeat                      ║
║  [5] Ver Configuração Atual                    ║
║  [6] Salvar na EEPROM                          ║
║  [7] Carregar da EEPROM                        ║
║  [8] Reset para Padrões                        ║
║  [9] Listar Contatos                   ← NOVO  ║
║  [R] Reset de Fábrica (Apagar EEPROM)  ← NOVO  ║
║  [0] Sair                                      ║
║                                                ║
╚════════════════════════════════════════════════╝
```

---

## 🧪 Testes Realizados

### Teste 1: Listar Contatos
```bash
Opção: 9
Resultado: ✅ Exibiu 2 contatos formatados corretamente
- (87) 99113-0207 - Carlos Bruno
- (87) 99113-0207 - Bruno Silva
```

### Teste 2: Reset de Fábrica
```bash
Opção: R
Confirmação: SIM
Resultado: ✅ EEPROM apagada completamente
- 539 bytes escritos com 0xFF
- Configuração padrão aplicada
- Variável configLoaded = false
```

### Teste 3: Verificação Pós-Reset
```bash
Opção: 9 (após reset)
Resultado: ✅ Mensagem de lista vazia exibida
- "Nenhum contato cadastrado ainda."
- Instruções para adicionar contatos
```

---

## 🔧 Detalhes Técnicos

### Formatação de Telefone
```cpp
sprintf(phoneFormatted, "(%c%c) %c%c%c%c%c-%c%c%c%c",
    phone[0], phone[1],      // DDD
    phone[2], phone[3],      // Primeira parte
    phone[4], phone[5],
    phone[6], phone[7],      // Segunda parte
    phone[8], phone[9],
    phone[10]);              // Última parte
```

### Reset de EEPROM
```cpp
for (int i = EEPROM_START_ADDR;
     i < EEPROM_START_ADDR + sizeof(SentinelaConfig);
     i++) {
    EEPROM.write(i, 0xFF);
}
```

---

## 📝 Diferenças Entre Opções

| Opção | Nome | O que faz | Salva na EEPROM? |
|-------|------|-----------|------------------|
| **[5]** | Ver Configuração Atual | Exibe TODAS as configs (rede, contatos, API, HB) | ❌ Não |
| **[8]** | Reset para Padrões | Aplica valores padrão NA MEMÓRIA | ❌ Não |
| **[9]** | Listar Contatos | Exibe APENAS os contatos formatados | ❌ Não |
| **[R]** | Reset de Fábrica | Apaga EEPROM + aplica padrões | ✅ Sim (apaga) |

---

## 🚀 Próximos Passos Sugeridos

### Interface Web (Prioridade Alta)
- [ ] Endpoint GET `/api/contacts` - retornar JSON dos contatos
- [ ] Endpoint POST `/api/contacts` - adicionar contato via HTTP
- [ ] Endpoint DELETE `/api/contacts/:id` - remover contato
- [ ] Endpoint POST `/api/factory-reset` - reset via web

### Display LCD (Prioridade Média)
- [ ] Tela dedicada para mostrar contatos no display ST7920
- [ ] Navegação por botões (se houver hardware)
- [ ] Indicador visual de quantos contatos cadastrados

### Melhorias Futuras
- [ ] Exportar configuração para JSON via Serial
- [ ] Importar configuração de JSON via Serial
- [ ] Backup/restore de configuração
- [ ] Log de alterações em SD Card

---

## ✅ Conclusão

Ambas as funcionalidades foram implementadas e testadas com sucesso:

1. ✅ **Listar Contatos:** Formatação limpa e profissional
2. ✅ **Reset de Fábrica:** Seguro com confirmação obrigatória
3. ✅ **Integração:** Funciona perfeitamente com EEPROM existente
4. ✅ **Memória:** Uso otimizado (apenas 10% da flash)

**Status:** Pronto para próxima fase (Servidor HTTP + Display)

---

## ✅ Versão 1.2 - Interface Web Completa e Dados da Empresa

**Data:** 22 de novembro de 2025

### 1. Dados da Empresa (CPF/CNPJ e Nome/Razão Social)

Implementação completa de campos para identificação da empresa no sistema.

**Estrutura de Dados:**
```cpp
struct SentinelaConfig {
    // ... campos existentes ...
    char empresaCpfCnpj[19];        // CPF ou CNPJ (18 + null)
    char empresaNome[101];         // Nome ou Razão Social (100 + null)
    // ...
};
```

**Recursos Implementados:**
- ✅ Campos adicionados na estrutura `SentinelaConfig`
- ✅ Interface Serial: Opção `[E]` no menu para configurar empresa
- ✅ Interface Web: Seção dedicada "🏢 Dados da Empresa" no formulário HTML
- ✅ Processamento POST: Campos processados e salvos na EEPROM
- ✅ Visualização: Exibição no `printCurrentConfig()` via Serial
- ✅ Validação: Campos opcionais, podem ficar vazios

**Função Serial:**
```cpp
void configureEmpresa() {
    // Solicita CPF/CNPJ
    // Solicita Nome/Razão Social
    // Atualiza config.empresaCpfCnpj e config.empresaNome
}
```

**Interface Web:**
- Formulário HTML com dois campos:
  - CPF ou CNPJ (máx. 18 caracteres)
  - Nome ou Razão Social (máx. 100 caracteres)
- Campos pré-preenchidos ao carregar página
- Validação de tamanho máximo

**Uso Futuro:**
Os dados da empresa serão enviados para o webhook nas notificações WhatsApp, permitindo identificar a origem dos alertas.

---

### 2. Correção do Bug do Fuso Horário

**Problema Identificado:**
- Fuso horário carregando com valor inválido (89) da EEPROM
- Causa: Dados não inicializados ou corrompidos na memória

**Solução Implementada:**

1. **Validação na Carga da EEPROM:**
```cpp
bool loadConfigFromEEPROM() {
    // ... validações existentes ...
    
    // Validar e corrigir timezone (corrigir bug do valor 89)
    if (config.timezoneOffset < -12 || config.timezoneOffset > 14) {
        Serial.println(F("[AVISO] Timezone inválido detectado, corrigindo para padrão (UTC-3)"));
        config.timezoneOffset = -3;
    }
    
    return true;
}
```

2. **Select HTML com Fusos do Brasil:**
Substituído input numérico por select com opções pré-definidas:
- Fernando de Noronha (UTC-2)
- Brasília - Horário de Brasília (UTC-3) - Padrão
- Manaus - Amazonas (UTC-4)
- Rio Branco - Acre (UTC-5)

3. **Validação no POST:**
```cpp
if (key == "timezone") {
    int tz = value.toInt();
    // Validar apenas fusos do Brasil
    if (tz == -2 || tz == -3 || tz == -4 || tz == -5) {
        config.timezoneOffset = tz;
        configChanged = true;
    }
}
```

4. **Atualização da Função Serial:**
Função `configureTimezone()` agora usa menu com opções numeradas (1-4) em vez de solicitar offset numérico.

**Benefícios:**
- ✅ Elimina valores inválidos
- ✅ Interface mais amigável (sem necessidade de conhecer offsets)
- ✅ Validação automática de dados corrompidos
- ✅ Focado no mercado brasileiro

---

### 3. Carregamento Automático da EEPROM na Interface Web

**Implementação:**
Ao acessar a página `/config`, o sistema automaticamente carrega os dados da EEPROM antes de exibir o formulário.

**Código:**
```cpp
void sendConfigPage(EthernetClient& client) {
    // Sempre tentar carregar dados da EEPROM antes de exibir a página
    bool loaded = loadConfigFromEEPROM();
    if (loaded) {
        configLoaded = true;
        configChanged = false;
        Serial.println(F("[WEB] Dados carregados da EEPROM para exibição"));
    } else {
        Serial.println(F("[WEB] EEPROM não disponível, usando valores atuais"));
    }
    
    // ... renderiza HTML com valores de config ...
}
```

**Recursos:**
- ✅ Campos HTML pré-preenchidos com valores da EEPROM
- ✅ Status visual indicando origem dos dados
- ✅ Botão "Recarregar da EEPROM" para atualizar manualmente
- ✅ Aviso quando há alterações não salvas

**Indicadores Visuais:**
- **Verde:** "✓ Configuração carregada da EEPROM"
- **Amarelo:** "⚠ Usando configuração padrão (EEPROM não configurada)"
- **Laranja:** "⚠️ Há alterações não salvas"

---

### 4. Melhorias na Interface Web

#### 4.1. Processamento POST Completo

**Implementação:**
Todos os campos do formulário são processados corretamente via POST:

```cpp
void processConfigPost(EthernetClient& client, String& request) {
    // Ler Content-Length
    // Ler body do POST
    // Parsear dados form-urlencoded
    // Processar cada campo:
    //   - network_mode, ip, gateway, subnet, dns
    //   - contact_phone_0 a contact_phone_4
    //   - contact_name_0 a contact_name_4
    //   - webhook_url, api_key
    //   - heartbeat, timezone
    //   - empresa_cpfcnpj, empresa_nome
    // Executar ação (save/load/reset)
    // Enviar resposta
}
```

**Ações Disponíveis:**
- `save`: Salva configuração na EEPROM
- `load`: Recarrega da EEPROM (descarta mudanças não salvas)
- `reset`: Aplica valores padrão (não salva automaticamente)

#### 4.2. Seções Organizadas

A página de configurações está dividida em seções:
1. 🌐 Configuração de Rede
2. 📱 Contatos WhatsApp
3. 🏢 Dados da Empresa (NOVO)
4. 🔗 API/Webhook
5. 💓 Heartbeat
6. 🕐 Fuso Horário

#### 4.3. JavaScript para UX

```javascript
// Mostrar/ocultar campos de IP estático baseado no modo de rede
document.querySelector('[name=network_mode]').addEventListener('change', function() {
    document.getElementById('static_ip').style.display = 
        this.value === 'static' ? 'block' : 'none';
});
```

---

### 5. Remoção de Placeholder de Telefone

**Alteração:**
- **Antes:** `placeholder='87991130207'` (número pessoal)
- **Depois:** `placeholder='11987654321'` (exemplo genérico)

**Motivo:**
Remover informações pessoais do código fonte.

---

## 📊 Estatísticas Atualizadas (v1.2)

### Uso de Memória
- **Flash:** 75,608 bytes (29%) - aumento de ~48KB
- **RAM:** 3,271 bytes (39%) - aumento de ~2KB
- **EEPROM:** ~560 bytes (estrutura expandida)

### Estrutura SentinelaConfig
```cpp
struct SentinelaConfig {
    char magic[5];                  // 5 bytes
    uint16_t version;               // 2 bytes
    NetworkConfig network;          // 17 bytes
    Contact contacts[MAX_CONTACTS]; // 315 bytes (5 x 63)
    char webhookUrl[129];           // 129 bytes
    char apiKey[65];                // 65 bytes
    unsigned long heartbeatInterval;// 4 bytes
    int8_t timezoneOffset;          // 1 byte
    char empresaCpfCnpj[19];        // 19 bytes ← NOVO
    char empresaNome[101];          // 101 bytes ← NOVO
    uint16_t crc;                   // 2 bytes
    // Total: ~560 bytes
};
```

---

## 🧪 Testes Realizados (v1.2)

### Teste 1: Carregamento Automático da EEPROM
```bash
Ação: Acessar http://10.10.10.17/config
Resultado: ✅ Campos pré-preenchidos com dados da EEPROM
- IP, Gateway, Subnet, DNS corretos
- Contatos exibidos
- Webhook URL e API Key preenchidos
- Heartbeat e Timezone corretos
```

### Teste 2: Configuração de Empresa
```bash
Ação: Preencher CPF/CNPJ e Nome via Web
Resultado: ✅ Dados salvos corretamente
- Campo empresaCpfCnpj: "12345678901"
- Campo empresaNome: "Clinica de Radiologia"
- Exibição no printCurrentConfig() funcionando
```

### Teste 3: Correção de Timezone
```bash
Ação: Carregar EEPROM com timezone = 89 (inválido)
Resultado: ✅ Valor corrigido automaticamente para -3
- Aviso no Serial: "[AVISO] Timezone inválido detectado"
- Valor corrigido para UTC-3 (Brasília)
```

### Teste 4: Select de Fuso Horário
```bash
Ação: Selecionar "Manaus - Amazonas (UTC-4)" no HTML
Resultado: ✅ Valor -4 salvo corretamente
- Select exibe opção selecionada
- POST processa valor corretamente
- Validação aceita apenas -2, -3, -4, -5
```

---

## 🔧 Detalhes Técnicos (v1.2)

### Processamento de Formulário HTML

**Decodificação URL Encoding:**
```cpp
value.replace("+", " ");
value.replace("%3A", ":");
value.replace("%2F", "/");
value.replace("%3F", "?");
value.replace("%3D", "=");
value.replace("%26", "&");
```

**Parse de Campos:**
```cpp
// Processar cada par key=value
int ampPos = body.indexOf('&', pos);
String pair = (ampPos > 0) ? body.substring(pos, ampPos) : body.substring(pos);
int eqPos = pair.indexOf('=');
String key = pair.substring(0, eqPos);
String value = pair.substring(eqPos + 1);
```

### Validação de Timezone

**Validação na Carga:**
```cpp
if (config.timezoneOffset < -12 || config.timezoneOffset > 14) {
    config.timezoneOffset = -3; // Corrigir para padrão
}
```

**Validação no POST:**
```cpp
if (tz == -2 || tz == -3 || tz == -4 || tz == -5) {
    config.timezoneOffset = tz;
}
```

---

## 📝 Menu Atualizado (v1.2)

```
╔════════════════════════════════════════════════╗
║     SENTINELA - Configuração v1.2              ║
╠════════════════════════════════════════════════╣
║                                                ║
║  [1] Configurar Rede                           ║
║  [2] Configurar Contatos WhatsApp              ║
║  [3] Configurar API/Webhook                    ║
║  [4] Configurar Heartbeat                     ║
║  [E] Configurar Dados da Empresa      ← NOVO   ║
║  [T] Configurar Fuso Horário                   ║
║  [5] Ver Configuração Atual                    ║
║  [6] Salvar na EEPROM                          ║
║  [7] Carregar da EEPROM                        ║
║  [8] Reset para Padrões                        ║
║  [9] Listar Contatos                           ║
║  [R] Reset de Fábrica (Apagar EEPROM)          ║
║  [0] Sair                                      ║
║                                                ║
╚════════════════════════════════════════════════╝
```

---

## 🚀 Próximos Passos Sugeridos

### Interface Web (Prioridade Alta)
- [x] Página de configurações completa
- [x] Carregamento automático da EEPROM
- [x] Processamento POST de todos os campos
- [ ] Endpoint GET `/api/contacts` - retornar JSON dos contatos
- [ ] Endpoint POST `/api/contacts` - adicionar contato via HTTP
- [ ] Endpoint DELETE `/api/contacts/:id` - remover contato
- [ ] Endpoint POST `/api/factory-reset` - reset via web
- [ ] Endpoint GET `/api/empresa` - retornar dados da empresa

### Integração WhatsApp (Prioridade Alta)
- [ ] Enviar dados da empresa no payload do webhook
- [ ] Formatar mensagens com nome da empresa
- [ ] Incluir CPF/CNPJ nas notificações (opcional)

### Display LCD (Prioridade Média)
- [ ] Exibir dados da empresa no display ST7920
- [ ] Tela dedicada para mostrar informações da empresa
- [ ] Indicador visual de configuração carregada

---

## ✅ Conclusão (v1.2)

Todas as funcionalidades foram implementadas e testadas com sucesso:

1. ✅ **Dados da Empresa:** CPF/CNPJ e Nome/Razão Social
2. ✅ **Bug do Timezone:** Corrigido com validação automática
3. ✅ **Carregamento Automático:** EEPROM carregada ao acessar página web
4. ✅ **Select de Fusos:** Interface amigável com fusos do Brasil
5. ✅ **Interface Web Completa:** Todos os campos processados via POST
6. ✅ **Validações:** Timezone e campos validados corretamente

**Status:** Interface web funcional e completa. Pronto para integração com WhatsApp.

---

**Desenvolvedor:** cbruno
**Assistente:** Claude (Anthropic)
**Arquivo Principal:** [config_manager.ino](config_manager/config_manager.ino)
