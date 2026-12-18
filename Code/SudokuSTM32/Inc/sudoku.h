#ifndef SUDOKU_H
#define SUDOKU_H

#include <stdint.h>

#define FEEDBACK_NONE       0U
#define FEEDBACK_CORRECT    1U
#define FEEDBACK_WRONG      2U
#define FEEDBACK_FIXED      3U
#define FEEDBACK_WIN        4U
#define FEEDBACK_TIMEOUT    5U

void Sudoku_Init(void);
void Sudoku_Process(void);

uint8_t Sudoku_IsPlaying(void);
uint8_t Sudoku_GetBoardSize(void);

#endif
