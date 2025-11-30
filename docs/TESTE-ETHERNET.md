# Guia de Teste - Ethernet + Display

## Pré-requisitos

1. Arduino Mega 2560 com Ethernet Shield W5500 conectado
2. Display ST7920 conectado (pinos 4, 5, 6)
3. Cabo Ethernet disponível
4. Notebook com porta Ethernet livre

## Passo a Passo Completo

### 1. Configurar o Roteador no Notebook

Abra um terminal e execute:

```bash
cd ~/Arduino/projetos/sentinela
sudo ./setup-router.sh start
```

Você deve ver algo como:

```
================================================
   SENTINELA - Configuração de Roteamento
================================================

[1/6] Configurando IP estático na interface enp1s0...
      ✓ IP 10.10.10.1 configurado em enp1s0
[2/6] Habilitando IP forwarding...
      ✓ IP forwarding habilitado
[3/6] Configurando iptables NAT...
      ✓ Regras iptables configuradas
[4/6] Configurando servidor DHCP (dnsmasq)...
      ✓ Configuração dnsmasq criada
[5/6] Iniciando servidor DHCP...
      ✓ Servidor DHCP iniciado

[SUCESSO] Roteamento configurado com sucesso!
```

### 2. Compilar e Fazer Upload do Sketch

Em outro terminal:

```bash
cd ~/Arduino/projetos/sentinela

# Compilar
arduino-cli compile --fqbn arduino:avr:mega test_ethernet

# Upload
arduino-cli upload -p /dev/ttyACM0 --fqbn arduino:avr:mega test_ethernet
```

### 3. Conectar o Cabo Ethernet

1. Conecte um cabo Ethernet entre o notebook e o Arduino
2. Aguarde alguns segundos
3. Observe o LED da placa Ethernet (deve acender)

### 4. Monitorar o Arduino via Serial

```bash
# Opção 1: arduino-cli
arduino-cli monitor -p /dev/ttyACM0 -c baudrate=9600

# Opção 2: cat (por 30 segundos)
timeout 30 cat /dev/ttyACM0
```

### 5. Monitorar o DHCP (opcional)

Em outro terminal:

```bash
tail -f /tmp/sentinela-dnsmasq.log
```

Você verá algo como:

```
dnsmasq-dhcp[12345]: DHCPDISCOVER(enp1s0) de:ad:be:ef:fe:ed
dnsmasq-dhcp[12345]: DHCPOFFER(enp1s0) 10.10.10.10 de:ad:be:ef:fe:ed
dnsmasq-dhcp[12345]: DHCPREQUEST(enp1s0) 10.10.10.10 de:ad:be:ef:fe:ed
dnsmasq-dhcp[12345]: DHCPACK(enp1s0) 10.10.10.10 de:ad:be:ef:fe:ed
```

## O Que Esperar

### No Display ST7920

Você deve ver uma tela com:

```
┌──────────────────────────┐
│      SENTINELA          │
├──────────────────────────┤
│ IP:  10.10.10.10        │
│ GW:  10.10.10.1         │
│ SN:  255.255.255.0      │
│ DNS: 8.8.8.8            │
│ Uptime: 00h05m23s       │
│                      ●  │ <- Indicador de conexão
└──────────────────────────┘
```

### No Monitor Serial

```
================================================
  SENTINELA - Teste de Ethernet + Display
================================================

[INFO] Aguardando 3 segundos...
[INIT] Inicializando Ethernet Shield W5500...
[INFO] MAC Address: de:ad:be:ef:fe:ed
[DHCP] Tentando obter IP via DHCP...
[INFO] Aguarde até 60 segundos...
[OK] IP obtido via DHCP!

Informações de Rede:
  IP Local:  10.10.10.10
  Gateway:   10.10.10.1
  Subnet:    255.255.255.0
  DNS:       8.8.8.8

================================================
Iniciando loop de monitoramento...
================================================

[STATUS] Uptime: 10s | IP: 10.10.10.10
[STATUS] Uptime: 12s | IP: 10.10.10.10
...
```

## Troubleshooting

### Problema: "DHCP FALHOU" no display

**Causas possíveis:**
1. Cabo Ethernet não conectado
2. Script de roteamento não foi executado
3. dnsmasq não está rodando

**Solução:**
```bash
# Verificar status
sudo ./setup-router.sh status

# Reiniciar roteamento
sudo ./setup-router.sh restart

# Verificar conexão física
ip link show enp1s0  # Deve mostrar "LOWER_UP" se cabo conectado
```

### Problema: Arduino não aparece no log DHCP

**Solução:**
```bash
# Resetar Arduino (botão físico)
# Aguardar 30 segundos
# Verificar log novamente
tail -f /tmp/sentinela-dnsmasq.log
```

### Problema: Display mostra "SEM REDE"

**Solução:**
1. Verificar alimentação do Ethernet Shield
2. Verificar pino CS do W5500 (deve ser 53 ou 10)
3. Testar com IP estático (modificar sketch)

## Teste de Conectividade

Após o Arduino pegar IP, você pode:

### 1. Ping do notebook para o Arduino

```bash
ping 10.10.10.10
```

### 2. Verificar se Arduino tem acesso à internet

O Arduino vai tentar fazer requisições futuras para APIs externas (WAHA).

## Próximos Passos

✅ Display funcionando
✅ Ethernet configurada
✅ DHCP funcionando
✅ Arduino com IP na rede

**Agora você pode:**

1. **Testar sensores de energia** (pinos 2 e 3)
2. **Implementar servidor HTTP** (interface web)
3. **Integrar API WAHA** (notificações WhatsApp)
4. **Testar voltímetro de bateria** (pino A0)

## Desligar o Roteamento

Quando terminar os testes:

```bash
sudo ./setup-router.sh stop
```

---

**Última atualização:** 22 de novembro de 2025
**Projeto:** Sentinela - Sistema de Monitoramento de Energia
