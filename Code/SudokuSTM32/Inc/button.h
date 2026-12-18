#ifndef BUTTON_H
#define BUTTON_H

#include <stdint.h>

#define BUTTON_EVENT_NONE   0x00U
#define BUTTON_EVENT_PA10   0x01U
#define BUTTON_EVENT_PB3    0x02U
#define BUTTON_EVENT_PB4    0x04U
#define BUTTON_EVENT_PB5    0x08U

void Button_Init(void);
uint8_t Button_TakeEvents(void);

#endif
