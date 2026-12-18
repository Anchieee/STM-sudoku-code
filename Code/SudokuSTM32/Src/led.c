#include <stdint.h>

#define STM32F411xE
#include "stm32f4xx.h"
#include "led.h"
#include "config.h"


void LED_Time_Update(uint32_t remainingTime)
{
    uint32_t elapsed;
    uint32_t stage;

    if (remainingTime > GAME_TIME_SECONDS)
    {
        remainingTime = GAME_TIME_SECONDS;
    }

    elapsed = GAME_TIME_SECONDS - remainingTime;
    stage = elapsed / LED_STAGE_SECONDS;

    if (stage > 4U)
    {
        stage = 4U;
    }

    
    if (stage >= 1U)
    {
        GPIOA->BSRR = (1U << (5U + 16U));
    }
    else
    {
        GPIOA->BSRR = (1U << 5U);
    }

    
    if (stage >= 2U)
    {
        GPIOA->BSRR = (1U << (6U + 16U));
    }
    else
    {
        GPIOA->BSRR = (1U << 6U);
    }

    
    if (stage >= 3U)
    {
        GPIOA->BSRR = (1U << (7U + 16U));
    }
    else
    {
        GPIOA->BSRR = (1U << 7U);
    }

    
    if (stage >= 4U)
    {
        GPIOB->BSRR = (1U << (6U + 16U));
    }
    else
    {
        GPIOB->BSRR = (1U << 6U);
    }
}

void LED_Time_AllOn(void)
{
    GPIOA->BSRR = (1U << 5U) | (1U << 6U) | (1U << 7U);
    GPIOB->BSRR = (1U << 6U);
}

void LED_Time_AllOff(void)
{
    GPIOA->BSRR = (1U << (5U + 16U)) | (1U << (6U + 16U)) | (1U << (7U + 16U));
    GPIOB->BSRR = (1U << (6U + 16U));
}
