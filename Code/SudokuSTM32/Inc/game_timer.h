#ifndef GAME_TIMER_H
#define GAME_TIMER_H
#include <stdint.h>


#define GAME_EVENT_BUTTON      (1UL << 0)
#define GAME_EVENT_UART        (1UL << 1)
#define GAME_EVENT_POT         (1UL << 2)
#define GAME_EVENT_LDR         (1UL << 3)
#define GAME_EVENT_SECOND      (1UL << 4)
#define GAME_EVENT_TIMEOUT     (1UL << 5)
#define GAME_EVENT_ALARM       (1UL << 6)
#define GAME_EVENT_LUX_REPORT  (1UL << 7)

void SysTick_Ms_Init(void);
uint32_t Millis_Get(void);


void GameEvents_Notify(uint32_t flags);
void GameEvents_Wait(void);
uint32_t GameEvents_Take(void);


void GameTimer_SetAlarm(uint8_t enabled, uint32_t absoluteMillis);

void GameTimer_Init(void);
void GameTimer_Reset(void);
uint32_t GameTimer_GetRemaining(void);
uint8_t GameTimer_TakeSecondEvent(void);
uint8_t GameTimer_TakeTimeoutEvent(void);
#endif
