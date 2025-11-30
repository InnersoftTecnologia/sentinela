#!/bin/bash
# Script para monitorar a porta serial do Arduino

PORT="/dev/ttyUSB0"
BAUDRATE=9600

echo "=========================================="
echo "Monitor Serial - Arduino Mega 2560"
echo "Porta: $PORT"
echo "Baudrate: $BAUDRATE"
echo "=========================================="
echo "Pressione Ctrl+C para sair"
echo ""

# Configurar porta serial
stty -F $PORT $BAUDRATE cs8 -cstopb -parenb -crtscts raw -echo

# Monitorar continuamente
cat $PORT





