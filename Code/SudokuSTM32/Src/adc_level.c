#include <stdint.h>

#define STM32F411xE
#include "stm32f4xx.h"

#include "adc_level.h"
#include "game_timer.h"

#define ADC_INPUT_POT  0U
#define ADC_INPUT_LDR  1U

static volatile uint16_t potRawValue = 0U;
static volatile uint16_t ldrRawValue = 0U;

static volatile uint8_t potRawChanged = 0U;
static volatile uint8_t ldrRawChanged = 0U;

static volatile uint8_t conversionBusy = 0U;
static volatile uint8_t activeInput = ADC_INPUT_POT;
static uint8_t nextInput = ADC_INPUT_POT;

static void ADC_SelectChannel(uint8_t input)
{
    
    ADC1->SQR1 &= ~(0xFU << 20U);

    
    ADC1->SQR3 &= ~0x1FU;

    if (input == ADC_INPUT_LDR)
    {
        
        ADC1->SQR3 |= 1U;
    }
    else
    {
        
        ADC1->SQR3 |= 4U;
    }
}

void ADC_Level_Init(void)
{
    RCC->APB2ENR |= RCC_APB2ENR_ADC1EN;

    
    ADC->CCR &= ~(3U << 16U);
    ADC->CCR |=  (1U << 16U);

    ADC1->CR1 = 0U;
    ADC1->CR2 = 0U;

    
    ADC1->SMPR2 &= ~(7U << (1U * 3U));
    ADC1->SMPR2 |=  (4U << (1U * 3U));

    
    ADC1->SMPR2 &= ~(7U << (4U * 3U));
    ADC1->SMPR2 |=  (4U << (4U * 3U));

    ADC_SelectChannel(ADC_INPUT_POT);

    
    ADC1->CR1 |= ADC_CR1_EOCIE;

    NVIC_SetPriority(ADC_IRQn, 3U);
    NVIC_EnableIRQ(ADC_IRQn);

    ADC1->CR2 |= ADC_CR2_ADON;

    potRawValue = 0U;
    ldrRawValue = 0U;
    potRawChanged = 0U;
    ldrRawChanged = 0U;
    conversionBusy = 0U;
    activeInput = ADC_INPUT_POT;
    nextInput = ADC_INPUT_POT;
}

void ADC_Level_Trigger(void)
{
    if (((ADC1->CR2 & ADC_CR2_ADON) == 0U) ||
        (conversionBusy != 0U))
    {
        return;
    }

    activeInput = nextInput;
    ADC_SelectChannel(activeInput);

    
    if (nextInput == ADC_INPUT_POT)
    {
        nextInput = ADC_INPUT_LDR;
    }
    else
    {
        nextInput = ADC_INPUT_POT;
    }

    conversionBusy = 1U;
    ADC1->CR2 |= ADC_CR2_SWSTART;
}

uint16_t ADC_Level_GetRaw(void)
{
    return potRawValue;
}

uint8_t ADC_Level_TakeChanged(void)
{
    uint8_t changed;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    changed = potRawChanged;
    potRawChanged = 0U;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return changed;
}

uint16_t ADC_Level_GetLdrRaw(void)
{
    return ldrRawValue;
}

uint8_t ADC_Level_TakeLdrChanged(void)
{
    uint8_t changed;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    changed = ldrRawChanged;
    ldrRawChanged = 0U;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return changed;
}

uint8_t ADC_Level_MapToNumber(uint8_t boardSize)
{
    uint32_t mapped;
    uint16_t inverted;

    if (boardSize == 0U)
    {
        return 1U;
    }


    inverted = (uint16_t)(4095U - potRawValue);

    mapped = (((uint32_t)inverted * (uint32_t)boardSize) / 4096U) + 1U;

    if (mapped > boardSize)
    {
        mapped = boardSize;
    }

    return (uint8_t)mapped;
}

void ADC_IRQHandler(void)
{
    if ((ADC1->SR & ADC_SR_EOC) != 0U)
    {
        uint16_t value = (uint16_t)ADC1->DR;

        if (activeInput == ADC_INPUT_LDR)
        {
            ldrRawValue = value;
            ldrRawChanged = 1U;
            GameEvents_Notify(GAME_EVENT_LDR);
        }
        else
        {
            potRawValue = value;
            potRawChanged = 1U;
            GameEvents_Notify(GAME_EVENT_POT);
        }

        conversionBusy = 0U;
    }
}
