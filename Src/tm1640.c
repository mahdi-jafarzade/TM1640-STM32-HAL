/**
 * @file    tm1640.c
 * @brief   STM32 HAL driver for the Titan Micro TM1640 (bit-banged 2-wire bus)
 *
 * Bus protocol (datasheet V1.0):
 *  - START : DIN falls while SCLK is high
 *  - DATA  : DIN changes while SCLK is low, the chip samples on the SCLK
 *            rising edge, 8 bits per byte, LSB first, no ACK
 *  - END   : DIN rises while SCLK is high
 *  - A frame is START, byte(s), END. Typical update:
 *        [0x40] [0xC0|addr, d0, d1 ...] [0x88|brightness]
 */
#include "tm1640.h"
#include <string.h>

/* ========================================================================== */
/* Microsecond delay                                                          */
/* ========================================================================== */
#if TM1640_DELAY_MODE == TM1640_DELAY_AUTO
#  undef  TM1640_DELAY_MODE
#  if defined(__CORTEX_M) && (__CORTEX_M >= 3U)
#    define TM1640_DELAY_MODE TM1640_DELAY_DWT
#  else
#    define TM1640_DELAY_MODE TM1640_DELAY_SYSTICK
#  endif
#endif

#if TM1640_DELAY_MODE == TM1640_DELAY_DWT

static uint32_t s_ticks_per_us = 1U;

static void tm1640_delay_init(void)
{
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
#if defined(__CORTEX_M) && (__CORTEX_M == 7U)
    DWT->LAR = 0xC5ACCE55U;                 /* unlock DWT on Cortex-M7 */
#endif
    if ((DWT->CTRL & DWT_CTRL_CYCCNTENA_Msk) == 0U) {
        DWT->CYCCNT = 0U;
        DWT->CTRL  |= DWT_CTRL_CYCCNTENA_Msk;
    }
    s_ticks_per_us = SystemCoreClock / 1000000U;
    if (s_ticks_per_us == 0U) { s_ticks_per_us = 1U; }
}

void TM1640_DelayUs(uint32_t us)
{
    const uint32_t start = DWT->CYCCNT;
    const uint32_t total = us * s_ticks_per_us;
    while ((DWT->CYCCNT - start) < total) { }
}

#elif TM1640_DELAY_MODE == TM1640_DELAY_SYSTICK

static uint32_t s_ticks_per_us = 1U;

static void tm1640_delay_init(void)
{
    s_ticks_per_us = SystemCoreClock / 1000000U;
    if (s_ticks_per_us == 0U) { s_ticks_per_us = 1U; }
}

/* SysTick is already running for HAL_Delay(); we only read its down-counter. */
void TM1640_DelayUs(uint32_t us)
{
    const uint32_t total  = us * s_ticks_per_us;
    const uint32_t reload = SysTick->LOAD + 1U;
    uint32_t prev    = SysTick->VAL;
    uint32_t elapsed = 0U;

    while (elapsed < total) {
        const uint32_t cur = SysTick->VAL;
        elapsed += (prev >= cur) ? (prev - cur) : (prev + reload - cur);
        prev = cur;
    }
}

#else /* TM1640_DELAY_CUSTOM: the application provides TM1640_DelayUs() */

static void tm1640_delay_init(void) { }

#endif

/* ========================================================================== */
/* Low level bus                                                              */
/* ========================================================================== */
#if TM1640_FAST_GPIO
#  define PIN_SET(port, pin)    ((port)->BSRR = (uint32_t)(pin))
#  define PIN_RESET(port, pin)  ((port)->BSRR = (uint32_t)(pin) << 16U)
#else
#  define PIN_SET(port, pin)    HAL_GPIO_WritePin((port), (pin), GPIO_PIN_SET)
#  define PIN_RESET(port, pin)  HAL_GPIO_WritePin((port), (pin), GPIO_PIN_RESET)
#endif

