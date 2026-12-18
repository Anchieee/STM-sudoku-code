#ifndef ADC_LEVEL_H
#define ADC_LEVEL_H

#include <stdint.h>


void ADC_Level_Init(void);
void ADC_Level_Trigger(void);


uint16_t ADC_Level_GetRaw(void);
uint8_t ADC_Level_TakeChanged(void);
uint8_t ADC_Level_MapToNumber(uint8_t boardSize);


uint16_t ADC_Level_GetLdrRaw(void);
uint8_t ADC_Level_TakeLdrChanged(void);

#endif 
