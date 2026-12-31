/**
 * @file    tm1640_conf.h
 * @brief   Compile-time configuration of the TM1640 driver.
 *
 * Every option can be overridden from the compiler command line
 * (e.g. -DTM1640_HALF_PERIOD_US=4U) or by editing this file.
 */
#ifndef TM1640_CONF_H
#define TM1640_CONF_H

/* CubeMX-generated header: pulls in the right stm32xxxx_hal.h for your family.
 * Replace it with e.g. "stm32f1xx_hal.h" if your project has no main.h. */
#include "main.h"

/* ---------------------------------------------------------------------------
 * Microsecond delay source
 * ------------------------------------------------------------------------- */
#define TM1640_DELAY_AUTO     0   /* DWT on Cortex-M3/M4/M7/M33, SysTick on M0/M0+ */
#define TM1640_DELAY_DWT      1   /* DWT cycle counter (not available on M0/M0+)   */
#define TM1640_DELAY_SYSTICK  2   /* SysTick down-counter (works on every core)    */
#define TM1640_DELAY_CUSTOM   3   /* you provide: void TM1640_DelayUs(uint32_t us) */

#ifndef TM1640_DELAY_MODE
#define TM1640_DELAY_MODE     TM1640_DELAY_AUTO
#endif

/* ---------------------------------------------------------------------------
 * Bus speed
 * Half period of SCLK in microseconds. The TM1640 allows up to 1 MHz
 * (datasheet: PWCLK >= 400 ns), 2 us -> ~250 kHz leaves plenty of margin for
 * the open-drain + pull-up wiring recommended in the README.
 * ------------------------------------------------------------------------- */
#ifndef TM1640_HALF_PERIOD_US
#define TM1640_HALF_PERIOD_US 2U
#endif

/* ---------------------------------------------------------------------------
 * GPIO access
 * 0 : HAL_GPIO_WritePin()            (portable, default)
 * 1 : direct BSRR register writes    (faster, every STM32 family has BSRR)
 * ------------------------------------------------------------------------- */
#ifndef TM1640_FAST_GPIO
#define TM1640_FAST_GPIO      0
#endif

#endif /* TM1640_CONF_H */
