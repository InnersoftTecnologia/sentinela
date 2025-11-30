#!/bin/bash

###############################################################################
# Script de Roteamento - Projeto Sentinela
# Transforma o notebook em roteador para o Arduino acessar a internet
#
# Autor: cbruno
# Data: 22 de novembro de 2025
#
# Uso: sudo ./setup-router.sh start|stop|status
###############################################################################

# Cores para output
RED='\033[0;31m'
GREEN='\033[0;32m'
YELLOW='\033[1;33m'
BLUE='\033[0;34m'
NC='\033[0m' # No Color

# Configurações
IFACE_WAN="wlo1"        # Interface WiFi (Internet)
IFACE_LAN="enp1s0"      # Interface Ethernet (Arduino)
LAN_NETWORK="10.10.10.0/24"
LAN_IP="10.10.10.1"
DHCP_RANGE_START="10.10.10.10"
DHCP_RANGE_END="10.10.10.50"

# Arquivo de configuração do dnsmasq
DNSMASQ_CONF="/tmp/sentinela-dnsmasq.conf"

###############################################################################
# Funções
###############################################################################

print_header() {
    echo -e "${BLUE}================================================${NC}"
    echo -e "${BLUE}   SENTINELA - Configuração de Roteamento${NC}"
    echo -e "${BLUE}================================================${NC}"
    echo ""
}

check_root() {
    if [ "$EUID" -ne 0 ]; then
        echo -e "${RED}[ERRO]${NC} Este script precisa ser executado como root (sudo)"
        exit 1
    fi
}

check_dependencies() {
    echo -e "${YELLOW}[INFO]${NC} Verificando dependências..."

    if ! command -v dnsmasq &> /dev/null; then
        echo -e "${YELLOW}[AVISO]${NC} dnsmasq não encontrado. Instalando..."
        apt-get update -qq
        apt-get install -y dnsmasq
    fi

    echo -e "${GREEN}[OK]${NC} Dependências verificadas"
}

