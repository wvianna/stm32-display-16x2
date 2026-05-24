/**
 * Jogo Dino — Display LCD 16x2 I2C — STM32F103C8
 *
 * Botão pulo : PB0 (INPUT_PULLDOWN, HIGH = pular)
 * Pinos I2C1 : PB6 = SCL, PB7 = SDA
 *
 * Layout:
 *   Linha 0: [col 1: dino pulando]  ...  [cols 13-15: score]
 *   Linha 1: [col 1: dino no chão]  [col X → ←: cacto]
 */

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <EEPROM.h>
#include <stdio.h>

// ── Constantes ────────────────────────────────────────
#define PIN_BOTAO      PB0
#define LCD_COLS       16
#define LCD_ROWS       2
#define ID_DINO        0
#define ID_CACTO       1
#define SPEED_INICIAL  300UL   // ms por tick
#define SPEED_MINIMA   120UL
#define SPEED_STEP     10UL
#define JUMP_DURATION     4     // ticks que o dino permanece no ar
#define EEPROM_ADDR       0     // endereço Flash emulada para o record (ocupa 4 bytes)
#define CACTO2_SPAWN_COL  8     // col do cacto 1 em que o cacto 2 pode aparecer
#define CACTO2_CHANCE     50    // probabilidade (%) de spawnar o 2º cacto

// ── Custom Characters (5×8 pixels) ───────────────────
// Slot 0: Dinossauro (perfil lateral)
uint8_t DINO_CHAR[8] = {
    0b00110,  // . . 1 1 .   cabeça topo
    0b01111,  // . 1 1 1 1   cabeça
    0b11100,  // 1 1 1 . .   corpo
    0b01110,  // . 1 1 1 .   barriga
    0b01010,  // . 1 . 1 .   pernas
    0b01010,  // . 1 . 1 .   pernas
    0b00000,
    0b00000
};

// Slot 1: Cacto
uint8_t CACTUS_CHAR[8] = {
    0b00100,  // . . 1 . .   topo
    0b00100,  // . . 1 . .
    0b10101,  // 1 . 1 . 1   braços
    0b11111,  // 1 1 1 1 1   braços + tronco
    0b00100,  // . . 1 . .   tronco
    0b00100,  // . . 1 . .
    0b00100,  // . . 1 . .
    0b01110   // . 1 1 1 .   base
};

// ── Estado Global ─────────────────────────────────────
LiquidCrystal_I2C* lcd  = nullptr;
int           colunaCacto  = 15;
int           colunaCacto2 = -1;   // -1 = inativo
bool          cacto2Ativo   = false;
bool          cacto2Tentado = false; // evita múltiplos spawns por onda
int           score         = 0;
int           record        = 0;
bool          pulando       = false;
int           jumpTicks     = 0;    // ticks restantes de pulo
unsigned long gameSpeed     = SPEED_INICIAL;

// ── Funções Auxiliares ────────────────────────────────

// Carrega o record salvo na Flash emulada.
// Retorna 0 se o valor armazenado for inválido (ex: Flash virgem = 0xFFFF).
int loadRecord() {
    int val;
    EEPROM.get(EEPROM_ADDR, val);
    return (val >= 0 && val <= 9999) ? val : 0;
}

// Grava o record na Flash emulada apenas se o score atual for maior.
void saveRecord() {
    if (score > record) {
        record = score;
        EEPROM.put(EEPROM_ADDR, record);
    }
}

// Varre o barramento I2C; retorna o primeiro endereço encontrado
// ou 0x27 como fallback.
uint8_t scanI2C() {
    for (uint8_t addr = 0x01; addr < 0x7F; addr++) {
        Wire.beginTransmission(addr);
        if (Wire.endTransmission() == 0) return addr;
    }
    return 0x27;
}

// Apaga col 1 nas duas linhas e redesenha o dino na linha correta.
void renderDino() {
    lcd->setCursor(1, 0);
    lcd->print(" ");
    lcd->setCursor(1, 1);
    lcd->print(" ");
    lcd->setCursor(1, pulando ? 0 : 1);
    lcd->write(byte(ID_DINO));
}

