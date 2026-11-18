#include "bench.h"
#if !defined(HSE_VALUE) || HSE_VALUE != 8000000u
#error Board document specifies 8 MHz HSE
#endif
int bench_clock_and_timer(TIM_HandleTypeDef *t){
    RCC_OscInitTypeDef osc={0};RCC_ClkInitTypeDef clk={0};
    __HAL_RCC_PWR_CLK_ENABLE();__HAL_PWR_VOLTAGESCALING_CONFIG(PWR_REGULATOR_VOLTAGE_SCALE1);
    osc.OscillatorType=RCC_OSCILLATORTYPE_HSE;osc.HSEState=RCC_HSE_ON;
    osc.PLL.PLLState=RCC_PLL_ON;osc.PLL.PLLSource=RCC_PLLSOURCE_HSE;
    osc.PLL.PLLM=8;osc.PLL.PLLN=336;osc.PLL.PLLP=RCC_PLLP_DIV2;osc.PLL.PLLQ=7;
    if(HAL_RCC_OscConfig(&osc)!=HAL_OK)return -1;
    clk.ClockType=RCC_CLOCKTYPE_SYSCLK|RCC_CLOCKTYPE_HCLK|RCC_CLOCKTYPE_PCLK1|RCC_CLOCKTYPE_PCLK2;
    clk.SYSCLKSource=RCC_SYSCLKSOURCE_PLLCLK;clk.AHBCLKDivider=RCC_SYSCLK_DIV1;
    clk.APB1CLKDivider=RCC_HCLK_DIV4;clk.APB2CLKDivider=RCC_HCLK_DIV2;
    if(HAL_RCC_ClockConfig(&clk,FLASH_LATENCY_5)!=HAL_OK)return -2;
    if(HAL_RCC_GetHCLKFreq()!=168000000u||HAL_RCC_GetPCLK1Freq()!=42000000u||HAL_RCC_GetPCLK2Freq()!=84000000u)return -3;
    __HAL_RCC_TIM2_CLK_ENABLE();t->Instance=TIM2;t->Init.Prescaler=83;
    t->Init.CounterMode=TIM_COUNTERMODE_UP;t->Init.Period=UINT32_MAX;
    t->Init.ClockDivision=TIM_CLOCKDIVISION_DIV1;t->Init.AutoReloadPreload=TIM_AUTORELOAD_PRELOAD_DISABLE;
    if(HAL_TIM_Base_Init(t)!=HAL_OK||HAL_TIM_Base_Start(t)!=HAL_OK)return -4;
    /* Never enter bit-bang delay if TIM2 has not started. Coarse liveness check only. */
    uint32_t a=__HAL_TIM_GET_COUNTER(t);for(unsigned i=0;i<100000u;i++)if(__HAL_TIM_GET_COUNTER(t)!=a)return 0;
    return -5;
}
