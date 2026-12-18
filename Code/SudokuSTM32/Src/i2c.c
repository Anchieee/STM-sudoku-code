#include <stdint.h>

#define STM32F411xE
#include "stm32f4xx.h"

#include "i2c.h"

#define ST_IDLE           0U
#define ST_W_WAIT_SB      1U
#define ST_W_WAIT_ADDR    2U
#define ST_W_WAIT_TXE     3U
#define ST_W_WAIT_BTF     4U
#define ST_R2_WAIT_SB     5U
#define ST_R2_WAIT_ADDR   6U
#define ST_R2_WAIT_BTF    7U

static volatile uint8_t state = ST_IDLE;
static volatile uint8_t opAddrByte = 0U;
static volatile uint8_t opData = 0U;
static volatile uint8_t rxBuf[2];

static volatile uint8_t writeDone = 0U;
static volatile uint8_t read2Done = 0U;
static volatile uint8_t lastError = 0U;


void I2C_Init(void)
{
    RCC->APB1ENR |= RCC_APB1ENR_I2C1EN;

    I2C1->CR1 = 0U;
    I2C1->CR2 = 0U;

    I2C1->CR2 |= (42U << 0U);          
    I2C1->CCR  = 210U;                 
    I2C1->TRISE = 43U;

    I2C1->CR2 |= I2C_CR2_ITEVTEN | I2C_CR2_ITBUFEN | I2C_CR2_ITERREN;

    NVIC_SetPriority(I2C1_EV_IRQn, 3U);
    NVIC_EnableIRQ(I2C1_EV_IRQn);

    NVIC_SetPriority(I2C1_ER_IRQn, 3U);
    NVIC_EnableIRQ(I2C1_ER_IRQn);

    I2C1->CR1 |= I2C_CR1_PE;
}

uint8_t I2C_IsBusy(void)
{
    return (state != ST_IDLE) ? 1U : 0U;
}

uint8_t I2C_WriteByte_Start(uint8_t devAddr7, uint8_t data)
{
    if (state != ST_IDLE)
    {
        return 0U;
    }

    opAddrByte = (uint8_t)(devAddr7 << 1U);   
    opData = data;
    state = ST_W_WAIT_SB;

    I2C1->CR1 |= I2C_CR1_ACK;
    I2C1->CR1 |= I2C_CR1_START;

    return 1U;
}

uint8_t I2C_Read2_Start(uint8_t devAddr7)
{
    if (state != ST_IDLE)
    {
        return 0U;
    }

    opAddrByte = (uint8_t)((devAddr7 << 1U) | 1U);   
    state = ST_R2_WAIT_SB;

    I2C1->CR1 |= I2C_CR1_ACK;
    I2C1->CR1 |= I2C_CR1_START;

    return 1U;
}

uint8_t I2C_TakeWriteDone(void)
{
    uint8_t v;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    v = writeDone;
    writeDone = 0U;
    if (primask == 0U) { __enable_irq(); }

    return v;
}

uint8_t I2C_TakeRead2Done(uint8_t out[2])
{
    uint8_t v;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    v = read2Done;
    read2Done = 0U;
    if (v != 0U)
    {
        out[0] = rxBuf[0];
        out[1] = rxBuf[1];
    }
    if (primask == 0U) { __enable_irq(); }

    return v;
}

uint8_t I2C_TakeError(void)
{
    uint8_t v;
    uint32_t primask = __get_PRIMASK();

    __disable_irq();
    v = lastError;
    lastError = 0U;
    if (primask == 0U) { __enable_irq(); }

    return v;
}

static void ResetToIdle(void)
{
    I2C1->CR1 |= I2C_CR1_STOP;
    state = ST_IDLE;
}

void I2C1_EV_IRQHandler(void)
{
    uint32_t sr1 = I2C1->SR1;

    if (state == ST_W_WAIT_SB)
    {
        if ((sr1 & I2C_SR1_SB) != 0U)
        {
            I2C1->DR = opAddrByte;
            state = ST_W_WAIT_ADDR;
        }
    }
    else if (state == ST_W_WAIT_ADDR)
    {
        if ((sr1 & I2C_SR1_ADDR) != 0U)
        {
            (void)I2C1->SR1;
            (void)I2C1->SR2;           
            state = ST_W_WAIT_TXE;
        }
    }
    else if (state == ST_W_WAIT_TXE)
    {
        if ((sr1 & I2C_SR1_TXE) != 0U)
        {
            I2C1->DR = opData;
            state = ST_W_WAIT_BTF;
        }
    }
    else if (state == ST_W_WAIT_BTF)
    {
        if ((sr1 & I2C_SR1_BTF) != 0U)
        {
            I2C1->CR1 |= I2C_CR1_STOP;
            state = ST_IDLE;
            writeDone = 1U;
        }
    }
    else if (state == ST_R2_WAIT_SB)
    {
        if ((sr1 & I2C_SR1_SB) != 0U)
        {
            I2C1->DR = opAddrByte;
            state = ST_R2_WAIT_ADDR;
        }
    }
    else if (state == ST_R2_WAIT_ADDR)
    {
        if ((sr1 & I2C_SR1_ADDR) != 0U)
        {
            
            I2C1->CR1 |= I2C_CR1_POS;
            I2C1->CR1 &= ~I2C_CR1_ACK;

            (void)I2C1->SR1;
            (void)I2C1->SR2;           

            state = ST_R2_WAIT_BTF;
        }
    }
    else if (state == ST_R2_WAIT_BTF)
    {
        if ((sr1 & I2C_SR1_BTF) != 0U)
        {
            I2C1->CR1 |= I2C_CR1_STOP;

            rxBuf[0] = (uint8_t)I2C1->DR;
            rxBuf[1] = (uint8_t)I2C1->DR;

            I2C1->CR1 &= ~I2C_CR1_POS;

            state = ST_IDLE;
            read2Done = 1U;
        }
    }
    else
    {
        
    }
}

void I2C1_ER_IRQHandler(void)
{
    uint32_t sr1 = I2C1->SR1;

    if ((sr1 & (I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR)) != 0U)
    {
        I2C1->SR1 &= ~(I2C_SR1_AF | I2C_SR1_BERR | I2C_SR1_ARLO | I2C_SR1_OVR);
        lastError = 1U;
        ResetToIdle();
    }
}
