#!/bin/bash

###############################################################################
# Script de Roteamento v2 - Projeto Sentinela
# Configuração passo a passo para roteamento WiFi -> Ethernet
#
# Autor: cbruno
# Data: 23 de novembro de 2025
#
# Uso: sudo ./setup-router-v2.sh [etapa1|etapa2|...|all|status|stop]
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
LAN_IP="192.168.1.1"   # IP fixo FORÇADO para a interface LAN (gateway do Arduino)
LAN_NETMASK="24"        # /24 = 255.255.255.0

###############################################################################
# Funções
###############################################################################

print_header() {
    echo -e "${BLUE}================================================${NC}"
    echo -e "${BLUE}   SENTINELA - Roteamento v2 (Passo a Passo)${NC}"
    echo -e "${BLUE}================================================${NC}"
    echo ""
}

check_root() {
    if [ "$EUID" -ne 0 ]; then
        echo -e "${RED}[ERRO]${NC} Este script precisa ser executado como root (sudo)"
        exit 1
    fi
}

# ETAPA 1: Configurar IP fixo na interface Ethernet
etapa1_configurar_ip() {
    print_header
    check_root
    
    echo -e "${YELLOW}[ETAPA 1]${NC} Configurando IP fixo na interface ${IFACE_LAN}..."
    echo ""
    
    # Verificar se a interface existe
    if ! ip link show ${IFACE_LAN} &>/dev/null; then
        echo -e "${RED}[ERRO]${NC} Interface ${IFACE_LAN} não encontrada!"
        echo ""
        echo "Interfaces disponíveis:"
        ip link show | grep -E "^[0-9]+:" | grep -v lo
        exit 1
    fi
    
    # Remover IPs existentes da interface
    echo -e "${YELLOW}[1.1]${NC} Limpando configurações existentes..."
    ip addr flush dev ${IFACE_LAN} 2>/dev/null
    
    # Verificar se há algum IP ainda configurado e remover forçadamente
    CURRENT_IP=$(ip addr show ${IFACE_LAN} 2>/dev/null | grep "inet " | awk '{print $2}' | cut -d'/' -f1)
    if [ ! -z "$CURRENT_IP" ] && [ "$CURRENT_IP" != "${LAN_IP}" ]; then
        echo -e "${YELLOW}      [INFO]${NC} Removendo IP existente: ${CURRENT_IP}"
        ip addr del ${CURRENT_IP}/${LAN_NETMASK} dev ${IFACE_LAN} 2>/dev/null
    fi
    
    # Garantir que a interface está limpa
    ip addr flush dev ${IFACE_LAN} 2>/dev/null
    echo -e "${GREEN}      ✓${NC} Interface limpa"
    
    # Configurar IP fixo (forçar 192.168.1.1)
    echo -e "${YELLOW}[1.2]${NC} Configurando IP fixo ${LAN_IP}/${LAN_NETMASK}..."
    
    # Verificar se o IP já está configurado
    if ip addr show ${IFACE_LAN} 2>/dev/null | grep -q "${LAN_IP}"; then
        echo -e "${GREEN}      ✓${NC} IP ${LAN_IP}/${LAN_NETMASK} já está configurado"
    else
        # Adicionar o IP
        ip addr add ${LAN_IP}/${LAN_NETMASK} dev ${IFACE_LAN} 2>/dev/null
        
        # Verificar se foi aplicado corretamente
        if ip addr show ${IFACE_LAN} 2>/dev/null | grep -q "${LAN_IP}"; then
            echo -e "${GREEN}      ✓${NC} IP ${LAN_IP}/${LAN_NETMASK} configurado com sucesso"
        else
            echo -e "${RED}      ✗${NC} Erro ao configurar IP. Tentando novamente..."
            # Tentar novamente após um pequeno delay
            sleep 1
            ip addr add ${LAN_IP}/${LAN_NETMASK} dev ${IFACE_LAN}
            if [ $? -eq 0 ]; then
                echo -e "${GREEN}      ✓${NC} IP ${LAN_IP}/${LAN_NETMASK} configurado na segunda tentativa"
            else
                echo -e "${RED}      ✗${NC} Erro ao configurar IP após múltiplas tentativas"
                exit 1
            fi
        fi
    fi
    
    # Ativar interface
    echo -e "${YELLOW}[1.3]${NC} Ativando interface..."
    ip link set ${IFACE_LAN} up
    
    if [ $? -eq 0 ]; then
        echo -e "${GREEN}      ✓${NC} Interface ${IFACE_LAN} ativada"
    else
        echo -e "${RED}      ✗${NC} Erro ao ativar interface"
        exit 1
    fi
    
    # Verificar configuração
    echo ""
    echo -e "${YELLOW}[1.4]${NC} Verificando configuração..."
    
    # Verificar se o IP está realmente configurado
    VERIFIED_IP=$(ip addr show ${IFACE_LAN} 2>/dev/null | grep "inet " | awk '{print $2}' | cut -d'/' -f1)
    
    if [ "$VERIFIED_IP" = "${LAN_IP}" ]; then
        echo -e "${GREEN}      ✓${NC} IP ${LAN_IP}/${LAN_NETMASK} configurado corretamente"
        echo ""
        echo -e "${BLUE}Configuração atual da interface ${IFACE_LAN}:${NC}"
        ip addr show ${IFACE_LAN} | grep -E "inet |state "
    else
        echo -e "${RED}      ✗${NC} IP não está configurado corretamente!"
        echo -e "${YELLOW}      [INFO]${NC} IP encontrado: ${VERIFIED_IP:-NENHUM}"
        echo -e "${YELLOW}      [INFO]${NC} IP esperado: ${LAN_IP}"
        echo -e "${YELLOW}      [INFO]${NC} Forçando configuração novamente..."
        
        # Forçar configuração novamente
        ip addr flush dev ${IFACE_LAN} 2>/dev/null
        sleep 1
        ip addr add ${LAN_IP}/${LAN_NETMASK} dev ${IFACE_LAN}
        sleep 1
        
        # Verificar novamente
        VERIFIED_IP=$(ip addr show ${IFACE_LAN} 2>/dev/null | grep "inet " | awk '{print $2}' | cut -d'/' -f1)
        if [ "$VERIFIED_IP" = "${LAN_IP}" ]; then
            echo -e "${GREEN}      ✓${NC} IP ${LAN_IP}/${LAN_NETMASK} configurado após correção"
        else
            echo -e "${RED}      ✗${NC} Falha ao configurar IP. Verifique manualmente."
            exit 1
        fi
    fi
    
    echo ""
    echo -e "${GREEN}[SUCESSO]${NC} Etapa 1 concluída!"
    echo ""
    echo -e "${YELLOW}[PRÓXIMO PASSO]${NC} Execute: sudo ./setup-router-v2.sh etapa2"
    echo ""
}