start_router() {
    print_header
    check_root
    check_dependencies

    echo ""
    echo -e "${YELLOW}[INFO]${NC} Configurando roteamento..."
    echo ""

    # 1. Configurar IP estático na interface LAN
    echo -e "${YELLOW}[1/6]${NC} Configurando IP estático na interface ${IFACE_LAN}..."
    ip addr flush dev ${IFACE_LAN}
    ip addr add ${LAN_IP}/24 dev ${IFACE_LAN}
    ip link set ${IFACE_LAN} up
    echo -e "${GREEN}      ✓${NC} IP ${LAN_IP} configurado em ${IFACE_LAN}"

    # 2. Habilitar IP forwarding
    echo -e "${YELLOW}[2/6]${NC} Habilitando IP forwarding..."
    echo 1 > /proc/sys/net/ipv4/ip_forward
    sysctl -w net.ipv4.ip_forward=1 > /dev/null 2>&1
    echo -e "${GREEN}      ✓${NC} IP forwarding habilitado"

    # 3. Configurar iptables NAT
    echo -e "${YELLOW}[3/6]${NC} Configurando iptables NAT..."

    # Limpar regras antigas
    iptables -t nat -F
    iptables -t nat -X
    iptables -F FORWARD

    # NAT masquerade (compartilhamento de internet)
    iptables -t nat -A POSTROUTING -o ${IFACE_WAN} -j MASQUERADE

    # Aceitar tráfego da LAN para WAN
    iptables -A FORWARD -i ${IFACE_LAN} -o ${IFACE_WAN} -j ACCEPT

    # Aceitar tráfego de retorno
    iptables -A FORWARD -i ${IFACE_WAN} -o ${IFACE_LAN} -m state --state RELATED,ESTABLISHED -j ACCEPT

    echo -e "${GREEN}      ✓${NC} Regras iptables configuradas"

    # 4. Criar configuração do dnsmasq
    echo -e "${YELLOW}[4/6]${NC} Configurando servidor DHCP (dnsmasq)..."

    cat > ${DNSMASQ_CONF} << EOF
# Configuração dnsmasq - Projeto Sentinela
# Gerado automaticamente em $(date)

# Interface de escuta
interface=${IFACE_LAN}

# Não escutar em outras interfaces
bind-interfaces

# Range DHCP
dhcp-range=${DHCP_RANGE_START},${DHCP_RANGE_END},12h

# Gateway padrão (este servidor)
dhcp-option=3,${LAN_IP}

# DNS servers (Google DNS)
dhcp-option=6,8.8.8.8,8.8.4.4

# Domínio local
domain=sentinela.local

# Reserva DHCP para o Arduino (opcional)
# dhcp-host=DE:AD:BE:EF:FE:EE,10.10.10.100,arduino,infinite

# Log queries (útil para debug)
log-queries
log-dhcp

# Arquivo de log (usar /var/log se /tmp não funcionar)
# log-facility=/tmp/sentinela-dnsmasq.log
EOF

    echo -e "${GREEN}      ✓${NC} Configuração dnsmasq criada em ${DNSMASQ_CONF}"

    # 5. Parar dnsmasq se estiver rodando
    echo -e "${YELLOW}[5/6]${NC} Iniciando servidor DHCP..."
    pkill dnsmasq 2>/dev/null
    sleep 1

    # Criar arquivo de log com permissões corretas (como root)
    touch /tmp/sentinela-dnsmasq.log
    chmod 644 /tmp/sentinela-dnsmasq.log

    # 6. Iniciar dnsmasq
    dnsmasq -C ${DNSMASQ_CONF}

    if [ $? -eq 0 ]; then
        echo -e "${GREEN}      ✓${NC} Servidor DHCP iniciado"
    else
        echo -e "${RED}      ✗${NC} Falha ao iniciar servidor DHCP"
        exit 1
    fi

    # Resumo
    echo ""
    echo -e "${GREEN}[SUCESSO]${NC} Roteamento configurado com sucesso!"
    echo ""
    echo -e "${BLUE}╔════════════════════════════════════════════════╗${NC}"
    echo -e "${BLUE}║          INFORMAÇÕES DE REDE                   ║${NC}"
    echo -e "${BLUE}╠════════════════════════════════════════════════╣${NC}"
    echo -e "${BLUE}║${NC} Interface WAN:  ${IFACE_WAN} (WiFi)                  ${BLUE} ║${NC}"
    echo -e "${BLUE}║${NC} Interface LAN:  ${IFACE_LAN} (Arduino)             ${BLUE}║${NC}"
    echo -e "${BLUE}║${NC} Gateway IP:     ${LAN_IP}                       ${BLUE}║${NC}"
    echo -e "${BLUE}║${NC} Rede LAN:       ${LAN_NETWORK}                  ${BLUE}║${NC}"
    echo -e "${BLUE}║${NC} DHCP Range:     ${DHCP_RANGE_START} - ${DHCP_RANGE_END}   ${BLUE}║${NC}"
    echo -e "${BLUE}╚════════════════════════════════════════════════╝${NC}"
    echo ""
    echo -e "${YELLOW}[INFO]${NC} Conecte o Arduino na porta Ethernet agora!"
    echo -e "${YELLOW}[INFO]${NC} O Arduino deve receber um IP automaticamente via DHCP"
    echo ""
    echo -e "${YELLOW}[DICA]${NC} Para monitorar o DHCP: tail -f /tmp/sentinela-dnsmasq.log"
    echo ""
}

