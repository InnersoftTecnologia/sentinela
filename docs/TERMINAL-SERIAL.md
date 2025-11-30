# Terminal Serial - Guia de Uso

## Visão Geral

O `sentinela_terminal.py` é um terminal serial interativo que permite configurar o Arduino Sentinela sem precisar usar a IDE do Arduino. Ele oferece uma interface amigável com cores, comandos especiais e leitura contínua das respostas do Arduino.

## Instalação

### Dependências

```bash
# Instalar pyserial (se ainda não tiver)
pip3 install pyserial
# ou
sudo apt-get install python3-serial
```

### Tornar Executável

```bash
chmod +x sentinela_terminal.py
```

## Uso

### Modo Básico

```bash
# Usar porta padrão (/dev/ttyACM0) e baudrate padrão (9600)
python3 sentinela_terminal.py

# Especificar porta
python3 sentinela_terminal.py /dev/ttyACM0

# Especificar porta e baudrate
python3 sentinela_terminal.py /dev/ttyACM0 9600
```

### Modo Interativo

Ao executar, o terminal irá:

1. **Listar portas disponíveis** (se não especificar porta)
2. **Conectar ao Arduino** automaticamente
3. **Aguardar inicialização** (2 segundos)
4. **Mostrar prompt** para comandos

```
sentinela> 
```

## Comandos do Arduino

Os comandos são os mesmos do menu Serial do Arduino:

| Comando | Descrição |
|---------|-----------|
| `1` | Configurar Rede (DHCP ou IP Estático) |
| `2` | Configurar Contatos WhatsApp |
| `3` | Configurar API/Webhook |
| `4` | Configurar Heartbeat |
| `5` | Ver Configuração Atual |
| `6` | Salvar na EEPROM |
| `7` | Carregar da EEPROM |
| `8` | Reset para Padrões |
| `9` | Listar Contatos |
| `R` | Reset de Fábrica (Apagar EEPROM) |
| `0` | Sair |

## Comandos Especiais do Terminal

| Comando | Descrição |
|---------|-----------|
| `help`, `h`, `?` | Mostrar menu de ajuda do terminal |
| `menu`, `m` | **Solicitar menu do Arduino** (força exibição) |
| `clear`, `cls` | Limpar tela |
| `status` | Mostrar status da conexão |
| `reconnect` | Reconectar ao Arduino |
| `quit`, `exit`, `0` | Sair do terminal |

**Nota:** O menu do Arduino é exibido automaticamente ao conectar. Use `menu` ou `m` para solicitar novamente.

## Exemplo de Uso

```bash
$ python3 sentinela_terminal.py

Conectando em /dev/ttyACM0 @ 9600 baud...
Aguardando inicialização do Arduino...
✓ Conectado com sucesso!

Terminal Serial Ativo!
Digite 'help' para ver os comandos disponíveis

sentinela> menu
Solicitando menu do Arduino...

╔════════════════════════════════════════════════╗
║     SENTINELA - Configuração v1.0             ║
╠════════════════════════════════════════════════╣
║                                                ║
║  [1] Configurar Rede                          ║
║  [2] Configurar Contatos WhatsApp             ║
...

sentinela> help

============================================================
  SENTINELA - Terminal de Configuração
============================================================
Comandos do Arduino:
  [1] Configurar Rede
  [2] Configurar Contatos WhatsApp
  [3] Configurar API/Webhook
  [4] Configurar Heartbeat
  [5] Ver Configuração Atual
  [6] Salvar na EEPROM
  [7] Carregar da EEPROM
  [8] Reset para Padrões
  [9] Listar Contatos
  [R] Reset de Fábrica (Apagar EEPROM)
  [0] Sair

sentinela> 5
[INFO] Exibindo configuração atual...
╔════════════════════════════════════════════════╗
║     SENTINELA - Configuração v1.0              ║
╠════════════════════════════════════════════════╣
...

sentinela> 2
╔════════════════════════════════════════════════╗
║     CONFIGURAR CONTATOS WHATSAPP               ║
╠════════════════════════════════════════════════╣
...

sentinela> quit
Saindo...
Desconectado.
```

## Recursos

### Cores e Formatação

O terminal usa cores ANSI para facilitar a leitura:

- **Verde** (`[OK]`) - Sucesso
- **Vermelho** (`[ERRO]`) - Erros
- **Amarelo** (`[AVISO]`) - Avisos
- **Ciano** (`[INFO]`) - Informações
- **Azul** - Boxes ASCII do menu

### Leitura Contínua

O terminal lê continuamente as respostas do Arduino em uma thread separada, então você pode ver as mensagens em tempo real enquanto digita comandos.

### Tratamento de Erros

- **Porta não encontrada**: Lista portas disponíveis
- **Conexão perdida**: Permite reconectar com `reconnect`
- **Timeout**: Aguarda resposta do Arduino automaticamente

## Troubleshooting

### Erro: "Permission denied" na porta serial

```bash
# Adicionar usuário ao grupo dialout
sudo usermod -a -G dialout $USER
# Fazer logout e login novamente
```

### Erro: "No module named 'serial'"

```bash
# Instalar pyserial
pip3 install pyserial
# ou
sudo apt-get install python3-serial
```

### Arduino não responde

1. Verifique se o Arduino está conectado: `ls /dev/ttyACM*`
2. Verifique se outra aplicação está usando a porta
3. Tente reconectar: `reconnect`
4. Verifique o baudrate (deve ser 9600)

### Mensagens não aparecem

- Aguarde alguns segundos após conectar (Arduino precisa inicializar)
- Use `status` para verificar conexão
- Tente `reconnect` se necessário

## Diferenças do Serial Monitor da IDE

| Recurso | IDE Serial Monitor | sentinela_terminal.py |
|---------|-------------------|----------------------|
| Interface | Básica | Colorida e formatada |
| Comandos especiais | Não | Sim (help, clear, etc) |
| Lista portas | Manual | Automática |
| Leitura contínua | Sim | Sim (thread separada) |
| Histórico | Não | Não (pode adicionar) |
| Autocompletar | Não | Não (pode adicionar) |

## Próximas Melhorias Sugeridas

- [ ] Histórico de comandos (setas ↑↓)
- [ ] Autocompletar comandos (Tab)
- [ ] Log de sessão para arquivo
- [ ] Modo script (executar comandos de arquivo)
- [ ] Exportar configuração para JSON
- [ ] Importar configuração de JSON

---

**Desenvolvedor:** cbruno  
**Data:** 22 de novembro de 2025  
**Versão:** 1.0