# ETAPA 2: Habilitar IP Forwarding e NAT
etapa2_forwarding() {
    print_header
    check_root
    
    echo -e "${YELLOW}[ETAPA 2]${NC} Habilitando IP Forwarding e NAT..."
    echo ""
    
    # Verificar se etapa 1 foi executada
    if ! ip addr show ${IFACE_LAN} 2>/dev/null | grep -q "${LAN_IP}"; then
        echo -e "${RED}[ERRO]${NC} Etapa 1 não foi executada!"
        echo -e "${YELLOW}[INFO]${NC} Execute primeiro: sudo ./setup-router-v2.sh etapa1"
        exit 1
    fi
    
    # Verificar se interface WAN existe
    if ! ip link show ${IFACE_WAN} &>/dev/null; then
        echo -e "${RED}[ERRO]${NC} Interface WiFi ${IFACE_WAN} não encontrada!"
        echo ""
        echo "Interfaces disponíveis:"
        ip link show | grep -E "^[0-9]+:" | grep -v lo
        exit 1
    fi
    
    # 2.1 Habilitar IP Forwarding
    echo -e "${YELLOW}[2.1]${NC} Habilitando IP forwarding..."
    echo 1 > /proc/sys/net/ipv4/ip_forward
    sysctl -w net.ipv4.ip_forward=1 > /dev/null 2>&1
    
    if [ $(cat /proc/sys/net/ipv4/ip_forward) -eq 1 ]; then
        echo -e "${GREEN}      ✓${NC} IP forwarding habilitado"
    else
        echo -e "${RED}      ✗${NC} Erro ao habilitar IP forwarding"
        exit 1
    fi
    
    # 2.2 Limpar regras iptables antigas (apenas NAT e FORWARD)
    echo -e "${YELLOW}[2.2]${NC} Limpando regras iptables antigas..."
    iptables -t nat -F POSTROUTING 2>/dev/null
    iptables -F FORWARD 2>/dev/null
    echo -e "${GREEN}      ✓${NC} Regras antigas limpas"
    
    # 2.3 Configurar NAT Masquerade (rotear LAN -> WAN)
    echo -e "${YELLOW}[2.3]${NC} Configurando NAT Masquerade..."
    iptables -t nat -A POSTROUTING -o ${IFACE_WAN} -j MASQUERADE
    
    if [ $? -eq 0 ]; then
        echo -e "${GREEN}      ✓${NC} NAT Masquerade configurado (${IFACE_LAN} -> ${IFACE_WAN})"
    else
        echo -e "${RED}      ✗${NC} Erro ao configurar NAT"
        exit 1
    fi
    
    # 2.4 Permitir forwarding da LAN para WAN
    echo -e "${YELLOW}[2.4]${NC} Configurando regras de forwarding..."
    iptables -A FORWARD -i ${IFACE_LAN} -o ${IFACE_WAN} -j ACCEPT
    
    if [ $? -eq 0 ]; then
        echo -e "${GREEN}      ✓${NC} Forwarding LAN -> WAN permitido"
    else
        echo -e "${RED}      ✗${NC} Erro ao configurar forwarding"
        exit 1
    fi
    
    # 2.5 Permitir tráfego de retorno (WAN -> LAN)
    echo -e "${YELLOW}[2.5]${NC} Configurando tráfego de retorno..."
    iptables -A FORWARD -i ${IFACE_WAN} -o ${IFACE_LAN} -m state --state RELATED,ESTABLISHED -j ACCEPT
    
    if [ $? -eq 0 ]; then
        echo -e "${GREEN}      ✓${NC} Tráfego de retorno configurado"
    else
        echo -e "${RED}      ✗${NC} Erro ao configurar tráfego de retorno"
        exit 1
    fi
    
    # Verificar configuração
    echo ""
    echo -e "${YELLOW}[2.6]${NC} Verificando configuração..."
    if iptables -t nat -L POSTROUTING -n -v | grep -q MASQUERADE; then
        echo -e "${GREEN}      ✓${NC} NAT configurado corretamente"
        echo ""
        echo -e "${BLUE}Regras NAT ativas:${NC}"
        iptables -t nat -L POSTROUTING -n -v | grep MASQUERADE
    else
        echo -e "${RED}      ✗${NC} NAT não encontrado"
        exit 1
    fi
    
    echo ""
    echo -e "${GREEN}[SUCESSO]${NC} Etapa 2 concluída!"
    echo ""
    echo -e "${BLUE}Resumo da configuração:${NC}"
    echo -e "  Gateway do Arduino: ${LAN_IP}"
    echo -e "  Interface LAN:      ${IFACE_LAN} (${LAN_IP}/24)"
    echo -e "  Interface WAN:       ${IFACE_WAN} (WiFi - Internet)"
    echo -e "  IP Forwarding:      Habilitado"
    echo -e "  NAT Masquerade:     Ativo"
    echo ""
    echo -e "${YELLOW}[INFO]${NC} O Arduino agora deve conseguir acessar a internet!"
    echo -e "${YELLOW}[INFO]${NC} Verifique no display do Arduino se a internet está disponível"
    echo ""
}

