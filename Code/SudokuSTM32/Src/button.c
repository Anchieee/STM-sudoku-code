#include <stdint.h>
#define STM32F411xE
#include "stm32f4xx.h"
#include "button.h"
#include "config.h"
#include "game_timer.h"


#define BUTTON_LINES ((1UL << 3U) | (1UL << 4U) | (1UL << 5U) | (1UL << 10U))
#define PHASE_ARMED           0U
#define PHASE_VERIFY_PRESS    1U
#define PHASE_HELD            2U
#define PHASE_WAIT_RELEASE    3U
#define PHASE_VERIFY_RELEASE  4U
#define PHASE_REARM_GUARD     5U

static volatile uint8_t phase = PHASE_WAIT_RELEASE;
static volatile uint8_t candidate = BUTTON_EVENT_NONE;
static volatile uint8_t contaminated = 0U;
static volatile uint8_t pendingEvents = BUTTON_EVENT_NONE;

static uint8_t Button_ReadMask(void)
{
    uint8_t result = 0U;
    if ((GPIOA->IDR & (1UL << 10U)) == 0U) result |= BUTTON_EVENT_PA10;
    if ((GPIOB->IDR & (1UL << 3U)) == 0U) result |= BUTTON_EVENT_PB3;
    if ((GPIOB->IDR & (1UL << 4U)) == 0U) result |= BUTTON_EVENT_PB4;
    if ((GPIOB->IDR & (1UL << 5U)) == 0U) result |= BUTTON_EVENT_PB5;
    return result;
}

static void Debounce_Start(uint32_t ms)
{
    
    TIM3->CR1 &= ~TIM_CR1_CEN;
    TIM3->PSC = 8399U;
    TIM3->ARR = (ms * 10U) - 1U;
    TIM3->CNT = 0U;
    TIM3->EGR = TIM_EGR_UG;
    TIM3->SR &= ~TIM_SR_UIF;
    TIM3->CR1 |= TIM_CR1_CEN;
}

static void Debounce_Stop(void)
{
    TIM3->CR1 &= ~TIM_CR1_CEN;
    TIM3->SR &= ~TIM_SR_UIF;
}

static void Button_OnEdge(uint8_t which, uint8_t isDown)
{
    switch (phase)
    {
        case PHASE_ARMED:
            if (isDown)
            {
                candidate = which;
                contaminated = 0U;
                phase = PHASE_VERIFY_PRESS;
                Debounce_Start(BUTTON_DEBOUNCE_MS);
            }
            break;
        case PHASE_VERIFY_PRESS:
            if (which != candidate && isDown) contaminated = 1U;
            
            Debounce_Start(BUTTON_DEBOUNCE_MS);
            break;
        case PHASE_HELD:
        case PHASE_WAIT_RELEASE:
            if (!isDown)
            {
                phase = PHASE_VERIFY_RELEASE;
                Debounce_Start(BUTTON_RELEASE_STABLE_MS);
            }
            break;
        case PHASE_VERIFY_RELEASE:
            if (isDown)
            {
                phase = PHASE_WAIT_RELEASE;
                Debounce_Stop();
            }
            else Debounce_Start(BUTTON_RELEASE_STABLE_MS);
            break;
        case PHASE_REARM_GUARD:
            if (isDown)
            {
                phase = PHASE_WAIT_RELEASE;
                Debounce_Stop();
            }
            break;
        default: break;
    }
}

