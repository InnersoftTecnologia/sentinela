#!/usr/bin/env python3
"""
Script de teste para o Config Manager do Sentinela
Interage com o Arduino via Serial
"""

import serial
import time
import sys

PORT = '/dev/ttyACM0'
BAUD = 9600

def send_command(ser, cmd, wait=2):
    """Envia comando e aguarda resposta"""
    print(f"\n>>> Enviando: {cmd}")
    ser.write(f"{cmd}\n".encode())
    ser.flush()
    time.sleep(wait)

    # Ler resposta
    lines = []
    while ser.in_waiting:
        line = ser.readline().decode('utf-8', errors='ignore').strip()
        if line:
            lines.append(line)
            print(line)

    return lines

def main():
    print("=== Teste do Config Manager - Sentinela ===\n")

    try:
        # Abrir porta serial
        print(f"Conectando em {PORT} @ {BAUD} baud...")
        ser = serial.Serial(PORT, BAUD, timeout=1)
        time.sleep(3)  # Aguardar reset do Arduino

        # Limpar buffer
        ser.reset_input_buffer()
        ser.reset_output_buffer()

        print("Conectado!\n")

        # Aguardar menu aparecer
        time.sleep(2)
        while ser.in_waiting:
            print(ser.readline().decode('utf-8', errors='ignore').strip())

        # Teste 1: Ver configuração atual (opção 5)
        print("\n" + "="*50)
        print("TESTE 1: Ver Configuração Atual")
        print("="*50)
        send_command(ser, "5", wait=3)

        # Teste 2: Configurar Rede para DHCP (opção 1 -> 1)
        print("\n" + "="*50)
        print("TESTE 2: Configurar Rede (DHCP)")
        print("="*50)
        send_command(ser, "1", wait=1)
        send_command(ser, "1", wait=2)

        # Teste 3: Adicionar um contato (opção 2 -> 1)
        print("\n" + "="*50)
        print("TESTE 3: Adicionar Contato")
        print("="*50)
        send_command(ser, "2", wait=1)
        send_command(ser, "1", wait=1)
        send_command(ser, "87991130207", wait=1)
        send_command(ser, "Carlos Bruno", wait=2)

        # Teste 4: Configurar API (opção 3)
        print("\n" + "="*50)
        print("TESTE 4: Configurar API/Webhook")
        print("="*50)
        send_command(ser, "3", wait=1)
        send_command(ser, "https://chatfacil.net.br/api/sendText", wait=1)
        send_command(ser, "minha-chave-secreta-123", wait=2)

        # Teste 5: Configurar Heartbeat (opção 4)
        print("\n" + "="*50)
        print("TESTE 5: Configurar Heartbeat")
        print("="*50)
        send_command(ser, "4", wait=1)
        send_command(ser, "300", wait=2)

        # Teste 6: Ver configuração completa (opção 5)
        print("\n" + "="*50)
        print("TESTE 6: Ver Configuração Completa")
        print("="*50)
        send_command(ser, "5", wait=3)

        # Teste 7: Salvar na EEPROM (opção 6)
        print("\n" + "="*50)
        print("TESTE 7: Salvar na EEPROM")
        print("="*50)
        send_command(ser, "6", wait=3)

        # Teste 8: Carregar da EEPROM (opção 7)
        print("\n" + "="*50)
        print("TESTE 8: Carregar da EEPROM")
        print("="*50)
        send_command(ser, "7", wait=3)

        # Teste 9: Ver configuração final (opção 5)
        print("\n" + "="*50)
        print("TESTE 9: Verificar Configuração Após Load")
        print("="*50)
        send_command(ser, "5", wait=3)

        print("\n" + "="*50)
        print("TODOS OS TESTES CONCLUÍDOS!")
        print("="*50)

        ser.close()

    except serial.SerialException as e:
        print(f"ERRO: {e}")
        sys.exit(1)
    except KeyboardInterrupt:
        print("\n\nInterrompido pelo usuário")
        ser.close()
        sys.exit(0)

if __name__ == "__main__":
    main()
