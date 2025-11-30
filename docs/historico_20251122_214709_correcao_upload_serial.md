# Histórico - Correção de Problema de Upload Serial
**Data/Hora:** 22/11/2025 21:47:09
**Problema:** Timeout ao fazer upload do código para Arduino Mega 2560
**Erro:** `avrdude: stk500v2_getsync(): timeout communicating with programmer`

## Problemas Identificados

1. **Função `readLine()` bloqueando indefinidamente**
   - A função tinha um `while(true)` sem timeout
   - Isso podia bloquear a comunicação serial e interferir com o upload

2. **Inicialização Serial no `setup()`**
   - Não havia verificação de timeout na inicialização
   - Podia bloquear se não houvesse conexão serial

3. **Código duplicado no `loop()`**
   - Verificação de rede e monitoramento de sensores estavam duplicados
   - Isso aumentava o tempo de execução do loop

## Correções Aplicadas

### 1. Função `readLine()` com Timeout
- Adicionado timeout de 10 segundos
- Timeout é resetado a cada caractere recebido
- Adicionado `delay(10)` para não sobrecarregar o processador
- Retorna string vazia ou parcial se timeout ocorrer

### 2. Melhorias no `setup()`
- Adicionado delay inicial de 100ms para permitir que o bootloader termine
- Verificação de timeout na inicialização Serial (2 segundos)
- Delay adicional de 500ms após inicialização

### 3. Remoção de Código Duplicado
- Removida duplicação da verificação de rede
- Removida duplicação do monitoramento de sensores
- Código otimizado para melhor performance

## Instruções Adicionais para Resolver Problemas de Upload

Se o problema persistir após essas correções, tente:

1. **Verificar Hardware:**
   - Testar cabo USB em outra porta
   - Testar outro cabo USB
   - Verificar se a placa está recebendo alimentação adequada

2. **Verificar Porta Serial:**
   - No Arduino IDE: Ferramentas > Porta > Verificar qual porta está selecionada
   - No Linux: `ls -l /dev/ttyACM*` ou `ls -l /dev/ttyUSB*`
   - Verificar permissões: `sudo chmod 666 /dev/ttyACM0` (ajustar número)

3. **Reset Manual:**
   - Pressionar botão RESET na placa imediatamente antes de fazer upload
   - Ou desconectar e reconectar o cabo USB

4. **Verificar Bootloader:**
   - Se necessário, gravar novo bootloader usando outro Arduino como ISP

5. **Verificar Drivers:**
   - No Linux, geralmente funciona nativamente
   - Verificar se o usuário está no grupo `dialout`: `sudo usermod -a -G dialout $USER`

## Arquivos Modificados
- `config_manager/config_manager.ino`

## Solução Final Encontrada (21:49:26)

**Problema Real:** O código rodando na placa estava bloqueando a comunicação serial, impedindo o bootloader de responder durante o upload.

**Solução:** Reset via DTR antes do upload
- Comando: `stty -F /dev/ttyUSB0 1200` (muda baudrate para 1200, forçando reset)
- Aguardar 2 segundos
- Restaurar baudrate: `stty -F /dev/ttyUSB0 9600`
- Aguardar 1 segundo
- Fazer upload normalmente

**Resultado:** Upload bem-sucedido! 77332 bytes gravados na flash.

## Script Helper Criado

Foi criado o script `upload.sh` que automatiza o processo:
- Compila o código
- Faz reset via DTR automaticamente
- Executa o upload
- Mostra status de sucesso/erro

**Uso:** `./upload.sh`

## Status Final
✅ Correções aplicadas no código
✅ Upload testado e funcionando
✅ Script helper criado
✅ Problema resolvido

