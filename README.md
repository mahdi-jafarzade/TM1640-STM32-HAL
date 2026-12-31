# TM1640 · STM32 HAL driver

[![License: MIT](https://img.shields.io/badge/license-MIT-blue.svg)](LICENSE)
![Platform](https://img.shields.io/badge/platform-STM32%20HAL-03234b)
![Language](https://img.shields.io/badge/language-C99-lightgrey)

A small, dependency-free driver for the **Titan Micro TM1640** LED driver (16 grids × 8 segments, common-cathode).
Two GPIO pins, no SPI/I²C peripheral, works on every STM32 family that ships the HAL.

> Tested on **STM32F103C8T6** (Blue Pill).

```c
TM1640_Init(&disp, TM1640_DIN_GPIO_Port, TM1640_DIN_Pin, TM1640_CLK_GPIO_Port, TM1640_CLK_Pin, 3);
TM1640_PrintFixed(&disp, 0, 4, 255, 1);      /* shows  25.5 */
TM1640_PrintString(&disp, 0, "HELLO");
```

## Features

- Bit-banged 2-wire bus, protocol and timing follow the datasheet (V1.0)
- Up to **16 digits** or 128 individual LEDs, with a **shadow buffer** (`SetPixel` → one `Update`)
- 7-segment helpers: hex digits, signed integers, **fixed-point numbers** (`255, 1` → `25.5`), text and a built-in font
- 8 brightness levels, display on/off
- Every function returns a status code, no globals, no dynamic memory
- Microsecond delay picked automatically: **DWT** (Cortex-M3/M4/M7/M33) or **SysTick** (Cortex-M0/M0+, e.g. STM32G0)

## Hardware

| | |
|---|---|
| Supply | 5 V ± 10 % |
| Logic input high | ≥ 0.7 × VDD (= 3.5 V at 5 V) |
| Bus | DIN + SCLK, up to 1 MHz, LSB first, no ACK |
| Outputs | 8 segment lines (anodes) × 16 grid lines (cathodes) |
| Displays | **common-cathode only** |
| Brightness | 8 steps: 1/16 · 2/16 · 4/16 · 10/16 · 11/16 · 12/16 · 13/16 · 14/16 |

### Reference circuit

![TM1640 reference circuit with four 4-digit common-cathode displays](docs/schematic.png)

The circuit drives four 4-digit common-cathode displays (5641AS), i.e. **16 digits**:

| Grid (`pos` in the API) | Display | Digits |
|---|---|---|
| GRID1 – GRID4 (`0` – `3`) | D1 | CC1-1 … CC1-4 |
| GRID5 – GRID8 (`4` – `7`) | D2 | CC2-1 … CC2-4 |
| GRID9 – GRID12 (`8` – `11`) | D3 | CC3-1 … CC3-4 |
| GRID13 – GRID16 (`12` – `15`) | D4 | CC4-1 … CC4-4 |

Segments: `SEG1 = A … SEG7 = G`, `SEG8 = DP` (the same order the built-in font uses).
If you only have one 4-digit display, wire it to GRID1 – GRID4 and use `pos = 0` and `width = 4`.

### Wiring to the MCU

| TM1640 | MCU | Note |
|---|---|---|
| VDD | 5 V | 100 nF + 10 µF close to the chip |
| GND | GND | common ground with the MCU |
| DIN | any GPIO | 10 kΩ pull-up to 5 V |
| SCLK | any GPIO | 10 kΩ pull-up to 5 V |

**3.3 V MCUs.** The chip needs `VIH ≥ 0.7·VDD = 3.5 V`, a 3.3 V push-pull output is slightly below that.
Two clean options:

1. **Open-drain + pull-ups to 5 V** (as in the schematic). Use pins that are 5 V tolerant ("FT" in the MCU datasheet).
   With 10 kΩ keep `TM1640_HALF_PERIOD_US` at 2 or more; 4.7 kΩ gives faster edges.
2. A level shifter / buffer such as a 74HCT125 (powered from 5 V), pins stay push-pull.

The chip never drives DIN or SCLK, so no level shifting is needed in the other direction.

## Installation

1. Copy `Inc/tm1640.h`, `Inc/tm1640_conf.h` and `Src/tm1640.c` into your project (or add this repo as a submodule).
2. Add the `Inc` folder to your include path.
3. Configure the two pins in CubeMX (see below) and call `TM1640_Init()`.

`tm1640_conf.h` includes `main.h`, which CubeMX generates and which pulls in the right `stm32xxxx_hal.h`.
If your project has no `main.h`, change that one include.

### CubeMX settings for the two pins

| Setting | Value |
|---|---|
| GPIO mode | Output Open Drain (with external pull-ups) – or Output Push Pull behind a level shifter |
| Pull-up / Pull-down | No pull |
| Output level | **High** |
| Maximum output speed | High / Very High |
| User label | `TM1640_DIN`, `TM1640_CLK` (generates `TM1640_DIN_GPIO_Port`, `TM1640_DIN_Pin`, …) |

## Quick start

```c
#include "tm1640.h"

static TM1640_HandleTypeDef disp;

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    MX_GPIO_Init();

    TM1640_Init(&disp, TM1640_DIN_GPIO_Port, TM1640_DIN_Pin,
                       TM1640_CLK_GPIO_Port, TM1640_CLK_Pin, 3);

    TM1640_PrintString(&disp, 0, "HELLO");
    HAL_Delay(1000);

    for (;;) {
        static int32_t t = 0;
        TM1640_PrintFixed(&disp, 0, 4, t++, 1);   /* 0.0, 0.1, 0.2 ... */
        HAL_Delay(100);
    }
}
```

A complete example for the STM32F103 "Blue Pill" is in [`examples/stm32f103_bluepill`](examples/stm32f103_bluepill).

## API

All functions return `TM1640_Status_t`: `TM1640_OK`, `TM1640_ERR_PARAM` (NULL / out of range) or
`TM1640_ERR_RANGE` (number does not fit, dashes were shown).

| Function | Description |
|---|---|
| `TM1640_Init(h, din_port, din_pin, clk_port, clk_pin, brightness)` | Bind pins, clear, display on |
| `TM1640_SetBrightness(h, 0..7)` | Brightness, applied immediately if the display is on |
| `TM1640_DisplayOn(h)` / `TM1640_DisplayOff(h)` | Switch the output stage, RAM is kept |
| `TM1640_WriteByte(h, addr, data)` | One grid (8 segments), `addr` = 0..15 |
| `TM1640_WriteBuffer(h, addr, data, len)` | Several grids in a single transfer |
| `TM1640_Clear(h)` / `TM1640_Fill(h)` | All off / all on (lamp test) |
| `TM1640_SetPixel(h, grid, seg, on)` + `TM1640_Update(h)` | Edit the shadow buffer, push it once |
| `TM1640_WriteDigit(h, pos, 0..15, dot)` | One hex digit |
| `TM1640_PrintInt(h, pos, width, value)` | Signed integer, right aligned |
| `TM1640_PrintFixed(h, pos, width, value, decimals)` | Fixed point, `(255, 1)` → `25.5`, `(-5, 2)` → `-0.05` |
| `TM1640_PrintString(h, pos, "text")` | Text, `.` is merged into the previous digit, `*` is the degree sign |
| `TM1640_CharToSeg(c)` | Segment pattern for one character |

`pos` is the first grid (0-based) and `width` the number of digits used. Digits are **not** reordered:
grid 0 is the leftmost digit only if your PCB is wired that way (see *Troubleshooting*).

### Segment bit order

```
bit0 = a   bit1 = b   bit2 = c   bit3 = d   bit4 = e   bit5 = f   bit6 = g   bit7 = dp
   SEG1       SEG2       SEG3       SEG4       SEG5       SEG6       SEG7       SEG8
```

This matches the reference circuit above. If your board connects the segments in a different order,
remap them in `TM1640_CharToSeg()` / `font_hex[]` or write raw bytes with `TM1640_WriteByte()`.

### Brightness

| Value | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 |
|---|---|---|---|---|---|---|---|---|
| Duty | 1/16 | 2/16 | 4/16 | 10/16 | 11/16 | 12/16 | 13/16 | 14/16 |

The steps are not linear: 0–2 are very dim, 3 and above are bright.

## Configuration (`tm1640_conf.h`)

Override in the file or with `-D` flags.

| Macro | Default | Meaning |
|---|---|---|
| `TM1640_DELAY_MODE` | `TM1640_DELAY_AUTO` | `AUTO`, `DWT`, `SYSTICK` or `CUSTOM` (you provide `void TM1640_DelayUs(uint32_t)`) |
| `TM1640_HALF_PERIOD_US` | `2U` | Half period of SCLK, 2 µs ≈ 250 kHz. Datasheet allows up to 1 MHz |
| `TM1640_FAST_GPIO` | `0` | `1` = write `BSRR` directly instead of `HAL_GPIO_WritePin()` |

### STM32G0 / Cortex-M0 / M0+ note

Cortex-M0 and M0+ cores (STM32G0, L0, F0 …) **have no DWT cycle counter**. With the default
`TM1640_DELAY_AUTO` the driver detects this and uses the **SysTick** down-counter instead, so nothing needs to be
changed. Requirements: SysTick must keep running (the default HAL tick does this), and `SystemCoreClock` must
be correct. If you move the HAL time base to another timer, SysTick still counts; if you stop it, define your own
`TM1640_DelayUs()` and set `TM1640_DELAY_MODE=TM1640_DELAY_CUSTOM`.

On a 64 MHz G0 the delay resolution is far below 1 µs, so the default 2 µs half period works as is.

## How it works

- **START**: DIN goes low while SCLK is high
- **Data**: DIN changes only while SCLK is low, the chip samples it on the SCLK rising edge, 8 bits per byte, LSB first
- **END**: DIN goes high while SCLK is high

An update is three frames: `0x40` (data command, auto-increment), `0xC0 | addr` followed by the data bytes,
and `0x88 | brightness` (display control). The driver sends the first two for every write; the brightness
frame only when it changes.

## Troubleshooting

| Symptom | Likely cause |
|---|---|
| Nothing lights up | VDD not 5 V, common-anode display (the TM1640 drives **common-cathode** only), DIN/SCLK swapped, no common ground |
| Random segments / flicker | 3.3 V push-pull straight into a 5 V chip, missing 100 nF / 10 µF, wires too long → raise `TM1640_HALF_PERIOD_US` |
| Digits in the wrong order | Grid ↔ digit wiring of your PCB; reverse the `pos` mapping in your code |
| Wrong segments lit | Segment wiring differs from the reference (`SEG1 = a … SEG8 = dp`), remap the font |
| Very dim | Brightness 0–2 (1/16 … 4/16); use 3 or higher |
| `CoreDebug` / `DWT` undeclared | Your core has no DWT (Cortex-M0/M0+): leave `TM1640_DELAY_MODE` on `AUTO` or set `TM1640_DELAY_SYSTICK` |

## License

[MIT](LICENSE). The protocol was implemented from the public TM1640 datasheet (Titan Micro Electronics, V1.0).
