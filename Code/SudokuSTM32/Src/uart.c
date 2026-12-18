#include <stdint.h>
#include <string.h>

#define STM32F411xE
#include "stm32f4xx.h"
#include "uart.h"
#include "game_timer.h"

#define UART_TX_BUF_SIZE   2048U
#define UART_RX_LINE_SIZE    48U

static volatile char txBuffer[UART_TX_BUF_SIZE];
static volatile uint16_t txHead = 0U;
static volatile uint16_t txTail = 0U;
static volatile uint8_t txBusy = 0U;

static volatile char rxBuild[UART_RX_LINE_SIZE];
static volatile uint8_t rxBuildLen = 0U;
static volatile char rxReady[UART_RX_LINE_SIZE];
static volatile uint8_t rxLineReady = 0U;

void UART_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_USART2EN;

    USART2->CR1 = 0U;
    USART2->CR2 = 0U;
    USART2->CR3 = 0U;
    USART2->BRR = 0x016DU;

    USART2->CR1 |= USART_CR1_TE |
                   USART_CR1_RE |
                   USART_CR1_RXNEIE |
                   USART_CR1_UE;

    NVIC_SetPriority(USART2_IRQn, 3U);
    NVIC_EnableIRQ(USART2_IRQn);
}

void UART_SendChar(char c)
{
    uint16_t nextHead = (uint16_t)((txHead + 1U) % UART_TX_BUF_SIZE);

    if (nextHead == txTail)
    {
        return;
    }

    txBuffer[txHead] = c;
    txHead = nextHead;

    if (txBusy == 0U)
    {
        txBusy = 1U;
        USART2->CR1 |= USART_CR1_TXEIE;
    }
}

void UART_SendString(const char *str)
{
    while (*str != '\0')
    {
        UART_SendChar(*str);
        str++;
    }
}

void UART_SendUInt(uint32_t value)
{
    char digits[11];
    uint8_t length = 0U;

    if (value == 0U)
    {
        UART_SendChar('0');
        return;
    }

    while ((value > 0U) && (length < 10U))
    {
        digits[length] = (char)('0' + (value % 10U));
        value /= 10U;
        length++;
    }

    while (length > 0U)
    {
        length--;
        UART_SendChar(digits[length]);
    }
}

uint8_t UART_ReadLine(char *out, uint8_t maxLen)
{
    uint8_t i = 0U;
    uint32_t primask;

    if ((out == 0) || (maxLen == 0U))
    {
        return 0U;
    }

    primask = __get_PRIMASK();
    __disable_irq();

    if (rxLineReady == 0U)
    {
        if (primask == 0U)
        {
            __enable_irq();
        }
        return 0U;
    }

    while ((i < (uint8_t)(maxLen - 1U)) && (rxReady[i] != '\0'))
    {
        out[i] = rxReady[i];
        i++;
    }

    out[i] = '\0';
    rxLineReady = 0U;

    if (primask == 0U)
    {
        __enable_irq();
    }

    return 1U;
}

void USART2_IRQHandler(void)
{
    if (((USART2->SR & USART_SR_RXNE) != 0U) &&
        ((USART2->CR1 & USART_CR1_RXNEIE) != 0U))
    {
        char c = (char)(USART2->DR & 0xFFU);

        if (c == '\r')
        {
            
        }
        else if (c == '\n')
        {
            if ((rxBuildLen > 0U) && (rxLineReady == 0U))
            {
                uint8_t i;

                for (i = 0U; i < rxBuildLen; i++)
                {
                    rxReady[i] = rxBuild[i];
                }
                rxReady[rxBuildLen] = '\0';
                rxLineReady = 1U;
                GameEvents_Notify(GAME_EVENT_UART);
            }

            rxBuildLen = 0U;
        }
        else
        {
            if (rxBuildLen < (UART_RX_LINE_SIZE - 1U))
            {
                rxBuild[rxBuildLen] = c;
                rxBuildLen++;
            }
            else
            {
                rxBuildLen = 0U;
            }
        }
    }

    if (((USART2->SR & USART_SR_TXE) != 0U) &&
        ((USART2->CR1 & USART_CR1_TXEIE) != 0U))
    {
        if (txTail != txHead)
        {
            USART2->DR = (uint32_t)(uint8_t)txBuffer[txTail];
            txTail = (uint16_t)((txTail + 1U) % UART_TX_BUF_SIZE);
        }
        else
        {
            USART2->CR1 &= ~USART_CR1_TXEIE;
            txBusy = 0U;
        }
    }
}
