#include <stdint.h>
#define STM32F411xE
#include "stm32f4xx.h"
#include "game_timer.h"
#include "config.h"
#include "led.h"
#include "sudoku.h"
#include "adc_level.h"

static volatile uint32_t millisCount = 0U;
static volatile uint32_t remainingTime = GAME_TIME_SECONDS;
static volatile uint8_t secondEvent = 0U;
static volatile uint8_t timeoutEvent = 0U;
static volatile uint32_t eventFlags = 0U;
static volatile uint8_t alarmEnabled = 0U;
static volatile uint32_t alarmAtMs = 0U;

void GameEvents_Notify(uint32_t flags)
{
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    eventFlags |= flags;
    if (oldMask == 0U) __enable_irq();
}


void GameEvents_Wait(void)
{
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    while (eventFlags == 0U)
    {
        __DSB();
        __WFI();
        
        __enable_irq();
        __disable_irq();
    }
    if (oldMask == 0U) __enable_irq();
}

uint32_t GameEvents_Take(void)
{
    uint32_t result;
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    result = eventFlags;
    eventFlags = 0U;
    if (oldMask == 0U) __enable_irq();
    return result;
}

void GameTimer_SetAlarm(uint8_t enabled, uint32_t absoluteMillis)
{
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    alarmAtMs = absoluteMillis;
    alarmEnabled = enabled != 0U ? 1U : 0U;
    
    if (alarmEnabled && (int32_t)(millisCount - alarmAtMs) >= 0)
    {
        alarmEnabled = 0U;
        eventFlags |= GAME_EVENT_ALARM;
    }
    if (oldMask == 0U) __enable_irq();
}

void SysTick_Ms_Init(void)
{
    millisCount = 0U;
    eventFlags = 0U;
    alarmEnabled = 0U;
    SysTick->LOAD = 84000U - 1U;
    SysTick->VAL = 0U;
    SysTick->CTRL = SysTick_CTRL_CLKSOURCE_Msk |
                    SysTick_CTRL_TICKINT_Msk |
                    SysTick_CTRL_ENABLE_Msk;
}

uint32_t Millis_Get(void) { return millisCount; }

void SysTick_Handler(void)
{
    uint32_t now = ++millisCount;
    
    if ((now % ADC_SAMPLE_PERIOD_MS) == 0U) ADC_Level_Trigger();
    if ((now % 1000U) == 0U) GameEvents_Notify(GAME_EVENT_LUX_REPORT);
    if (alarmEnabled && (int32_t)(now - alarmAtMs) >= 0)
    {
        alarmEnabled = 0U;
        GameEvents_Notify(GAME_EVENT_ALARM);
    }
}

void GameTimer_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_TIM2EN;
    TIM2->CR1 = 0U;
    TIM2->PSC = 8399U;
    TIM2->ARR = 9999U;
    TIM2->EGR = TIM_EGR_UG;
    TIM2->SR &= ~TIM_SR_UIF;
    TIM2->DIER |= TIM_DIER_UIE;
    NVIC_SetPriority(TIM2_IRQn, 1U);
    NVIC_EnableIRQ(TIM2_IRQn);
    TIM2->CR1 |= TIM_CR1_CEN;
}

void GameTimer_Reset(void)
{
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    remainingTime = GAME_TIME_SECONDS;
    secondEvent = 1U;
    timeoutEvent = 0U;
    eventFlags |= GAME_EVENT_SECOND;
    if (oldMask == 0U) __enable_irq();
    LED_Time_AllOn();
}

uint32_t GameTimer_GetRemaining(void) { return remainingTime; }

uint8_t GameTimer_TakeSecondEvent(void)
{
    uint8_t value;
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    value = secondEvent;
    secondEvent = 0U;
    if (oldMask == 0U) __enable_irq();
    return value;
}

uint8_t GameTimer_TakeTimeoutEvent(void)
{
    uint8_t value;
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    value = timeoutEvent;
    timeoutEvent = 0U;
    if (oldMask == 0U) __enable_irq();
    return value;
}

void TIM2_IRQHandler(void)
{
    if ((TIM2->SR & TIM_SR_UIF) != 0U)
    {
        TIM2->SR &= ~TIM_SR_UIF;
        if (Sudoku_IsPlaying() != 0U && remainingTime > 0U)
        {
            remainingTime--;
            LED_Time_Update(remainingTime);
            secondEvent = 1U;
            GameEvents_Notify(GAME_EVENT_SECOND);
            if (remainingTime == 0U)
            {
                timeoutEvent = 1U;
                GameEvents_Notify(GAME_EVENT_TIMEOUT);
            }
        }
    }
}