#define DIN_HIGH(h)  PIN_SET((h)->din_port, (h)->din_pin)
#define DIN_LOW(h)   PIN_RESET((h)->din_port, (h)->din_pin)
#define CLK_HIGH(h)  PIN_SET((h)->clk_port, (h)->clk_pin)
#define CLK_LOW(h)   PIN_RESET((h)->clk_port, (h)->clk_pin)
#define T()          TM1640_DelayUs(TM1640_HALF_PERIOD_US)

static void bus_start(TM1640_HandleTypeDef *h)
{
    DIN_HIGH(h);
    CLK_HIGH(h);
    T();
    DIN_LOW(h);              /* DIN falling while SCLK high = START */
    T();
    CLK_LOW(h);
    T();
}

static void bus_end(TM1640_HandleTypeDef *h)
{
    CLK_LOW(h);
    DIN_LOW(h);
    T();
    CLK_HIGH(h);
    T();
    DIN_HIGH(h);             /* DIN rising while SCLK high = END */
    T();
}

static void bus_write_byte(TM1640_HandleTypeDef *h, uint8_t data)
{
    for (uint8_t i = 0U; i < 8U; i++) {
        CLK_LOW(h);
        if ((data & 0x01U) != 0U) { DIN_HIGH(h); } else { DIN_LOW(h); }
        T();                 /* data setup */
        CLK_HIGH(h);         /* chip samples DIN here */
        T();
        data >>= 1;          /* LSB first */
    }
    CLK_LOW(h);
}

static void bus_command(TM1640_HandleTypeDef *h, uint8_t cmd)
{
    bus_start(h);
    bus_write_byte(h, cmd);
    bus_end(h);
}

/* ========================================================================== */
/* Seven-segment font (a=bit0 ... g=bit6, dp=bit7)                            */
/* ========================================================================== */
static const uint8_t font_hex[16] = {
    0x3FU, 0x06U, 0x5BU, 0x4FU, 0x66U, 0x6DU, 0x7DU, 0x07U,   /* 0 1 2 3 4 5 6 7 */
    0x7FU, 0x6FU, 0x77U, 0x7CU, 0x39U, 0x5EU, 0x79U, 0x71U    /* 8 9 A b C d E F */
};

uint8_t TM1640_CharToSeg(char c)
{
    if (c >= '0' && c <= '9') { return font_hex[c - '0']; }

    switch (c) {
    case ' ': return 0x00U;
    case '-': return TM1640_SEG_G;
    case '_': return TM1640_SEG_D;
    case '=': return (uint8_t)(TM1640_SEG_D | TM1640_SEG_G);
    case '*': return 0x63U;                              /* degree sign */
    case 'A': case 'a': return 0x77U;
    case 'B': case 'b': return 0x7CU;
    case 'C':           return 0x39U;
    case 'c':           return 0x58U;
    case 'D': case 'd': return 0x5EU;
    case 'E': case 'e': return 0x79U;
    case 'F': case 'f': return 0x71U;
    case 'G': case 'g': return 0x3DU;
    case 'H':           return 0x76U;
    case 'h':           return 0x74U;
    case 'I': case 'i': return 0x06U;
    case 'J': case 'j': return 0x1EU;
    case 'L': case 'l': return 0x38U;
    case 'N': case 'n': return 0x54U;
    case 'O':           return 0x3FU;
    case 'o':           return 0x5CU;
    case 'P': case 'p': return 0x73U;
    case 'Q': case 'q': return 0x67U;
    case 'R': case 'r': return 0x50U;
    case 'S': case 's': return 0x6DU;
    case 'T': case 't': return 0x78U;
    case 'U':           return 0x3EU;
    case 'u':           return 0x1CU;
    case 'Y': case 'y': return 0x6EU;
    case 'Z': case 'z': return 0x5BU;
    default:            return 0x00U;
    }
}