stop_router() {
    print_header
    check_root

    echo -e "${YELLOW}[INFO]${NC} Parando roteamento..."
    echo ""

    # Parar dnsmasq
    echo -e "${YELLOW}[1/4]${NC} Parando servidor DHCP..."
    pkill dnsmasq 2>/dev/null
    echo -e "${GREEN}      ✓${NC} Servidor DHCP parado"

    # Limpar regras iptables
    echo -e "${YELLOW}[2/4]${NC} Limpando regras iptables..."
    iptables -t nat -F
    iptables -t nat -X
    iptables -F FORWARD
    echo -e "${GREEN}      ✓${NC} Regras iptables limpas"

    # Desabilitar IP forwarding
    echo -e "${YELLOW}[3/4]${NC} Desabilitando IP forwarding..."
    echo 0 > /proc/sys/net/ipv4/ip_forward
    sysctl -w net.ipv4.ip_forward=0 > /dev/null 2>&1
    echo -e "${GREEN}      ✓${NC} IP forwarding desabilitado"

    # Remover IP da interface LAN
    echo -e "${YELLOW}[4/4]${NC} Removendo configuração de IP da interface ${IFACE_LAN}..."
    ip addr flush dev ${IFACE_LAN}
    echo -e "${GREEN}      ✓${NC} Interface ${IFACE_LAN} resetada"

    echo ""
    echo -e "${GREEN}[SUCESSO]${NC} Roteamento desativado!"
    echo ""
}

show_status() {
    print_header

    echo -e "${BLUE}Status do Sistema:${NC}"
    echo ""

    # IP Forwarding
    if [ $(cat /proc/sys/net/ipv4/ip_forward) -eq 1 ]; then
        echo -e "  IP Forwarding:    ${GREEN}✓ ATIVO${NC}"
    else
        echo -e "  IP Forwarding:    ${RED}✗ INATIVO${NC}"
    fi

    # dnsmasq
    if pgrep dnsmasq > /dev/null; then
        echo -e "  Servidor DHCP:    ${GREEN}✓ RODANDO${NC}"
    else
        echo -e "  Servidor DHCP:    ${RED}✗ PARADO${NC}"
    fi

    # Interface LAN
    if ip addr show ${IFACE_LAN} | grep -q ${LAN_IP}; then
        echo -e "  Interface LAN:    ${GREEN}✓ CONFIGURADA (${LAN_IP})${NC}"
    else
        echo -e "  Interface LAN:    ${RED}✗ NÃO CONFIGURADA${NC}"
    fi

    echo ""
    echo -e "${BLUE}Regras iptables NAT:${NC}"
    iptables -t nat -L POSTROUTING -n -v | grep -q MASQUERADE
    if [ $? -eq 0 ]; then
        echo -e "  ${GREEN}✓${NC} Regra MASQUERADE ativa"
    else
        echo -e "  ${RED}✗${NC} Nenhuma regra NAT encontrada"
    fi

    echo ""
    echo -e "${BLUE}Clientes DHCP:${NC}"
    if [ -f /tmp/sentinela-dnsmasq.log ]; then
        echo "  $(grep -c DHCPACK /tmp/sentinela-dnsmasq.log 2>/dev/null || echo 0) IPs atribuídos"
        echo ""
        echo "  Últimas atribuições:"
        tail -5 /tmp/sentinela-dnsmasq.log 2>/dev/null | grep DHCP || echo "    Nenhuma"
    else
        echo "  Log não disponível"
    fi

    echo ""
}

###############################################################################
# Main
###############################################################################

case "$1" in
    start)
        start_router
        ;;
    stop)
        stop_router
        ;;
    status)
        show_status
        ;;
    restart)
        stop_router
        sleep 2
        start_router
        ;;
    *)
        echo "Uso: $0 {start|stop|status|restart}"
        echo ""
        echo "Comandos:"
        echo "  start   - Iniciar roteamento e servidor DHCP"
        echo "  stop    - Parar roteamento e servidor DHCP"
        echo "  status  - Mostrar status atual"
        echo "  restart - Reiniciar roteamento"
        echo ""
        exit 1
        ;;
esac

exit 0
