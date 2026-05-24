# Jogo Dino — LCD 16x2 I2C no STM32F103C8

Implementação do clássico jogo do dinossauro para display LCD 16x2 com backpack I2C, rodando em um STM32F103C8 (Blue Pill) com framework Arduino via PlatformIO.

---

## Pinagem

### Display LCD 16x2 + Backpack I2C (PCF8574)

| Backpack | STM32F103C8 | Descrição       |
|----------|-------------|-----------------|
| VCC      | 5V          | Alimentação     |
| GND      | GND         | Terra           |
| SDA      | **PB7**     | I2C1 — Dados    |
| SCL      | **PB6**     | I2C1 — Clock    |

> **Endereço I2C**: detectado automaticamente por scan. Tipicamente `0x27` (PCF8574) ou `0x3F` (PCF8574A).  
> **Contraste**: ajuste o potenciômetro azul no backpack até o texto aparecer.

### Botão de Pulo

| Componente | STM32F103C8 | Descrição                     |
|------------|-------------|-------------------------------|
| Botão      | **PB0**     | Pulo do dinossauro (HIGH = pular) |
| Botão      | GND         | Outro terminal do botão       |

> O pull-down interno do STM32 está ativado em software (`INPUT_PULLDOWN`). **Não é necessário resistor externo.**

---

## Esquema de Ligação

```
STM32F103C8 (Blue Pill)
┌─────────────────────┐
│                     │
│  PB6 ───────────── SCL ──┐
│  PB7 ───────────── SDA ──┤  LCD 16x2
│  5V  ───────────── VCC ──┤  + Backpack I2C
│  GND ───────────── GND ──┘
│                     │
│  PB0 ──── [BOTÃO] ── GND
│                     │
└─────────────────────┘
```

---

## Como Jogar

| Ação             | Controle         |
|------------------|------------------|
| **Pular**        | Pressionar PB0   |
| **Reiniciar**    | Automático após 10 s do Game Over |

- O dinossauro está fixo na coluna 1
- Os cactos aparecem na direita e se movem para a esquerda
- Desvie pulando no momento certo
- Ocasionalmente aparece um **segundo cacto** logo atrás do primeiro
- A velocidade aumenta a cada cacto desviado

### Layout do Display

```
┌────────────────┐
│ D              │  ← dinossauro pulando (linha 0)
│  D  ▐█▌   ▐█▌ │  ← dinossauro no chão + cactos (linha 1)
└────────────────┘
Cols 13-15: pontuação atual
```

### Tela de Game Over

```
┌────────────────┐
│      GAME OVER!│  ← animação deslizando da esquerda para direita
│SC:12  REC:47   │  ← pontuação da partida e recorde histórico
└────────────────┘
```

---

## Recorde (Record)

O recorde é salvo na **Flash emulada** (EEPROM emulada via STM32duino) e persiste após desligar o hardware. É atualizado automaticamente quando a pontuação atual supera o recorde anterior.

Para **zerar o recorde**, recompile e grave com a função `EEPROM.put(0, 0)` no setup, ou use o PlatformIO para apagar a Flash.

---

## Parâmetros Configuráveis

Edite as constantes no topo de `src/main.cpp`:

| Constante         | Padrão | Descrição                                   |
|-------------------|--------|---------------------------------------------|
| `SPEED_INICIAL`   | 300 ms | Velocidade inicial do jogo (ms por tick)    |
| `SPEED_MINIMA`    | 120 ms | Velocidade máxima (limite mínimo de delay)  |
| `SPEED_STEP`      | 10 ms  | Redução de velocidade a cada cacto desviado |
| `JUMP_DURATION`   | 4      | Ticks que o dino permanece no ar            |
| `CACTO2_CHANCE`   | 50     | Probabilidade (%) de surgir 2º cacto        |
| `CACTO2_SPAWN_COL`| 8      | Coluna do cacto 1 ao disparar spawn do 2º   |

---

## Build e Flash

Pré-requisito: [PlatformIO](https://platformio.org/) instalado.

```bash
# Compilar
platformio run

# Compilar e gravar via ST-Link
platformio run --target upload
```

Ou use as tarefas do VS Code: **Build STM** / **Flash STM**.

---

## Hardware Necessário

| Componente             | Quantidade |
|------------------------|------------|
| STM32F103C8 (Blue Pill)| 1          |
| ST-Link V2             | 1          |
| LCD 16x2 + backpack I2C| 1          |
| Botão táctil (push)    | 1          |
| Cabo jumper            | 6          |
