#include <stdint.h>

#define STM32F411xE
#include "stm32f4xx.h"
#include "sevenseg.h"


void SevenSegment_Show(uint8_t value)
{
    if ((value & 0x01U) != 0U) GPIOC->BSRR = (1U << 6U);
    else                       GPIOC->BSRR = (1U << (6U + 16U));

    if ((value & 0x02U) != 0U) GPIOA->BSRR = (1U << 8U);
    else                       GPIOA->BSRR = (1U << (8U + 16U));

    if ((value & 0x04U) != 0U) GPIOB->BSRR = (1U << 10U);
    else                       GPIOB->BSRR = (1U << (10U + 16U));

    if ((value & 0x08U) != 0U) GPIOA->BSRR = (1U << 9U);
    else                       GPIOA->BSRR = (1U << (9U + 16U));
}
