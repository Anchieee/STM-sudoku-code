#include <stdint.h>
#define STM32F411xE
#include "stm32f4xx.h"
#include "gpio.h"
#include "led.h"
#include "uart.h"
#include "adc_level.h"
#include "game_timer.h"
#include "button.h"
#include "light_sensor.h"
#include "sudoku.h"

void SystemInit(void)
{
    SCB->CPACR |= (0xFUL << 20U);
    __DSB(); __ISB();
}

int main(void)
{
    Clock_Init();
    GPIO_Init();
    UART_Init();
    ADC_Level_Init();
    LightSensor_Init();
    SysTick_Ms_Init();
    Button_Init();
    GameTimer_Init();
    Sudoku_Init();


    for (;;)
    {
        GameEvents_Wait();
        Sudoku_Process();
    }
}