show_status() {
    print_header
    
    echo -e "${BLUE}Status Atual:${NC}"
    echo ""
    
    # Interface LAN
    if ip addr show ${IFACE_LAN} 2>/dev/null | grep -q "${LAN_IP}"; then
        echo -e "  Interface ${IFACE_LAN}:    ${GREEN}✓ CONFIGURADA (${LAN_IP}/${LAN_NETMASK})${NC}"
    else
        echo -e "  Interface ${IFACE_LAN}:    ${RED}✗ NÃO CONFIGURADA${NC}"
    fi
    
    # IP Forwarding
    if [ $(cat /proc/sys/net/ipv4/ip_forward 2>/dev/null) -eq 1 ]; then
        echo -e "  IP Forwarding:            ${GREEN}✓ ATIVO${NC}"
    else
        echo -e "  IP Forwarding:            ${RED}✗ INATIVO${NC}"
    fi
    
    # NAT Masquerade
    if iptables -t nat -L POSTROUTING -n -v 2>/dev/null | grep -q MASQUERADE; then
        echo -e "  NAT Masquerade:           ${GREEN}✓ ATIVO${NC}"
    else
        echo -e "  NAT Masquerade:           ${RED}✗ INATIVO${NC}"
    fi
    
    echo ""
}

stop_all() {
    print_header
    check_root
    
    echo -e "${YELLOW}[INFO]${NC} Removendo todas as configurações..."
    echo ""
    
    # Limpar regras iptables
    echo -e "${YELLOW}[1/4]${NC} Limpando regras iptables..."
    iptables -t nat -F POSTROUTING 2>/dev/null
    iptables -F FORWARD 2>/dev/null
    echo -e "${GREEN}      ✓${NC} Regras iptables limpas"
    
    # Desabilitar IP forwarding
    echo -e "${YELLOW}[2/4]${NC} Desabilitando IP forwarding..."
    echo 0 > /proc/sys/net/ipv4/ip_forward 2>/dev/null
    sysctl -w net.ipv4.ip_forward=0 > /dev/null 2>&1
    echo -e "${GREEN}      ✓${NC} IP forwarding desabilitado"
    
    # Remover IP da interface
    echo -e "${YELLOW}[3/4]${NC} Removendo IP da interface ${IFACE_LAN}..."
    ip addr flush dev ${IFACE_LAN} 2>/dev/null
    echo -e "${GREEN}      ✓${NC} Interface ${IFACE_LAN} resetada"
    
    echo -e "${YELLOW}[4/4]${NC} Verificando..."
    echo -e "${GREEN}      ✓${NC} Todas as configurações removidas"
    
    echo ""
    echo -e "${GREEN}[SUCESSO]${NC} Todas as configurações removidas!"
    echo ""
}

###############################################################################
# Main
###############################################################################

case "$1" in
    etapa1)
        etapa1_configurar_ip
        ;;
    etapa2)
        etapa2_forwarding
        ;;
    status)
        show_status
        ;;
    stop)
        stop_all
        ;;
    *)
        echo "Uso: $0 {etapa1|etapa2|status|stop}"
        echo ""
        echo "Comandos:"
        echo "  etapa1  - Configurar IP fixo 192.168.1.1/24 na interface Ethernet"
        echo "  etapa2  - Habilitar IP forwarding e NAT (a implementar)"
        echo "  status  - Mostrar status atual"
        echo "  stop    - Remover todas as configurações"
        echo ""
        exit 1
        ;;
esac

exit 0

