#ifndef UART_H
#define UART_H

#include <stdint.h>

void UART_Init(void);
void UART_SendChar(char c);
void UART_SendString(const char *str);
void UART_SendUInt(uint32_t value);
uint8_t UART_ReadLine(char *out, uint8_t maxLen);

#endif
