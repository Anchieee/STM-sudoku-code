#ifndef LIGHT_SENSOR_H
#define LIGHT_SENSOR_H

#include <stdint.h>


void LightSensor_Init(void);
void LightSensor_Tick(void);


uint16_t LightSensor_GetLuxX10(void);


uint8_t LightSensor_IsDark(void);


uint8_t LightSensor_HasValidReading(void);


uint16_t LightSensor_GetRaw(void);

#endif 