/* ========================================================================== */
/* Public API                                                                 */
/* ========================================================================== */
TM1640_Status_t TM1640_Init(TM1640_HandleTypeDef *h,
                            GPIO_TypeDef *din_port, uint16_t din_pin,
                            GPIO_TypeDef *clk_port, uint16_t clk_pin,
                            uint8_t brightness)
{
    if (h == NULL || din_port == NULL || clk_port == NULL) { return TM1640_ERR_PARAM; }

    h->din_port   = din_port;
    h->din_pin    = din_pin;
    h->clk_port   = clk_port;
    h->clk_pin    = clk_pin;
    h->brightness = (brightness > TM1640_BRIGHTNESS_MAX) ? TM1640_BRIGHTNESS_MAX : brightness;
    h->display_on = 0U;
    memset(h->buf, 0, sizeof(h->buf));

    tm1640_delay_init();

    DIN_HIGH(h);             /* bus idle: both lines high */
    CLK_HIGH(h);
    TM1640_DelayUs(1000U);   /* let the chip finish its power-on reset */

    TM1640_Status_t st = TM1640_Update(h);       /* clears the display RAM */
    if (st != TM1640_OK) { return st; }
    return TM1640_DisplayOn(h);
}

TM1640_Status_t TM1640_SetBrightness(TM1640_HandleTypeDef *h, uint8_t brightness)
{
    if (h == NULL) { return TM1640_ERR_PARAM; }
    h->brightness = (brightness > TM1640_BRIGHTNESS_MAX) ? TM1640_BRIGHTNESS_MAX : brightness;
    if (h->display_on != 0U) {
        bus_command(h, (uint8_t)(TM1640_CMD_DISPLAY_ON | h->brightness));
    }
    return TM1640_OK;
}

TM1640_Status_t TM1640_DisplayOn(TM1640_HandleTypeDef *h)
{
    if (h == NULL) { return TM1640_ERR_PARAM; }
    h->display_on = 1U;
    bus_command(h, (uint8_t)(TM1640_CMD_DISPLAY_ON | h->brightness));
    return TM1640_OK;
}

TM1640_Status_t TM1640_DisplayOff(TM1640_HandleTypeDef *h)
{
    if (h == NULL) { return TM1640_ERR_PARAM; }
    h->display_on = 0U;
    bus_command(h, (uint8_t)(TM1640_CMD_DISPLAY_OFF | h->brightness));
    return TM1640_OK;
}

TM1640_Status_t TM1640_WriteBuffer(TM1640_HandleTypeDef *h, uint8_t addr,
                                   const uint8_t *data, uint8_t len)
{
    if (h == NULL || data == NULL || len == 0U ||
        addr >= TM1640_GRID_COUNT ||
        ((uint16_t)addr + len) > TM1640_GRID_COUNT) {
        return TM1640_ERR_PARAM;
    }

    for (uint8_t i = 0U; i < len; i++) { h->buf[addr + i] = data[i]; }

    bus_command(h, TM1640_CMD_DATA_AUTO_INC);        /* frame 1: data command   */

    bus_start(h);                                     /* frame 2: address + data */
    bus_write_byte(h, (uint8_t)(TM1640_CMD_ADDR | addr));
    for (uint8_t i = 0U; i < len; i++) { bus_write_byte(h, data[i]); }
    bus_end(h);

    return TM1640_OK;
}

TM1640_Status_t TM1640_WriteByte(TM1640_HandleTypeDef *h, uint8_t addr, uint8_t data)
{
    return TM1640_WriteBuffer(h, addr, &data, 1U);
}

TM1640_Status_t TM1640_Update(TM1640_HandleTypeDef *h)
{
    if (h == NULL) { return TM1640_ERR_PARAM; }
    return TM1640_WriteBuffer(h, 0U, h->buf, TM1640_GRID_COUNT);
}

TM1640_Status_t TM1640_Clear(TM1640_HandleTypeDef *h)
{
    if (h == NULL) { return TM1640_ERR_PARAM; }
    memset(h->buf, 0x00, sizeof(h->buf));
    return TM1640_Update(h);
}

