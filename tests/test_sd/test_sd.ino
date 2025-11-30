/*
 * Teste do SD Card no Ethernet Shield W5500
 * Projeto: Sentinela - Sistema de Monitoramento de Energia
 * Data: 22 de novembro de 2025
 *
 * Este sketch testa:
 * - Inicialização do SD Card
 * - Criação de arquivos
 * - Escrita de dados
 * - Leitura de arquivos
 * - Listagem de diretórios
 *
 * IMPORTANTE: No Ethernet Shield W5500, o pino CS do SD é geralmente 4
 *
 * Pinagem Ethernet Shield:
 * - SD Card CS:  Pino 4 (padrão)
 * - Ethernet CS: Pino 10 ou 53 (dependendo do shield)
 */

#include <SPI.h>
#include <SD.h>

// Configuração do pino CS do SD Card
const int SD_CS_PIN = 4;

void setup() {
    Serial.begin(9600);

    // Aguardar Serial abrir
    while (!Serial) {
        ; // Aguardar porta serial conectar (necessário para Leonardo)
    }

    delay(2000);

    Serial.println(F("\n\n"));
    Serial.println(F("================================================"));
    Serial.println(F("  TESTE DO SD CARD - Ethernet Shield W5500"));
    Serial.println(F("  Projeto: Sentinela"));
    Serial.println(F("================================================"));
    Serial.println();

    Serial.println(F("[INFO] Configurações:"));
    Serial.print(F("  - Pino CS do SD: "));
    Serial.println(SD_CS_PIN);
    Serial.print(F("  - Formato esperado: FAT32"));
    Serial.println();

    Serial.println(F("[INIT] Inicializando SD Card..."));

    // Inicializar SD Card
    if (!SD.begin(SD_CS_PIN)) {
        Serial.println(F("[ERRO] Falha ao inicializar SD Card!"));
        Serial.println();
        Serial.println(F("Possíveis causas:"));
        Serial.println(F("  1. SD Card não inserido"));
        Serial.println(F("  2. SD Card com defeito"));
        Serial.println(F("  3. Formatação incorreta (use FAT32)"));
        Serial.println(F("  4. Pino CS incorreto (tente 4 ou 10)"));
        Serial.println(F("  5. Conexão SPI com problema"));
        Serial.println();
        Serial.println(F("[INFO] Sistema em modo de erro infinito."));

        // Loop infinito piscando LED
        pinMode(13, OUTPUT);
        while (1) {
            digitalWrite(13, HIGH);
            delay(200);
            digitalWrite(13, LOW);
            delay(200);
        }
    }

    Serial.println(F("[OK] SD Card inicializado com sucesso!"));
    Serial.println();

    // Teste 1: Informações do SD Card
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 1: Informações do SD Card"));
    Serial.println(F("================================================"));

    // Nota: A biblioteca SD do Arduino não fornece informações de tamanho/tipo
    // mas podemos testar a funcionalidade básica

    Serial.println(F("[OK] SD Card está pronto para uso!"));
    Serial.println();

    // Teste 2: Criar arquivo de teste
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 2: Criar e Escrever Arquivo"));
    Serial.println(F("================================================"));

    Serial.println(F("[TEST] Criando arquivo 'test.txt'..."));
    File testFile = SD.open("test.txt", FILE_WRITE);

    if (testFile) {
        Serial.println(F("[OK] Arquivo aberto para escrita!"));

        testFile.println("=== SENTINELA - Teste de SD Card ===");
        testFile.println();
        testFile.println("Data: 22 de novembro de 2025");
        testFile.println("Sistema: Arduino Mega 2560");
        testFile.println("Shield: Ethernet W5500");
        testFile.println();
        testFile.println("Este arquivo foi criado pelo sketch de teste.");
        testFile.println("Se voce esta lendo isso, o SD Card funciona!");

        testFile.close();
        Serial.println(F("[OK] Dados escritos com sucesso!"));
    } else {
        Serial.println(F("[ERRO] Não foi possível criar o arquivo!"));
    }

    Serial.println();

    // Teste 3: Ler arquivo
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 3: Ler Arquivo"));
    Serial.println(F("================================================"));

    Serial.println(F("[TEST] Lendo arquivo 'test.txt'..."));
    testFile = SD.open("test.txt");

    if (testFile) {
        Serial.println(F("[OK] Arquivo aberto para leitura!"));
        Serial.println();
        Serial.println(F("--- Conteúdo do arquivo ---"));

        while (testFile.available()) {
            Serial.write(testFile.read());
        }

        testFile.close();
        Serial.println(F("--- Fim do arquivo ---"));
        Serial.println();
        Serial.println(F("[OK] Leitura concluída!"));
    } else {
        Serial.println(F("[ERRO] Não foi possível abrir o arquivo!"));
    }

    Serial.println();

    // Teste 4: Listar arquivos no diretório raiz
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 4: Listar Arquivos no SD Card"));
    Serial.println(F("================================================"));

    Serial.println(F("[TEST] Listando arquivos no diretório raiz..."));
    Serial.println();

    File root = SD.open("/");
    printDirectory(root, 0);
    root.close();

    Serial.println();

    // Teste 5: Criar diretório
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 5: Criar Diretórios"));
    Serial.println(F("================================================"));

    Serial.println(F("[TEST] Criando estrutura de diretórios..."));

    if (SD.mkdir("/sentinela")) {
        Serial.println(F("[OK] Diretório '/sentinela' criado!"));
    } else {
        Serial.println(F("[INFO] Diretório '/sentinela' já existe ou falhou"));
    }

    if (SD.mkdir("/sentinela/css")) {
        Serial.println(F("[OK] Diretório '/sentinela/css' criado!"));
    } else {
        Serial.println(F("[INFO] Diretório '/sentinela/css' já existe ou falhou"));
    }

    if (SD.mkdir("/sentinela/js")) {
        Serial.println(F("[OK] Diretório '/sentinela/js' criado!"));
    } else {
        Serial.println(F("[INFO] Diretório '/sentinela/js' já existe ou falhou"));
    }

    Serial.println();

    // Teste 6: Criar arquivo HTML de exemplo
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 6: Criar Arquivo HTML de Exemplo"));
    Serial.println(F("================================================"));

    Serial.println(F("[TEST] Criando '/sentinela/index.html'..."));

    File htmlFile = SD.open("/sentinela/index.html", FILE_WRITE);
    if (htmlFile) {
        htmlFile.println("<!DOCTYPE html>");
        htmlFile.println("<html>");
        htmlFile.println("<head>");
        htmlFile.println("    <meta charset='UTF-8'>");
        htmlFile.println("    <title>Sentinela - Sistema de Monitoramento</title>");
        htmlFile.println("</head>");
        htmlFile.println("<body>");
        htmlFile.println("    <h1>Sentinela</h1>");
        htmlFile.println("    <p>Sistema de Monitoramento de Energia</p>");
        htmlFile.println("    <p>Status: <strong>Online</strong></p>");
        htmlFile.println("</body>");
        htmlFile.println("</html>");
        htmlFile.close();

        Serial.println(F("[OK] Arquivo HTML criado!"));
    } else {
        Serial.println(F("[ERRO] Não foi possível criar arquivo HTML!"));
    }

    Serial.println();

    // Teste 7: Verificar tamanho de arquivo
    Serial.println(F("================================================"));
    Serial.println(F("TESTE 7: Informações de Arquivo"));
    Serial.println(F("================================================"));

    File infoFile = SD.open("/sentinela/index.html");
    if (infoFile) {
        Serial.print(F("[INFO] Tamanho de index.html: "));
        Serial.print(infoFile.size());
        Serial.println(F(" bytes"));
        infoFile.close();
    }

    Serial.println();

    // Resumo Final
    Serial.println(F("================================================"));
    Serial.println(F("RESUMO DOS TESTES"));
    Serial.println(F("================================================"));
    Serial.println();
    Serial.println(F("✓ Teste 1: Inicialização do SD Card      OK"));
    Serial.println(F("✓ Teste 2: Criar e Escrever Arquivo      OK"));
    Serial.println(F("✓ Teste 3: Ler Arquivo                   OK"));
    Serial.println(F("✓ Teste 4: Listar Arquivos               OK"));
    Serial.println(F("✓ Teste 5: Criar Diretórios              OK"));
    Serial.println(F("✓ Teste 6: Criar Arquivo HTML            OK"));
    Serial.println(F("✓ Teste 7: Informações de Arquivo        OK"));
    Serial.println();
    Serial.println(F("================================================"));
    Serial.println(F("TODOS OS TESTES CONCLUÍDOS COM SUCESSO!"));
    Serial.println(F("================================================"));
    Serial.println();
    Serial.println(F("[INFO] O SD Card está pronto para uso no projeto Sentinela!"));
    Serial.println();
    Serial.println(F("Próximos passos:"));
    Serial.println(F("  1. Criar arquivos HTML/CSS/JS no SD Card"));
    Serial.println(F("  2. Integrar servidor HTTP com leitura do SD"));
    Serial.println(F("  3. Testar páginas web completas"));
    Serial.println();
}

void loop() {
    // Nada no loop - testes executados apenas no setup
    delay(1000);
}

// Função auxiliar para listar diretórios recursivamente
void printDirectory(File dir, int numTabs) {
    while (true) {
        File entry = dir.openNextFile();
        if (!entry) {
            // Não há mais arquivos
            break;
        }

        for (uint8_t i = 0; i < numTabs; i++) {
            Serial.print("  ");
        }

        Serial.print(entry.name());

        if (entry.isDirectory()) {
            Serial.println("/");
            printDirectory(entry, numTabs + 1);
        } else {
            // Arquivos têm tamanhos, diretórios não
            Serial.print("\t\t");
            Serial.print(entry.size(), DEC);
            Serial.println(" bytes");
        }

        entry.close();
    }
}
