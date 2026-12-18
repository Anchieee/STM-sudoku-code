#ifndef I2C_H
#define I2C_H

#include <stdint.h>


void I2C_Init(void);


uint8_t I2C_WriteByte_Start(uint8_t devAddr7, uint8_t data);


uint8_t I2C_Read2_Start(uint8_t devAddr7);

uint8_t I2C_IsBusy(void);


uint8_t I2C_TakeWriteDone(void);


uint8_t I2C_TakeRead2Done(uint8_t out[2]);


uint8_t I2C_TakeError(void);

#endif 
