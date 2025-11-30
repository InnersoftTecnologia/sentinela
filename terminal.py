#!/usr/bin/env python3
"""
Terminal Serial Interativo para Configuração do Sentinela
Permite configurar o Arduino via Serial sem usar a IDE

Uso:
    python3 sentinela_terminal.py [porta] [baudrate]

Exemplo:
    python3 sentinela_terminal.py /dev/ttyACM0 9600
"""

import serial
import serial.tools.list_ports
import sys
import time
import threading
import signal
from datetime import datetime

# Cores para terminal (ANSI)
class Colors:
    RESET = '\033[0m'
    BOLD = '\033[1m'
    RED = '\033[91m'
    GREEN = '\033[92m'
    YELLOW = '\033[93m'
    BLUE = '\033[94m'
    MAGENTA = '\033[95m'
    CYAN = '\033[96m'
    GRAY = '\033[90m'

# Configurações padrão
DEFAULT_PORT = '/dev/ttyACM0'
DEFAULT_BAUD = 9600
READ_TIMEOUT = 0.1
WRITE_TIMEOUT = 1.0

class SentinelaTerminal:
    def __init__(self, port=None, baud=9600):
        self.port = port or DEFAULT_PORT
        self.baud = baud
        self.ser = None
        self.running = False
        self.read_thread = None
        self.last_output = ""
        
    def connect(self):
        """Conecta ao Arduino"""
        try:
            print(f"{Colors.CYAN}Conectando em {self.port} @ {self.baud} baud...{Colors.RESET}")
            self.ser = serial.Serial(
                self.port,
                self.baud,
                timeout=READ_TIMEOUT,
                write_timeout=WRITE_TIMEOUT
            )
            
            # Aguardar reset do Arduino
            print(f"{Colors.YELLOW}Aguardando inicialização do Arduino...{Colors.RESET}")
            time.sleep(2)
            
            # Limpar buffers
            self.ser.reset_input_buffer()
            self.ser.reset_output_buffer()
            
            print(f"{Colors.GREEN}✓ Conectado com sucesso!{Colors.RESET}\n")
            return True
            
        except serial.SerialException as e:
            print(f"{Colors.RED}✗ Erro ao conectar: {e}{Colors.RESET}")
            return False
        except Exception as e:
            print(f"{Colors.RED}✗ Erro inesperado: {e}{Colors.RESET}")
            return False
    
    def disconnect(self):
        """Desconecta do Arduino"""
        self.running = False
        if self.read_thread and self.read_thread.is_alive():
            self.read_thread.join(timeout=1)
        if self.ser and self.ser.is_open:
            self.ser.close()
            print(f"\n{Colors.YELLOW}Desconectado.{Colors.RESET}")
    
    def read_serial(self):
        """Thread para ler dados do Serial continuamente"""
        while self.running and self.ser and self.ser.is_open:
            try:
                if self.ser.in_waiting:
                    line = self.ser.readline().decode('utf-8', errors='ignore').strip()
                    if line:
                        self.print_arduino_output(line)
                time.sleep(0.01)
            except Exception as e:
                if self.running:
                    print(f"\n{Colors.RED}Erro na leitura: {e}{Colors.RESET}")
                break
    
    def print_arduino_output(self, line):
        """Imprime saída do Arduino com formatação"""
        # Detectar tipos de mensagem e colorir
        if line.startswith('[ERRO]') or line.startswith('[ERROR]'):
            print(f"{Colors.RED}{line}{Colors.RESET}")
        elif line.startswith('[OK]') or line.startswith('[SUCCESS]'):
            print(f"{Colors.GREEN}{line}{Colors.RESET}")
        elif line.startswith('[INFO]') or line.startswith('[INFO]'):
            print(f"{Colors.CYAN}{line}{Colors.RESET}")
        elif line.startswith('[AVISO]') or line.startswith('[WARN]'):
            print(f"{Colors.YELLOW}{line}{Colors.RESET}")
        elif line.startswith('╔') or line.startswith('║') or line.startswith('╠') or line.startswith('╚'):
            # Boxes ASCII
            print(f"{Colors.BLUE}{line}{Colors.RESET}")
        else:
            print(line)
    
    def send_command(self, command):
        """Envia comando para o Arduino"""
        if not self.ser or not self.ser.is_open:
            print(f"{Colors.RED}✗ Não conectado!{Colors.RESET}")
            return False
        
        try:
            # Envia comando com newline
            cmd_bytes = f"{command}\n".encode('utf-8')
            self.ser.write(cmd_bytes)
            self.ser.flush()
            return True
        except Exception as e:
            print(f"{Colors.RED}✗ Erro ao enviar comando: {e}{Colors.RESET}")
            return False
    
    def request_arduino_menu(self):
        """Solicita o menu do Arduino enviando um comando inválido"""
        # Envia um caractere inválido para forçar o Arduino a mostrar o menu
        # O Arduino mostra o menu quando recebe uma opção inválida
        self.send_command("?")
        time.sleep(0.2)
    
    def show_menu(self):
        """Mostra menu de ajuda do terminal"""
        print(f"\n{Colors.BOLD}{Colors.CYAN}{'='*60}")
        print("  SENTINELA - Terminal de Configuração")
        print(f"{'='*60}{Colors.RESET}")
        print(f"{Colors.GREEN}Comandos do Arduino:{Colors.RESET}")
        print("  [1] Configurar Rede")
        print("  [2] Configurar Contatos WhatsApp")
        print("  [3] Configurar API/Webhook")
        print("  [4] Configurar Heartbeat")
        print("  [5] Ver Configuração Atual")
        print("  [6] Salvar na EEPROM")
        print("  [7] Carregar da EEPROM")
        print("  [8] Reset para Padrões")
        print("  [9] Listar Contatos")
        print("  [R] Reset de Fábrica (Apagar EEPROM)")
        print("  [0] Sair")
        print(f"\n{Colors.YELLOW}Comandos especiais do terminal:{Colors.RESET}")
        print("  help, h, ?     - Mostrar este menu de ajuda")
        print("  menu, m        - Solicitar menu do Arduino")
        print("  clear, cls     - Limpar tela")
        print("  status        - Status da conexão")
        print("  reconnect     - Reconectar ao Arduino")
        print("  quit, exit    - Sair do terminal")
        print(f"{Colors.CYAN}{'='*60}{Colors.RESET}\n")
    
    def show_status(self):
        """Mostra status da conexão"""
        if self.ser and self.ser.is_open:
            print(f"{Colors.GREEN}✓ Conectado{Colors.RESET}")
            print(f"  Porta: {self.port}")
            print(f"  Baudrate: {self.baud}")
            print(f"  Bytes disponíveis: {self.ser.in_waiting}")
        else:
            print(f"{Colors.RED}✗ Desconectado{Colors.RESET}")
    
    def clear_screen(self):
        """Limpa a tela"""
        import os
        os.system('clear' if os.name != 'nt' else 'cls')
    
    def run(self):
        """Loop principal do terminal"""
        if not self.connect():
            return
        
        self.running = True
        self.read_thread = threading.Thread(target=self.read_serial, daemon=True)
        self.read_thread.start()
        
        # Aguardar menu inicial do Arduino aparecer
        print(f"{Colors.YELLOW}Aguardando menu do Arduino...{Colors.RESET}")
        time.sleep(2.5)  # Aguardar Arduino inicializar e mostrar menu
        
        # Ler qualquer saída inicial do Arduino
        time.sleep(0.5)
        while self.ser.in_waiting:
            line = self.ser.readline().decode('utf-8', errors='ignore').strip()
            if line:
                self.print_arduino_output(line)
            time.sleep(0.1)
        
        print(f"\n{Colors.GREEN}{Colors.BOLD}Terminal Serial Ativo!{Colors.RESET}")
        print(f"{Colors.GRAY}Digite 'help' para ajuda ou 'menu' para ver o menu do Arduino{Colors.RESET}\n")
        
        # Loop principal
        try:
            while self.running:
                try:
                    # Prompt
                    prompt = f"{Colors.CYAN}sentinela>{Colors.RESET} "
                    command = input(prompt).strip()
                    
                    if not command:
                        continue
                    
                    # Comandos especiais
                    if command.lower() in ['quit', 'exit', '0']:
                        print(f"{Colors.YELLOW}Saindo...{Colors.RESET}")
                        break
                    elif command.lower() in ['help', 'h', '?']:
                        self.show_menu()
                        continue
                    elif command.lower() in ['menu', 'm']:
                        # Solicita menu do Arduino
                        print(f"{Colors.CYAN}Solicitando menu do Arduino...{Colors.RESET}\n")
                        self.request_arduino_menu()
                        continue
                    elif command.lower() in ['clear', 'cls']:
                        self.clear_screen()
                        continue
                    elif command.lower() == 'status':
                        self.show_status()
                        continue
                    elif command.lower() == 'reconnect':
                        self.disconnect()
                        time.sleep(1)
                        if not self.connect():
                            break
                        self.running = True
                        self.read_thread = threading.Thread(target=self.read_serial, daemon=True)
                        self.read_thread.start()
                        time.sleep(2.5)
                        # Ler saída inicial
                        time.sleep(0.5)
                        while self.ser.in_waiting:
                            line = self.ser.readline().decode('utf-8', errors='ignore').strip()
                            if line:
                                self.print_arduino_output(line)
                            time.sleep(0.1)
                        continue
                    
                    # Envia comando para Arduino
                    if self.send_command(command):
                        # Pequeno delay para Arduino processar
                        time.sleep(0.1)
                    
                except KeyboardInterrupt:
                    print(f"\n{Colors.YELLOW}Interrompido pelo usuário.{Colors.RESET}")
                    break
                except EOFError:
                    break
                except Exception as e:
                    print(f"{Colors.RED}Erro: {e}{Colors.RESET}")
        
        except Exception as e:
            print(f"\n{Colors.RED}Erro fatal: {e}{Colors.RESET}")
        finally:
            self.disconnect()

