# Guia de Configuração do Roteador para Arduino

## Passo a Passo

### 1. Iniciar o Roteamento

Abra um terminal e execute:

```bash
cd ~/Arduino/projetos/sentinela
sudo ./setup-router.sh start
```

Isso irá:
- Configurar a interface Ethernet (enp1s0) com IP 10.10.10.1
- Habilitar o roteamento entre WiFi e Ethernet
- Iniciar servidor DHCP para o Arduino
- Configurar NAT (iptables)

### 2. Conectar o Arduino

Conecte o cabo Ethernet do Arduino na porta RJ45 do notebook.

### 3. Verificar Status

```bash
sudo ./setup-router.sh status
```

### 4. Monitorar DHCP (opcional)

Para ver quando o Arduino pegar um IP:

```bash
tail -f /tmp/sentinela-dnsmasq.log
```

### 5. Parar o Roteamento

Quando terminar os testes:

```bash
sudo ./setup-router.sh stop
```

## Configurações de Rede

- **Gateway:** 10.10.10.1
- **Rede:** 10.10.10.0/24
- **DHCP Range:** 10.10.10.10 - 10.10.10.50
- **DNS:** 8.8.8.8, 8.8.4.4

## Troubleshooting

### Arduino não pega IP

1. Verifique se o cabo Ethernet está conectado
2. Verifique se o LED da placa Ethernet acendeu
3. Aguarde até 30 segundos (tempo de boot + DHCP)
4. Verifique o log: `tail -f /tmp/sentinela-dnsmasq.log`

### Erro "dnsmasq not found"

O script instala automaticamente. Se falhar:

```bash
sudo apt-get update
sudo apt-get install dnsmasq
```

## Próximos Passos

Após o Arduino conectar:
1. O sketch vai exibir o IP recebido no display
2. Você poderá acessar a interface web do Arduino
3. Testar envio de notificações WhatsApp via WAHA