void Button_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_SYSCFGEN;
    RCC->APB1ENR |= RCC_APB1ENR_TIM3EN;

    GPIOA->MODER &= ~(3UL << (10U * 2U));
    GPIOA->PUPDR &= ~(3UL << (10U * 2U));
    GPIOA->PUPDR |= (1UL << (10U * 2U));
    GPIOB->MODER &= ~((3UL << 6U) | (3UL << 8U) | (3UL << 10U));
    GPIOB->PUPDR &= ~((3UL << 6U) | (3UL << 8U) | (3UL << 10U));
    GPIOB->PUPDR |= ((1UL << 6U) | (1UL << 8U) | (1UL << 10U));

    SYSCFG->EXTICR[0] &= ~(0xFUL << 12U);
    SYSCFG->EXTICR[0] |= (1UL << 12U);       
    SYSCFG->EXTICR[1] &= ~((0xFUL << 0U) | (0xFUL << 4U));
    SYSCFG->EXTICR[1] |= ((1UL << 0U) | (1UL << 4U)); 
    SYSCFG->EXTICR[2] &= ~(0xFUL << 8U);    
    EXTI->FTSR |= BUTTON_LINES;              
    EXTI->RTSR |= BUTTON_LINES;              
    EXTI->PR = BUTTON_LINES;
    EXTI->IMR |= BUTTON_LINES;
    TIM3->CR1 = 0U;
    TIM3->DIER |= TIM_DIER_UIE;
    TIM3->SR &= ~TIM_SR_UIF;

    phase = Button_ReadMask() == 0U ? PHASE_ARMED : PHASE_WAIT_RELEASE;
    candidate = BUTTON_EVENT_NONE;
    contaminated = 0U;
    pendingEvents = BUTTON_EVENT_NONE;

    NVIC_SetPriority(TIM3_IRQn, 2U); NVIC_EnableIRQ(TIM3_IRQn);
    NVIC_SetPriority(EXTI3_IRQn, 2U); NVIC_EnableIRQ(EXTI3_IRQn);
    NVIC_SetPriority(EXTI4_IRQn, 2U); NVIC_EnableIRQ(EXTI4_IRQn);
    NVIC_SetPriority(EXTI9_5_IRQn, 2U); NVIC_EnableIRQ(EXTI9_5_IRQn);
    NVIC_SetPriority(EXTI15_10_IRQn, 2U); NVIC_EnableIRQ(EXTI15_10_IRQn);
}

uint8_t Button_TakeEvents(void)
{
    uint8_t result;
    uint32_t oldMask = __get_PRIMASK();
    __disable_irq();
    result = pendingEvents;
    pendingEvents = BUTTON_EVENT_NONE;
    if (oldMask == 0U) __enable_irq();
    return result;
}

void TIM3_IRQHandler(void)
{
    if ((TIM3->SR & TIM_SR_UIF) == 0U) return;
    Debounce_Stop();
    if (phase == PHASE_VERIFY_PRESS)
    {
        uint8_t mask = Button_ReadMask();
        if (mask == candidate && !contaminated)
        {
            pendingEvents |= candidate;
            GameEvents_Notify(GAME_EVENT_BUTTON);
            phase = PHASE_HELD;
        }
        else
        {
            phase = PHASE_WAIT_RELEASE;
            if (mask == 0U)
            {
                phase = PHASE_VERIFY_RELEASE;
                Debounce_Start(BUTTON_RELEASE_STABLE_MS);
            }
        }
    }
    else if (phase == PHASE_VERIFY_RELEASE)
    {
        if (Button_ReadMask() == 0U)
        {
            phase = PHASE_REARM_GUARD;
            Debounce_Start(BUTTON_REARM_GUARD_MS);
        }
        else phase = PHASE_WAIT_RELEASE;
    }
    else if (phase == PHASE_REARM_GUARD)
    {
        if (Button_ReadMask() == 0U)
        {
            candidate = BUTTON_EVENT_NONE;
            contaminated = 0U;
            phase = PHASE_ARMED;
        }
        else phase = PHASE_WAIT_RELEASE;
    }
}

void EXTI3_IRQHandler(void)
{
    if (EXTI->PR & (1UL << 3U))
    {
        EXTI->PR = (1UL << 3U);
        Button_OnEdge(BUTTON_EVENT_PB3, (GPIOB->IDR & (1UL << 3U)) == 0U);
    }
}
void EXTI4_IRQHandler(void)
{
    if (EXTI->PR & (1UL << 4U))
    {
        EXTI->PR = (1UL << 4U);
        Button_OnEdge(BUTTON_EVENT_PB4, (GPIOB->IDR & (1UL << 4U)) == 0U);
    }
}
void EXTI9_5_IRQHandler(void)
{
    if (EXTI->PR & (1UL << 5U))
    {
        EXTI->PR = (1UL << 5U);
        Button_OnEdge(BUTTON_EVENT_PB5, (GPIOB->IDR & (1UL << 5U)) == 0U);
    }
}
void EXTI15_10_IRQHandler(void)
{
    if (EXTI->PR & (1UL << 10U))
    {
        EXTI->PR = (1UL << 10U);
        Button_OnEdge(BUTTON_EVENT_PA10, (GPIOA->IDR & (1UL << 10U)) == 0U);
    }
}
