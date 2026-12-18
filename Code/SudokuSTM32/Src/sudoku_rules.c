#include <stdint.h>
#include <string.h>
#include "sudoku_rules.h"

static uint8_t ValidShape(uint8_t n, uint8_t br, uint8_t bc)
{
    return ((n == 4U || n == 6U || n == 9U) && br != 0U && bc != 0U &&
            (n % br) == 0U && (n % bc) == 0U && br * bc == n) ? 1U : 0U;
}

uint8_t SudokuRules_IsLegal(const uint8_t board[9][9], uint8_t n,
                            uint8_t br, uint8_t bc,
                            uint8_t row, uint8_t col, uint8_t value)
{
    uint8_t i, r, c, r0, c0;
    if (!ValidShape(n, br, bc) || row >= n || col >= n || value == 0U || value > n)
        return 0U;
    for (i = 0U; i < n; i++)
    {
        if (i != col && board[row][i] == value) return 0U;
        if (i != row && board[i][col] == value) return 0U;
    }
    r0 = (uint8_t)((row / br) * br);
    c0 = (uint8_t)((col / bc) * bc);
    for (r = r0; r < (uint8_t)(r0 + br); r++)
    {
        for (c = c0; c < (uint8_t)(c0 + bc); c++)
        {
            if ((r != row || c != col) && board[r][c] == value) return 0U;
        }
    }
    return 1U;
}

uint8_t SudokuRules_IsCompleteValid(const uint8_t board[9][9], uint8_t n,
                                    uint8_t br, uint8_t bc)
{
    uint8_t r, c, val;
    if (!ValidShape(n, br, bc)) return 0U;
    for (r = 0U; r < n; r++)
    {
        for (c = 0U; c < n; c++)
        {
            val = board[r][c];
            if (!SudokuRules_IsLegal(board, n, br, bc, r, c, val)) return 0U;
        }
    }
    return 1U;
}


static uint8_t CountRecursive(uint8_t board[9][9], uint8_t n,
                              uint8_t br, uint8_t bc, uint32_t *budget)
{
    uint8_t r, c, val, count, bestCount = 10U, bestR = 0U, bestC = 0U;
    uint16_t mask, bestMask = 0U;
    uint8_t found = 0U, solutions = 0U;
    if (*budget == 0U) return 2U; 
    (*budget)--;
    for (r = 0U; r < n; r++)
    {
        for (c = 0U; c < n; c++)
        {
            if (board[r][c] != 0U) continue;
            found = 1U;
            mask = 0U;
            count = 0U;
            for (val = 1U; val <= n; val++)
            {
                if (SudokuRules_IsLegal((const uint8_t (*)[9])board, n, br, bc, r, c, val))
                {
                    mask |= (uint16_t)(1U << val);
                    count++;
                }
            }
            if (count == 0U) return 0U;
            if (count < bestCount)
            {
                bestCount = count;
                bestMask = mask;
                bestR = r;
                bestC = c;
            }
        }
    }
    if (found == 0U) return 1U;
    for (val = 1U; val <= n; val++)
    {
        if ((bestMask & (1U << val)) == 0U) continue;
        board[bestR][bestC] = val;
        solutions = (uint8_t)(solutions + CountRecursive(board, n, br, bc, budget));
        board[bestR][bestC] = 0U;
        if (solutions >= 2U) return 2U;
    }
    return solutions;
}

uint8_t SudokuRules_CountSolutions(const uint8_t original[9][9], uint8_t n,
                                    uint8_t br, uint8_t bc)
{
    uint8_t board[9][9];
    uint32_t budget = 250000U;
    if (!ValidShape(n, br, bc)) return 0U;
    memcpy(board, original, sizeof(board));
    return CountRecursive(board, n, br, bc, &budget);
}
