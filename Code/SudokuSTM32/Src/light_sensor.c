#include <stdint.h>
#include <math.h>

#include "light_sensor.h"
#include "config.h"
#include "adc_level.h"


#define LDR_VREF       3.3f
#define LDR_ADC_MAX    4095.0f
#define LDR_RX         10000.0f
#define LDR_SLOPE      (-0.6875f)
#define LDR_OFFSET     5.1276f

static volatile uint16_t luxX10 = 0U;
static volatile uint16_t ldrRaw = 0U;
static volatile uint8_t isDark = 0U;
static volatile uint8_t hasValidReading = 0U;

static uint16_t LDR_ConvertRawToLuxX10(uint16_t raw)
{
    float adcVoltage;
    float rLdr;
    float lux;
    float scaled;

    
    if (raw == 0U)
    {
        raw = 1U;
    }
    else if (raw >= 4095U)
    {
        raw = 4094U;
    }

    adcVoltage = ((float)raw * LDR_VREF) / LDR_ADC_MAX;
    rLdr = LDR_RX * adcVoltage / (LDR_VREF - adcVoltage);

    if (rLdr <= 0.0f)
    {
        return 0U;
    }

    lux = powf(10.0f, (log10f(rLdr) - LDR_OFFSET) / LDR_SLOPE);

    
    if (lux >= 6553.5f)
    {
        return 65535U;
    }

    if (lux <= 0.0f)
    {
        return 0U;
    }

    scaled = (lux * 10.0f) + 0.5f;
    return (uint16_t)scaled;
}

static void LightSensor_UpdateDarkState(void)
{
    if (luxX10 < LIGHT_DARK_THRESHOLD_LUX_X10)
    {
        isDark = 1U;
    }
    else if (luxX10 >= LIGHT_BRIGHT_THRESHOLD_LUX_X10)
    {
        isDark = 0U;
    }
    else
    {
        
    }
}

void LightSensor_Init(void)
{
    luxX10 = 0U;
    ldrRaw = 0U;

    
    isDark = 0U;
    hasValidReading = 0U;
}

void LightSensor_Tick(void)
{
    if (ADC_Level_TakeLdrChanged() == 0U)
    {
        return;
    }

    ldrRaw = ADC_Level_GetLdrRaw();
    luxX10 = LDR_ConvertRawToLuxX10(ldrRaw);
    hasValidReading = 1U;

    LightSensor_UpdateDarkState();
}

uint16_t LightSensor_GetLuxX10(void)
{
    return luxX10;
}

uint8_t LightSensor_IsDark(void)
{
    return isDark;
}

uint8_t LightSensor_HasValidReading(void)
{
    return hasValidReading;
}

uint16_t LightSensor_GetRaw(void)
{
    return ldrRaw;
}