TM1640_Status_t TM1640_Fill(TM1640_HandleTypeDef *h)
{
    if (h == NULL) { return TM1640_ERR_PARAM; }
    memset(h->buf, 0xFF, sizeof(h->buf));
    return TM1640_Update(h);
}

TM1640_Status_t TM1640_SetPixel(TM1640_HandleTypeDef *h, uint8_t grid, uint8_t seg, uint8_t on)
{
    if (h == NULL || grid >= TM1640_GRID_COUNT || seg > 7U) { return TM1640_ERR_PARAM; }
    if (on != 0U) { h->buf[grid] |= (uint8_t)(1U << seg); }
    else          { h->buf[grid] &= (uint8_t)~(1U << seg); }
    return TM1640_OK;
}

/* ========================================================================== */
/* 7-segment helpers                                                          */
/* ========================================================================== */
TM1640_Status_t TM1640_WriteDigit(TM1640_HandleTypeDef *h, uint8_t pos, uint8_t digit, uint8_t dot)
{
    if (digit > 15U) { return TM1640_ERR_PARAM; }
    uint8_t seg = font_hex[digit];
    if (dot != 0U) { seg |= TM1640_SEG_DP; }
    return TM1640_WriteByte(h, pos, seg);
}

TM1640_Status_t TM1640_PrintString(TM1640_HandleTypeDef *h, uint8_t pos, const char *str)
{
    if (h == NULL || str == NULL || pos >= TM1640_GRID_COUNT) { return TM1640_ERR_PARAM; }

    uint8_t out[TM1640_GRID_COUNT];
    uint8_t n = 0U;
    const uint8_t room = (uint8_t)(TM1640_GRID_COUNT - pos);

    for (; *str != '\0'; ++str) {
        if (*str == '.' && n > 0U && (out[n - 1U] & TM1640_SEG_DP) == 0U) {
            out[n - 1U] |= TM1640_SEG_DP;            /* merge dot into previous digit */
            continue;
        }
        if (n >= room) { break; }
        out[n++] = (*str == '.') ? TM1640_SEG_DP : TM1640_CharToSeg(*str);
    }

    if (n == 0U) { return TM1640_OK; }
    return TM1640_WriteBuffer(h, pos, out, n);
}

TM1640_Status_t TM1640_PrintFixed(TM1640_HandleTypeDef *h, uint8_t pos, uint8_t width,
                                  int32_t value, uint8_t decimals)
{
    if (h == NULL || width == 0U || decimals > 9U ||
        ((uint16_t)pos + width) > TM1640_GRID_COUNT) {
        return TM1640_ERR_PARAM;
    }

    uint8_t  out[TM1640_GRID_COUNT];
    uint32_t mag   = (value < 0) ? (0U - (uint32_t)value) : (uint32_t)value;
    int16_t  idx   = (int16_t)width - 1;
    uint8_t  ndig  = 0U;
    uint8_t  fits  = 1U;

    memset(out, 0, width);

    do {                                              /* digits, right to left */
        if (idx < 0) { fits = 0U; break; }
        uint8_t seg = font_hex[mag % 10U];
        if (decimals > 0U && ndig == decimals) { seg |= TM1640_SEG_DP; }   /* dp on units digit */
        out[idx--] = seg;
        mag /= 10U;
        ndig++;
    } while (mag > 0U || ndig <= decimals);

    if (fits != 0U && value < 0) {
        if (idx < 0) { fits = 0U; } else { out[idx] = TM1640_SEG_G; }      /* minus sign */
    }

    if (fits == 0U) { memset(out, TM1640_SEG_G, width); }                  /* "----" */

    const TM1640_Status_t st = TM1640_WriteBuffer(h, pos, out, width);
    if (st == TM1640_OK && fits == 0U) { return TM1640_ERR_RANGE; }
    return st;
}

TM1640_Status_t TM1640_PrintInt(TM1640_HandleTypeDef *h, uint8_t pos, uint8_t width, int32_t value)
{
    return TM1640_PrintFixed(h, pos, width, value, 0U);
}
