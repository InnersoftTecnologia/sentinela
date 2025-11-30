#!/bin/bash
# Script para fazer upload do código para Arduino Mega 2560
# Resolve o problema de timeout fazendo reset via DTR antes do upload

PORT="/dev/ttyUSB0"
SKETCH="config_manager/config_manager.ino"
FQBN="arduino:avr:mega"

echo "=========================================="
echo "Upload para Arduino Mega 2560"
echo "=========================================="
echo ""

# Verificar se a porta existe
if [ ! -e "$PORT" ]; then
    echo "ERRO: Porta $PORT não encontrada!"
    echo "Verifique se o Arduino está conectado."
    exit 1
fi

echo "1. Compilando o código..."
arduino-cli compile --fqbn $FQBN $SKETCH
if [ $? -ne 0 ]; then
    echo "ERRO: Falha na compilação!"
    exit 1
fi

echo ""
echo "2. Resetando a placa via DTR..."
stty -F $PORT 1200 > /dev/null 2>&1
sleep 2
stty -F $PORT 9600 > /dev/null 2>&1
sleep 1

echo ""
echo "3. Fazendo upload..."
arduino-cli upload -p $PORT --fqbn $FQBN $SKETCH

if [ $? -eq 0 ]; then
    echo ""
    echo "=========================================="
    echo "✓ Upload concluído com sucesso!"
    echo "=========================================="
else
    echo ""
    echo "=========================================="
    echo "✗ Erro no upload. Tente novamente."
    echo "=========================================="
    exit 1
fi





