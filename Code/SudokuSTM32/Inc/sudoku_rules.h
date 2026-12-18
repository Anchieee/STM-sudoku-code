#ifndef SUDOKU_RULES_H
#define SUDOKU_RULES_H

#include <stdint.h>

#define SUDOKU_RULES_MAX 9U


uint8_t SudokuRules_IsLegal(const uint8_t board[9][9], uint8_t n,
                            uint8_t blockRows, uint8_t blockCols,
                            uint8_t row, uint8_t col, uint8_t value);


uint8_t SudokuRules_IsCompleteValid(const uint8_t board[9][9], uint8_t n,
                                    uint8_t blockRows, uint8_t blockCols);


uint8_t SudokuRules_CountSolutions(const uint8_t original[9][9], uint8_t n,
                                    uint8_t blockRows, uint8_t blockCols);

#endif