// Move o cacto 1 uma coluna para a esquerda.
// Ao resetar: incrementa score, aumenta velocidade.
// Na col CACTO2_SPAWN_COL: tenta spawnar o cacto 2 aleatoriamente.
void renderCacto() {
    lcd->setCursor(colunaCacto, 1);
    lcd->print(" ");          // apaga posição anterior

    colunaCacto--;
    if (colunaCacto < 0) {
        colunaCacto = 15;
        score++;
        if (gameSpeed > SPEED_MINIMA) gameSpeed -= SPEED_STEP;
        // Libera novo spawn apenas quando cacto2 já saiu da tela
        if (!cacto2Ativo) cacto2Tentado = false;
    }

    // Tenta spawnar cacto2 quando cacto1 está na col de spawn
    if (colunaCacto == CACTO2_SPAWN_COL && !cacto2Tentado && !cacto2Ativo) {
        cacto2Tentado = true;
        if (random(100) < CACTO2_CHANCE) {
            colunaCacto2 = 15;
            cacto2Ativo  = true;
        }
    }

    lcd->setCursor(colunaCacto, 1);
    lcd->write(byte(ID_CACTO));
}

// Move o cacto 2 (quando ativo) uma coluna para a esquerda.
void renderCacto2() {
    if (!cacto2Ativo) return;

    lcd->setCursor(colunaCacto2, 1);
    lcd->print(" ");          // apaga posição anterior

    colunaCacto2--;
    if (colunaCacto2 < 0) {
        cacto2Ativo   = false;
        cacto2Tentado = false;  // libera próximo ciclo
        return;
    }

    lcd->setCursor(colunaCacto2, 1);
    lcd->write(byte(ID_CACTO));
}

// Exibe o placar no canto superior direito (cols 13-15, linha 0).
void renderScore() {
    lcd->setCursor(13, 0);
    char buf[4];
    snprintf(buf, sizeof(buf), "%3d", score > 999 ? 999 : score);
    lcd->print(buf);
}

// Retorna true se qualquer cacto estiver na coluna do dino
// enquanto o dino está no chão.
bool checkCollision() {
    if (colunaCacto == 1 && !pulando) return true;
    if (cacto2Ativo && colunaCacto2 == 1 && !pulando) return true;
    return false;
}

// Exibe a tela de fim de jogo por 10 s e reinicia por hardware.
void gameOver() {
    saveRecord();

    lcd->clear();

    // Animação: "GAME OVER!" corre da esquerda para a direita na linha 0.
    // Parte de col 0 e desliza até a col 6 (borda direita), 7 frames × 100 ms.
    const char* goText = "GAME OVER!";
    const int   goLen  = 10;
    for (int pos = 0; pos <= (LCD_COLS - goLen); pos++) {
        lcd->setCursor(0, 0);
        for (int i = 0; i < pos; i++)                    lcd->print(" ");
        lcd->print(goText);
        for (int i = 0; i < (LCD_COLS - pos - goLen); i++) lcd->print(" ");
        delay(100);
    }

    // Linha 1: placar e record
    char buf[17];
    snprintf(buf, sizeof(buf), "SC:%-3d REC:%-3d", score > 999 ? 999 : score,
                                                    record > 999 ? 999 : record);
    lcd->setCursor(0, 1);
    lcd->print(buf);

    delay(10000);
    NVIC_SystemReset();
}

// ── Setup ─────────────────────────────────────────────
void setup() {
    delay(500);  // estabilização de alimentação

    Wire.setSDA(PB7);
    Wire.setSCL(PB6);
    Wire.begin();
    delay(100);

    uint8_t addr = scanI2C();
    lcd = new LiquidCrystal_I2C(addr, LCD_COLS, LCD_ROWS);
    lcd->init();
    delay(50);
    lcd->backlight();

    lcd->createChar(ID_DINO,  DINO_CHAR);
    lcd->createChar(ID_CACTO, CACTUS_CHAR);

    pinMode(PIN_BOTAO, INPUT_PULLDOWN);

    // Seed com leitura de pino flutuante para aleatoriedade
    randomSeed(analogRead(PA0) ^ micros());

    record = loadRecord();

    // Desenho inicial — dino no chão, cacto à direita, placar "  0"
    lcd->clear();
    lcd->setCursor(1, 1);
    lcd->write(byte(ID_DINO));
    lcd->setCursor(colunaCacto, 1);
    lcd->write(byte(ID_CACTO));
    renderScore();
}

// ── Loop (tick do jogo) ───────────────────────────────
void loop() {
    bool botao = (digitalRead(PIN_BOTAO) == HIGH);

    // Inicia pulo apenas ao pressionar (borda de subida) quando no chão
    if (botao && !pulando && jumpTicks == 0) {
        jumpTicks = JUMP_DURATION;
    }

    // Gerencia duração do pulo
    if (jumpTicks > 0) {
        pulando = true;
        jumpTicks--;
    } else {
        pulando = false;
    }

    renderDino();
    renderCacto();
    renderCacto2();
    renderScore();

    if (checkCollision()) {
        gameOver();
    }

    delay(gameSpeed);
}
