/**
 * @file    tm1640.h
 * @brief   STM32 HAL driver for the Titan Micro TM1640 LED driver (16 GRID x 8 SEG).
 *
 * Two GPIO pins (DIN, SCLK) are bit-banged; no SPI/I2C peripheral is needed.
 * See README.md for wiring, level-shifting and CubeMX settings.
 */
#ifndef TM1640_H
#define TM1640_H

#ifdef __cplusplus
extern "C" {
#endif

#include "tm1640_conf.h"
#include <stdint.h>
#include <stddef.h>

#define TM1640_VERSION          "1.0.0"

/* ---------------------------------------------------------------------------
 * Chip constants (datasheet V1.0)
 * ------------------------------------------------------------------------- */
#define TM1640_CMD_DATA_AUTO_INC    0x40U   /**< data command: address auto +1      */
#define TM1640_CMD_DATA_FIXED       0x44U   /**< data command: fixed address        */
#define TM1640_CMD_ADDR             0xC0U   /**< address command, OR with 0x00..0x0F */
#define TM1640_CMD_DISPLAY_OFF      0x80U   /**< display control, OR with brightness */
#define TM1640_CMD_DISPLAY_ON       0x88U   /**< display control, OR with brightness */

#define TM1640_GRID_COUNT           16U     /**< GRID1..GRID16 = address 0x00..0x0F */
#define TM1640_BRIGHTNESS_MAX       7U      /**< 0..7 = 1/16 2/16 4/16 10/16 11/16 12/16 13/16 14/16 */

/* Segment bits of a 7-segment digit wired SEG1=a ... SEG7=g, SEG8=dp */
#define TM1640_SEG_A    0x01U
#define TM1640_SEG_B    0x02U
#define TM1640_SEG_C    0x04U
#define TM1640_SEG_D    0x08U
#define TM1640_SEG_E    0x10U
#define TM1640_SEG_F    0x20U
#define TM1640_SEG_G    0x40U
#define TM1640_SEG_DP   0x80U

/* ---------------------------------------------------------------------------
 * Types
 * ------------------------------------------------------------------------- */
typedef enum {
    TM1640_OK         = 0,   /**< success                                         */
    TM1640_ERR_PARAM  = 1,   /**< NULL pointer or argument out of range           */
    TM1640_ERR_RANGE  = 2    /**< value does not fit; dashes were displayed       */
} TM1640_Status_t;

typedef struct {
    GPIO_TypeDef *din_port;
    uint16_t      din_pin;
    GPIO_TypeDef *clk_port;
    uint16_t      clk_pin;

    uint8_t       brightness;                  /**< 0..7                          */
    uint8_t       display_on;                  /**< 0 / 1                         */
    uint8_t       buf[TM1640_GRID_COUNT];      /**< shadow copy of the chip RAM   */
} TM1640_HandleTypeDef;

/* ---------------------------------------------------------------------------
 * Setup / display control
 * ------------------------------------------------------------------------- */

/** Bind pins, clear the display and switch it on. brightness is clamped to 0..7. */
TM1640_Status_t TM1640_Init(TM1640_HandleTypeDef *h,
                            GPIO_TypeDef *din_port, uint16_t din_pin,
                            GPIO_TypeDef *clk_port, uint16_t clk_pin,
                            uint8_t brightness);

TM1640_Status_t TM1640_SetBrightness(TM1640_HandleTypeDef *h, uint8_t brightness);
TM1640_Status_t TM1640_DisplayOn(TM1640_HandleTypeDef *h);
TM1640_Status_t TM1640_DisplayOff(TM1640_HandleTypeDef *h);

/* ---------------------------------------------------------------------------
 * Raw access (one transfer, also updates the shadow buffer)
 * ------------------------------------------------------------------------- */

/** Write one byte (8 segments) to grid addr (0..15). */
TM1640_Status_t TM1640_WriteByte(TM1640_HandleTypeDef *h, uint8_t addr, uint8_t data);

/** Write len bytes starting at grid addr in a single transfer. */
TM1640_Status_t TM1640_WriteBuffer(TM1640_HandleTypeDef *h, uint8_t addr,
                                   const uint8_t *data, uint8_t len);

TM1640_Status_t TM1640_Clear(TM1640_HandleTypeDef *h);   /**< all segments off */
TM1640_Status_t TM1640_Fill(TM1640_HandleTypeDef *h);    /**< all segments on (lamp test) */

/* ---------------------------------------------------------------------------
 * Shadow buffer: change many LEDs, push once
 * ------------------------------------------------------------------------- */

/** Set/clear one LED in the shadow buffer only (grid 0..15, seg 0..7). */
TM1640_Status_t TM1640_SetPixel(TM1640_HandleTypeDef *h, uint8_t grid, uint8_t seg, uint8_t on);

/** Send the whole shadow buffer to the chip. */
TM1640_Status_t TM1640_Update(TM1640_HandleTypeDef *h);

/* ---------------------------------------------------------------------------
 * 7-segment helpers (segments a..g = bit0..6, dp = bit7)
 * ------------------------------------------------------------------------- */

/** Segment pattern of an ASCII character (0-9 A-Z a-z space - _ = * ; '*' is the degree sign). */
uint8_t TM1640_CharToSeg(char c);

/** Hex digit 0..15 at grid pos, optional decimal point. */
TM1640_Status_t TM1640_WriteDigit(TM1640_HandleTypeDef *h, uint8_t pos, uint8_t digit, uint8_t dot);

/** Text starting at grid pos. A '.' is merged into the previous character's dp. */
TM1640_Status_t TM1640_PrintString(TM1640_HandleTypeDef *h, uint8_t pos, const char *str);

/** Signed integer, right aligned in `width` digits starting at grid pos. */
TM1640_Status_t TM1640_PrintInt(TM1640_HandleTypeDef *h, uint8_t pos, uint8_t width, int32_t value);

/**
 * Fixed-point number, right aligned in `width` digits starting at grid pos.
 * value is scaled by 10^decimals, e.g. (255, 1) -> "25.5", (-5, 2) -> "-0.05".
 * If it does not fit, `width` dashes are shown and TM1640_ERR_RANGE is returned.
 */
TM1640_Status_t TM1640_PrintFixed(TM1640_HandleTypeDef *h, uint8_t pos, uint8_t width,
                                  int32_t value, uint8_t decimals);

/* ---------------------------------------------------------------------------
 * Microsecond delay (implemented by the driver unless TM1640_DELAY_CUSTOM)
 * ------------------------------------------------------------------------- */
void TM1640_DelayUs(uint32_t us);

#ifdef __cplusplus
}
#endif

#endif /* TM1640_H */