def list_ports():
    """Lista portas seriais disponíveis"""
    ports = serial.tools.list_ports.comports()
    if not ports:
        print(f"{Colors.YELLOW}Nenhuma porta serial encontrada.{Colors.RESET}")
        return None
    
    print(f"{Colors.CYAN}Portas seriais disponíveis:{Colors.RESET}")
    for i, port in enumerate(ports, 1):
        print(f"  [{i}] {port.device} - {port.description}")
    
    return ports

def main():
    """Função principal"""
    port = None
    baud = DEFAULT_BAUD
    
    # Parse argumentos
    if len(sys.argv) > 1:
        port = sys.argv[1]
    if len(sys.argv) > 2:
        try:
            baud = int(sys.argv[2])
        except ValueError:
            print(f"{Colors.RED}Erro: Baudrate inválido{Colors.RESET}")
            sys.exit(1)
    
    # Se não especificou porta, listar disponíveis
    if not port:
        ports = list_ports()
        if ports:
            try:
                choice = input(f"\n{Colors.CYAN}Escolha a porta (ou Enter para {DEFAULT_PORT}): {Colors.RESET}").strip()
                if choice:
                    idx = int(choice) - 1
                    if 0 <= idx < len(ports):
                        port = ports[idx].device
                    else:
                        print(f"{Colors.RED}Opção inválida!{Colors.RESET}")
                        sys.exit(1)
                else:
                    port = DEFAULT_PORT
            except (ValueError, KeyboardInterrupt):
                print(f"\n{Colors.YELLOW}Cancelado.{Colors.RESET}")
                sys.exit(0)
        else:
            port = DEFAULT_PORT
    
    # Criar e executar terminal
    terminal = SentinelaTerminal(port, baud)
    
    # Handler para Ctrl+C
    def signal_handler(sig, frame):
        print(f"\n{Colors.YELLOW}Interrompido pelo usuário.{Colors.RESET}")
        terminal.disconnect()
        sys.exit(0)
    
    signal.signal(signal.SIGINT, signal_handler)
    
    # Executar terminal
    terminal.run()

if __name__ == "__main__":
    main()

