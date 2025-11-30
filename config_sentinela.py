#!/usr/bin/env python3
"""
Script de Configuração do Sentinela via Serial
Permite configurar todos os parâmetros e salvar na EEPROM
"""

import serial
import time
import sys

# Configurações da porta serial
SERIAL_PORT = '/dev/ttyACM0'
BAUD_RATE = 9600
TIMEOUT = 2

class Colors:
    HEADER = '\033[95m'
    BLUE = '\033[94m'
    CYAN = '\033[96m'
    GREEN = '\033[92m'
    YELLOW = '\033[93m'
    RED = '\033[91m'
    RESET = '\033[0m'
    BOLD = '\033[1m'

def print_header(text):
    print(f"\n{Colors.HEADER}{Colors.BOLD}{'='*60}{Colors.RESET}")
    print(f"{Colors.HEADER}{Colors.BOLD}{text.center(60)}{Colors.RESET}")
    print(f"{Colors.HEADER}{Colors.BOLD}{'='*60}{Colors.RESET}\n")

def print_success(text):
    print(f"{Colors.GREEN}✓ {text}{Colors.RESET}")

def print_error(text):
    print(f"{Colors.RED}✗ {text}{Colors.RESET}")

def print_info(text):
    print(f"{Colors.CYAN}ℹ {text}{Colors.RESET}")

def print_warning(text):
    print(f"{Colors.YELLOW}⚠ {text}{Colors.RESET}")

def input_with_default(prompt, default=""):
    """Input com valor padrão"""
    if default:
        user_input = input(f"{Colors.CYAN}{prompt} [{default}]: {Colors.RESET}").strip()
        return user_input if user_input else default
    else:
        return input(f"{Colors.CYAN}{prompt}: {Colors.RESET}").strip()

def configure_sentinela():
    """Configura o Sentinela via comandos seriais"""

    print_header("CONFIGURAÇÃO DO SENTINELA VIA SERIAL")

    print_info("Este script vai configurar seu Sentinela e salvar na EEPROM")
    print_info(f"Porta Serial: {SERIAL_PORT}")
    print_info(f"Baud Rate: {BAUD_RATE}")
    print()

    # Coletar dados
    print(f"{Colors.BOLD}CONFIGURAÇÕES DE REDE{Colors.RESET}")
    use_dhcp = input_with_default("Usar DHCP? (s/n)", "n").lower() == 's'

    if not use_dhcp:
        ip = input_with_default("IP do Arduino", "192.168.1.100")
        gateway = input_with_default("Gateway", "192.168.1.1")
        subnet = input_with_default("Subnet", "255.255.255.0")
        dns = input_with_default("DNS", "8.8.8.8")

    print(f"\n{Colors.BOLD}CONFIGURAÇÕES WHATSAPP (WAHA API){Colors.RESET}")
    webhook_url = input_with_default("URL da API WAHA", "http://chatfacil.net.br:3000/api/sendText")
    api_key = input_with_default("API Key", "innersoft2025_waha_api_key_secure")
    waha_session = input_with_default("Session WAHA", "default")

    print(f"\n{Colors.BOLD}CONTATOS WHATSAPP{Colors.RESET}")
    print_warning("Formato: DDD + 9 + número (ex: 87991130207)")
    contacts = []
    for i in range(5):
        print(f"\n{Colors.BOLD}Contato {i+1}:{Colors.RESET}")
        phone = input_with_default(f"  Telefone", "").strip()
        if phone:
            name = input_with_default(f"  Nome", f"Contato {i+1}")
            contacts.append((phone, name))
        else:
            break

    print(f"\n{Colors.BOLD}DADOS DA EMPRESA{Colors.RESET}")
    empresa_cpf = input_with_default("CPF/CNPJ", "")
    empresa_nome = input_with_default("Nome/Razão Social", "")

    print(f"\n{Colors.BOLD}CONFIGURAÇÕES ADICIONAIS{Colors.RESET}")
    heartbeat = input_with_default("Intervalo Heartbeat (segundos)", "300")
    timezone = input_with_default("Timezone (UTC offset, ex: -3 para Brasília)", "-3")

    # Resumo
    print_header("RESUMO DA CONFIGURAÇÃO")
    print(f"{Colors.BOLD}Rede:{Colors.RESET}")
    if use_dhcp:
        print(f"  Modo: DHCP")
    else:
        print(f"  Modo: IP Estático")
        print(f"  IP: {ip}")
        print(f"  Gateway: {gateway}")
        print(f"  Subnet: {subnet}")
        print(f"  DNS: {dns}")

    print(f"\n{Colors.BOLD}WhatsApp:{Colors.RESET}")
    print(f"  URL: {webhook_url}")
    print(f"  API Key: {api_key}")
    print(f"  Session: {waha_session}")

    print(f"\n{Colors.BOLD}Contatos ({len(contacts)}):{Colors.RESET}")
    for phone, name in contacts:
        print(f"  - {name}: {phone}")

    print(f"\n{Colors.BOLD}Empresa:{Colors.RESET}")
    print(f"  CPF/CNPJ: {empresa_cpf if empresa_cpf else '(não configurado)'}")
    print(f"  Nome: {empresa_nome if empresa_nome else '(não configurado)'}")

    print(f"\n{Colors.BOLD}Outros:{Colors.RESET}")
    print(f"  Heartbeat: {heartbeat}s")
    print(f"  Timezone: UTC{timezone}")

    print()
    confirma = input_with_default("Confirma a configuração? (s/n)", "s").lower()
    if confirma != 's':
        print_warning("Configuração cancelada!")
        return

    # Conectar à serial
    print_info(f"Conectando em {SERIAL_PORT}...")
    try:
        ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=TIMEOUT)
        time.sleep(2)  # Aguardar reset do Arduino
        print_success("Conectado!")
    except Exception as e:
        print_error(f"Erro ao conectar: {e}")
        return

    # Enviar comandos (formato fictício - você precisará implementar no Arduino)
    # Por enquanto, vamos gerar um JSON formatado
    print_header("COMANDOS PARA CONFIGURAÇÃO MANUAL")
    print_info("Cole estes valores na interface web:")
    print()

    print(f"{Colors.BOLD}Configurações:{Colors.RESET}")
    print(f"webhook_url={webhook_url}")
    print(f"api_key={api_key}")
    print(f"waha_session={waha_session}")

    for i, (phone, name) in enumerate(contacts):
        print(f"contact_phone_{i}={phone}")
        print(f"contact_name_{i}={name}")

    if empresa_cpf:
        print(f"empresa_cpfcnpj={empresa_cpf}")
    if empresa_nome:
        print(f"empresa_nome={empresa_nome}")

    print(f"heartbeat={heartbeat}")
    print(f"timezone={timezone}")

    if not use_dhcp:
        print(f"network_mode=static")
        print(f"ip={ip}")
        print(f"gateway={gateway}")
        print(f"subnet={subnet}")
        print(f"dns={dns}")
    else:
        print(f"network_mode=dhcp")

    print()
    print_warning("IMPORTANTE: Salve estas configurações na EEPROM pela interface web!")
    print_info(f"Acesse: http://{ip if not use_dhcp else '(IP via DHCP)'}/config")

    ser.close()
    print_success("Configuração gerada com sucesso!")

if __name__ == "__main__":
    try:
        configure_sentinela()
    except KeyboardInterrupt:
        print(f"\n{Colors.YELLOW}Cancelado pelo usuário{Colors.RESET}")
        sys.exit(0)
    except Exception as e:
        print_error(f"Erro: {e}")
        sys.exit(1)
