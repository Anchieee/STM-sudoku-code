#include <stdint.h>
#define STM32F411xE
#include "stm32f4xx.h"

#include "gpio.h"


static volatile uint8_t pllLocked = 0U;

void RCC_IRQHandler(void)
{
    if ((RCC->CIR & RCC_CIR_PLLRDYF) != 0U)
    {
        RCC->CIR |= RCC_CIR_PLLRDYC;  
        if ((RCC->CR & RCC_CR_PLLRDY) != 0U) pllLocked = 1U;
    }
}

void Clock_Init(void)
{
    
    RCC->CR |= RCC_CR_HSION;
    FLASH->ACR = FLASH_ACR_LATENCY_2WS |
                 FLASH_ACR_ICEN |
                 FLASH_ACR_DCEN |
                 FLASH_ACR_PRFTEN;

    RCC->CFGR &= ~(RCC_CFGR_SW | RCC_CFGR_HPRE |
                   RCC_CFGR_PPRE1 | RCC_CFGR_PPRE2);
    RCC->CFGR |= RCC_CFGR_PPRE1_DIV2;
    RCC->CR &= ~RCC_CR_PLLON;
    __DSB(); __ISB();
    RCC->PLLCFGR = (16U << 0U) | (336U << 6U) |
                   (1U << 16U) | (7U << 24U);

    pllLocked = 0U;
    RCC->CIR |= RCC_CIR_PLLRDYC;
    RCC->CIR |= RCC_CIR_PLLRDYIE;
    NVIC_SetPriority(RCC_IRQn, 1U);
    NVIC_EnableIRQ(RCC_IRQn);
    RCC->CR |= RCC_CR_PLLON;

    
    while (pllLocked == 0U) __WFI();

    NVIC_DisableIRQ(RCC_IRQn);
    RCC->CIR &= ~RCC_CIR_PLLRDYIE;
    RCC->CFGR = (RCC->CFGR & ~RCC_CFGR_SW) | RCC_CFGR_SW_PLL;
    __DSB(); __ISB();
}


void GPIO_Init(void)
{
    RCC->AHB1ENR |= RCC_AHB1ENR_GPIOAEN |
                    RCC_AHB1ENR_GPIOBEN |
                    RCC_AHB1ENR_GPIOCEN;

    
    GPIOA->MODER &= ~(3U << (1U * 2U));
    GPIOA->MODER |=  (3U << (1U * 2U));
    GPIOA->PUPDR &= ~(3U << (1U * 2U));

    
    GPIOA->MODER &= ~((3U << (5U * 2U)) | (3U << (6U * 2U)) | (3U << (7U * 2U)));
    GPIOA->MODER |=  ((1U << (5U * 2U)) | (1U << (6U * 2U)) | (1U << (7U * 2U)));

    
    GPIOA->MODER &= ~(3U << (10U * 2U));
    GPIOA->PUPDR &= ~(3U << (10U * 2U));
    GPIOA->PUPDR |=  (1U << (10U * 2U));

    
    GPIOA->MODER &= ~((3U << (2U * 2U)) | (3U << (3U * 2U)));
    GPIOA->MODER |=  ((2U << (2U * 2U)) | (2U << (3U * 2U)));
    GPIOA->AFR[0] &= ~((0xFU << (2U * 4U)) | (0xFU << (3U * 4U)));
    GPIOA->AFR[0] |=  ((7U << (2U * 4U)) | (7U << (3U * 4U)));
    GPIOA->OSPEEDR |= (3U << (2U * 2U)) | (3U << (3U * 2U));

    
    GPIOA->MODER &= ~(3U << (4U * 2U));
    GPIOA->MODER |=  (3U << (4U * 2U));
    GPIOA->PUPDR &= ~(3U << (4U * 2U));

    
    GPIOB->MODER &= ~(3U << (6U * 2U));
    GPIOB->MODER |=  (1U << (6U * 2U));

    
    GPIOB->MODER &= ~((3U << (3U * 2U)) | (3U << (4U * 2U)) | (3U << (5U * 2U)));
    GPIOB->PUPDR &= ~((3U << (3U * 2U)) | (3U << (4U * 2U)) | (3U << (5U * 2U)));
    GPIOB->PUPDR |=  ((1U << (3U * 2U)) | (1U << (4U * 2U)) | (1U << (5U * 2U)));

    
    GPIOA->MODER &= ~((3U << (8U * 2U)) | (3U << (9U * 2U)));
    GPIOA->MODER |=  ((1U << (8U * 2U)) | (1U << (9U * 2U)));

    
    GPIOB->MODER &= ~(3U << (10U * 2U));
    GPIOB->MODER |=  (1U << (10U * 2U));

    
    GPIOC->MODER &= ~(3U << (6U * 2U));
    GPIOC->MODER |=  (1U << (6U * 2U));


    GPIOB->MODER &= ~((3U << (8U * 2U)) | (3U << (9U * 2U)));
    GPIOB->PUPDR &= ~((3U << (8U * 2U)) | (3U << (9U * 2U)));
    GPIOB->OTYPER &= ~((1U << 8U) | (1U << 9U));

    
    GPIOA->BSRR = (1U << (5U + 16U)) |
                  (1U << (6U + 16U)) |
                  (1U << (7U + 16U));

    GPIOB->BSRR = (1U << (6U + 16U));

    GPIOA->BSRR |= (1U << (8U + 16U)) |
                   (1U << (9U + 16U));

    GPIOB->BSRR |= (1U << (10U + 16U));
    GPIOC->BSRR |= (1U << (6U + 16U));
}
