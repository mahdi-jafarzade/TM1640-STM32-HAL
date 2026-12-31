/**
 * TM1640 demo for the STM32F103C8T6 (Blue Pill).
 * Paste each block into the matching USER CODE section of the CubeMX-generated main.c.
 *
 * Pins (CubeMX user labels): PB6 = TM1640_DIN, PB7 = TM1640_CLK
 */

/* USER CODE BEGIN Includes */
#include "tm1640.h"
/* USER CODE END Includes */


/* USER CODE BEGIN PV */
static TM1640_HandleTypeDef disp;
/* USER CODE END PV */


int main(void)
{
    /* ... HAL_Init(); SystemClock_Config(); MX_GPIO_Init(); ... */

    /* USER CODE BEGIN 2 */
    if (TM1640_Init(&disp, TM1640_DIN_GPIO_Port, TM1640_DIN_Pin,
                           TM1640_CLK_GPIO_Port, TM1640_CLK_Pin, 3) != TM1640_OK) {
        Error_Handler();
    }

    TM1640_Fill(&disp);                          /* lamp test: every segment on  */
    HAL_Delay(600);

    TM1640_PrintString(&disp, 0, "HELLO");      /* text                          */
    HAL_Delay(1200);

    TM1640_Clear(&disp);
    TM1640_SetPixel(&disp, 0, 3, 1);             /* single LEDs via shadow buffer */
    TM1640_SetPixel(&disp, 1, 3, 1);
    TM1640_SetPixel(&disp, 2, 3, 1);
    TM1640_Update(&disp);
    HAL_Delay(800);

    for (uint8_t b = 0; b <= TM1640_BRIGHTNESS_MAX; b++) {   /* brightness sweep */
        TM1640_SetBrightness(&disp, b);
        TM1640_PrintInt(&disp, 0, 8, 11111111);
        HAL_Delay(250);
    }
    TM1640_SetBrightness(&disp, 3);
    /* USER CODE END 2 */

    while (1)
    {
        /* USER CODE BEGIN 3 */
        static int32_t tenths = 0;
        static uint32_t counter = 0;

        TM1640_PrintFixed(&disp, 0, 4, tenths, 1);               /* 0.0 ... 999.9  */
        TM1640_PrintInt(&disp, 4, 4, (int32_t)counter);          /* 0 ... 9999     */

        tenths = (tenths + 1) % 10000;
        counter = (counter + 1) % 10000;
        HAL_Delay(100);
        /* USER CODE END 3 */
    }
}
