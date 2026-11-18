#include "stm32f4xx_hal.h"

/* 板载 RGB 的红色通道接 PB9。复位后直接使用片内 HSI，空板即可测试。 */
typedef enum { LED_BLINK, LED_HOLD_HIGH, LED_HOLD_LOW } LedMode;
static const LedMode led_mode = LED_BLINK;

void SysTick_Handler(void)
{
    HAL_IncTick();
}

int main(void)
{
    HAL_Init();
    __HAL_RCC_GPIOB_CLK_ENABLE();

    GPIO_InitTypeDef red = {
        .Pin = GPIO_PIN_9,
        .Mode = GPIO_MODE_OUTPUT_PP,
        .Pull = GPIO_NOPULL,
        .Speed = GPIO_SPEED_FREQ_LOW,
    };
    GPIO_PinState initial = (led_mode == LED_HOLD_LOW) ? GPIO_PIN_RESET : GPIO_PIN_SET;
    HAL_GPIO_WritePin(GPIOB, red.Pin, initial);
    HAL_GPIO_Init(GPIOB, &red);

    /* 高电平约 1 秒，低电平约 0.25 秒。看亮灯时长即可判断有效电平。 */
    while (led_mode == LED_BLINK) {
        HAL_Delay(1000);
        HAL_GPIO_WritePin(GPIOB, red.Pin, GPIO_PIN_RESET);
        HAL_Delay(250);
        HAL_GPIO_WritePin(GPIOB, red.Pin, GPIO_PIN_SET);
    }
    for (;;) {
        __WFI();
    }
}
