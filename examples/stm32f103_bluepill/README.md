# Example · STM32F103C8T6 "Blue Pill"

A demo that shows text, a counter, a fixed-point value, a lamp test and a brightness sweep on a TM1640 display
with up to 8 digits (grids 0–7).

## Wiring

| TM1640 | Blue Pill |
|---|---|
| VDD | 5 V |
| VSS | GND |
| DIN | PB6 (+ 4.7 kΩ pull-up to 5 V) |
| SCLK | PB7 (+ 4.7 kΩ pull-up to 5 V) |

PB6 and PB7 are 5 V tolerant ("FT") on the F103. Before choosing other pins for an open-drain output with a 5 V
pull-up, check the "FT" column in the STM32F103 datasheet pin table (e.g. PA0–PA7, PB0, PB1 and PC13–PC15 are
not 5 V tolerant).

## CubeMX

1. Pin **PB6** → `GPIO_Output`, user label `TM1640_DIN`
2. Pin **PB7** → `GPIO_Output`, user label `TM1640_CLK`
3. For both pins (System Core → GPIO):
   - GPIO output level: **High**
   - GPIO mode: **Output Open Drain**
   - Pull-up/Pull-down: **No pull-up and no pull-down**
   - Maximum output speed: **High**
4. Generate the code, copy `tm1640.c` into `Core/Src`, and `tm1640.h` + `tm1640_conf.h` into `Core/Inc`.
5. Paste the code from [`main_snippet.c`](main_snippet.c) into the matching `USER CODE` sections of `main.c`.

The F103 is a Cortex-M3, so the driver uses the DWT counter for its microsecond delay (nothing to configure).
