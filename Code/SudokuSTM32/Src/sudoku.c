#include <stdint.h>
#include <string.h>

#define STM32F411xE
#include "stm32f4xx.h"

#include "sudoku.h"
#include "config.h"
#include "button.h"
#include "uart.h"
#include "adc_level.h"
#include "game_timer.h"
#include "sevenseg.h"
#include "led.h"
#include "light_sensor.h"
#include "sudoku_rules.h"


#define STATE_SELECT_LEVEL 0U
#define STATE_MENU_SLEEP   1U
#define STATE_PLAYING      2U
#define STATE_PAUSED       3U
#define STATE_MISTAKE      4U
#define STATE_WIN          5U
#define STATE_LOST         6U

#define PAUSE_MANUAL 0U
#define PAUSE_IDLE   1U
#define PAUSE_DARK   2U
#define LOSS_MISTAKES 0U
#define LOSS_TIMEOUT  1U


#define RESULT_PHASE_MEME      0U
#define RESULT_PHASE_CHOICE    1U
#define RESULT_PHASE_COMPLETE  2U
#define CHOICE_LEFT            0U 
#define CHOICE_RIGHT           1U 

static volatile uint8_t gameState = STATE_SELECT_LEVEL;
static uint8_t boardSize = 0U, blockRows = 0U, blockCols = 0U;
static uint8_t board[MAX_BOARD_SIZE][MAX_BOARD_SIZE];
static uint8_t puzzleGiven[MAX_BOARD_SIZE][MAX_BOARD_SIZE];

static uint8_t solutionFull[MAX_BOARD_SIZE][MAX_BOARD_SIZE];
static uint8_t selectedRow = 0U, selectedColumn = 0U, selectedNumber = 1U;
static uint8_t mistakes = 0U, pauseReason = PAUSE_MANUAL, lossReason = LOSS_MISTAKES;
static uint8_t resultPhase = RESULT_PHASE_MEME;
static uint8_t choiceSide = CHOICE_RIGHT; 
static uint8_t choiceArmed = 0U; 
static uint32_t menuActivityMs = 0U, gameActivityMs = 0U;
static uint16_t lastPotActivityRaw = 0U;
static uint32_t randomState = 0xA341316CU;
static uint32_t previousPuzzleHash = 0U;
static uint8_t previousPuzzleSize = 0U;

static const uint8_t solution4[4][4] =
{
    {1U, 2U, 3U, 4U},
    {3U, 4U, 1U, 2U},
    {2U, 1U, 4U, 3U},
    {4U, 3U, 2U, 1U}
};

static const uint8_t solution6[6][6] =
{
    {1U, 2U, 3U, 4U, 5U, 6U},
    {4U, 5U, 6U, 1U, 2U, 3U},
    {2U, 3U, 4U, 5U, 6U, 1U},
    {5U, 6U, 1U, 2U, 3U, 4U},
    {3U, 4U, 5U, 6U, 1U, 2U},
    {6U, 1U, 2U, 3U, 4U, 5U}
};

static const uint8_t solution9[9][9] =
{
    {5U, 3U, 4U, 6U, 7U, 8U, 9U, 1U, 2U},
    {6U, 7U, 2U, 1U, 9U, 5U, 3U, 4U, 8U},
    {1U, 9U, 8U, 3U, 4U, 2U, 5U, 6U, 7U},
    {8U, 5U, 9U, 7U, 6U, 1U, 4U, 2U, 3U},
    {4U, 2U, 6U, 8U, 5U, 3U, 7U, 9U, 1U},
    {7U, 1U, 3U, 9U, 2U, 4U, 8U, 5U, 6U},
    {9U, 6U, 1U, 5U, 3U, 7U, 2U, 8U, 4U},
    {2U, 8U, 7U, 4U, 1U, 9U, 6U, 3U, 5U},
    {3U, 4U, 5U, 2U, 8U, 6U, 1U, 7U, 9U}
};


static uint32_t Random_Next(void)
{
    uint32_t x = randomState;

    x ^= x << 13U;
    x ^= x >> 17U;
    x ^= x << 5U;

    if (x == 0U)
    {
        x = 0x6D2B79F5U;
    }

    randomState = x;
    return x;
}

static uint8_t Random_Range(uint8_t maxExclusive)
{
    if (maxExclusive == 0U)
    {
        return 0U;
    }

    return (uint8_t)(Random_Next() % maxExclusive);
}

static void Web_SendScreen(const char *s)
{ UART_SendString("WEB:SCREEN:"); UART_SendString(s); UART_SendString("\r\n"); }
static void Web_SendStatus(void)
{
    const char *s = "SELECT_LEVEL";
    if (gameState == STATE_MENU_SLEEP) s = "MENU_SLEEP";
    else if (gameState == STATE_PLAYING) s = "PLAYING";
    else if (gameState == STATE_PAUSED)
    {
        if (LightSensor_HasValidReading() && LightSensor_IsDark()) s = "PAUSED_DARK";
        else if (pauseReason == PAUSE_IDLE) s = "PAUSED_IDLE";
        else s = "PAUSED";
    }
    else if (gameState == STATE_MISTAKE) s = "MISTAKE";
    else if (gameState == STATE_WIN) s = "WIN";
    else if (gameState == STATE_LOST) s = "LOST";
    UART_SendString("WEB:STATUS:"); UART_SendString(s); UART_SendString("\r\n");
}
static void Web_SendLevel(void)
{ UART_SendString("WEB:LEVEL:"); UART_SendUInt(boardSize); UART_SendString("\r\n"); }
static void Web_SendCursor(void)
{
    UART_SendString("WEB:CURSOR:"); UART_SendUInt(selectedRow);
    UART_SendChar(':'); UART_SendUInt(selectedColumn); UART_SendString("\r\n");
}
static void Web_SendNumber(void)
{ UART_SendString("WEB:NUMBER:"); UART_SendUInt(selectedNumber); UART_SendString("\r\n"); }
static void Web_SendTime(void)
{ UART_SendString("WEB:TIME:"); UART_SendUInt(GameTimer_GetRemaining()); UART_SendString("\r\n"); }
static void Web_SendMistakes(void)
{ UART_SendString("WEB:MISTAKES:"); UART_SendUInt(mistakes); UART_SendString(":3\r\n"); }
static void Web_SendLux(void)
{
    uint16_t x10;
    if (!LightSensor_HasValidReading()) { UART_SendString("WEB:LUX:WAITING\r\n"); return; }
    x10 = LightSensor_GetLuxX10();
    UART_SendString("WEB:LUX:"); UART_SendUInt(x10 / 10U);
    UART_SendChar('.'); UART_SendChar((char)('0' + (x10 % 10U)));
    UART_SendString("\r\n");
}
static void Web_SendBoard(void)
{
    uint8_t r, c;
    UART_SendString("WEB:BOARD:"); UART_SendUInt(boardSize); UART_SendChar(':');
    for (r = 0U; r < boardSize; r++)
        for (c = 0U; c < boardSize; c++) UART_SendChar((char)('0' + board[r][c]));
    UART_SendString("\r\n");
}
static void Web_SendGiven(void)
{
    uint8_t r, c;
    UART_SendString("WEB:GIVEN:"); UART_SendUInt(boardSize); UART_SendChar(':');
    for (r = 0U; r < boardSize; r++)
        for (c = 0U; c < boardSize; c++) UART_SendChar(puzzleGiven[r][c] ? '1' : '0');
    UART_SendString("\r\n");
}
static void Web_SendFeedback(const char *s)
{ UART_SendString("WEB:FEEDBACK:"); UART_SendString(s); UART_SendString("\r\n"); }
static void Web_SendLossReason(void)
{
    UART_SendString("WEB:LOSS_REASON:");
    UART_SendString(lossReason == LOSS_TIMEOUT ? "TIMEOUT" : "MISTAKES");
    UART_SendString("\r\n");
}
static void Web_SendResultPhase(void)
{
    const char *label = "MEME";
    if (resultPhase == RESULT_PHASE_CHOICE) label = "CHOICE";
    else if (resultPhase == RESULT_PHASE_COMPLETE) label = "COMPLETE";
    UART_SendString("WEB:RESULT_PHASE:");
    UART_SendString(label);
    UART_SendString("\r\n");
}
static void Web_SendChoice(void)
{
    UART_SendString("WEB:CHOICE:");
    UART_SendString(choiceSide == CHOICE_RIGHT ? "RIGHT:" : "LEFT:");
    UART_SendChar(choiceArmed != 0U ? '1' : '0');
    UART_SendString("\r\n");
}
static void Web_SendFullState(void)
{
    UART_SendString("WEB:READY\r\n");
    if (gameState == STATE_SELECT_LEVEL || gameState == STATE_MENU_SLEEP)
    {
        Web_SendScreen(gameState == STATE_MENU_SLEEP ? "SLEEP" : "MENU");
        Web_SendStatus(); Web_SendLux(); return;
    }
    Web_SendScreen("GAME"); Web_SendLevel(); Web_SendBoard(); Web_SendGiven();
    Web_SendCursor(); Web_SendNumber(); Web_SendTime(); Web_SendMistakes();
    Web_SendLux();
    if (gameState == STATE_LOST) Web_SendLossReason();
    if (gameState == STATE_WIN || gameState == STATE_LOST)
    {
        Web_SendResultPhase();
        if (resultPhase == RESULT_PHASE_CHOICE) Web_SendChoice();
    }
    Web_SendStatus();
}


static void SwapRows(uint8_t a, uint8_t b)
{
    uint8_t col;

    if (a == b)
    {
        return;
    }

    for (col = 0U; col < boardSize; col++)
    {
        uint8_t temp = solutionFull[a][col];
        solutionFull[a][col] = solutionFull[b][col];
        solutionFull[b][col] = temp;
    }
}

static void SwapColumns(uint8_t a, uint8_t b)
{
    uint8_t row;

    if (a == b)
    {
        return;
    }

    for (row = 0U; row < boardSize; row++)
    {
        uint8_t temp = solutionFull[row][a];
        solutionFull[row][a] = solutionFull[row][b];
        solutionFull[row][b] = temp;
    }
}

static void SwapRowGroups(uint8_t g1, uint8_t g2)
{
    uint8_t i;

    if (g1 == g2)
    {
        return;
    }

    for (i = 0U; i < blockRows; i++)
    {
        SwapRows((uint8_t)(g1 * blockRows + i),
                 (uint8_t)(g2 * blockRows + i));
    }
}

static void SwapColumnGroups(uint8_t g1, uint8_t g2)
{
    uint8_t i;

    if (g1 == g2)
    {
        return;
    }

    for (i = 0U; i < blockCols; i++)
    {
        SwapColumns((uint8_t)(g1 * blockCols + i),
                    (uint8_t)(g2 * blockCols + i));
    }
}

static void LoadBaseSolution(uint8_t level)
{
    uint8_t row;
    uint8_t col;

    for (row = 0U; row < boardSize; row++)
    {
        for (col = 0U; col < boardSize; col++)
        {
            if (level == 1U)
            {
                solutionFull[row][col] = solution4[row][col];
            }
            else if (level == 2U)
            {
                solutionFull[row][col] = solution6[row][col];
            }
            else
            {
                solutionFull[row][col] = solution9[row][col];
            }
        }
    }
}

static void ShuffleSolution(void)
{
    uint8_t n;
    uint8_t rowGroupCount = (uint8_t)(boardSize / blockRows);
    uint8_t colGroupCount = (uint8_t)(boardSize / blockCols);

    for (n = 0U; n < 24U; n++)
    {
        uint8_t group;
        uint8_t a;
        uint8_t b;

        group = Random_Range(rowGroupCount);
        a = (uint8_t)(group * blockRows + Random_Range(blockRows));
        b = (uint8_t)(group * blockRows + Random_Range(blockRows));
        SwapRows(a, b);

        group = Random_Range(colGroupCount);
        a = (uint8_t)(group * blockCols + Random_Range(blockCols));
        b = (uint8_t)(group * blockCols + Random_Range(blockCols));
        SwapColumns(a, b);

        SwapRowGroups(Random_Range(rowGroupCount), Random_Range(rowGroupCount));
        SwapColumnGroups(Random_Range(colGroupCount), Random_Range(colGroupCount));
    }
}

static void CreatePuzzle(void)
{
    uint8_t positions[81];
    uint8_t n = (uint8_t)(boardSize * boardSize);
    uint8_t target = boardSize == 4U ? 7U : (boardSize == 6U ? 16U : 40U);
    uint8_t i, r, c, save, removed = 0U;
    for (r = 0U; r < boardSize; r++)
        for (c = 0U; c < boardSize; c++) board[r][c] = solutionFull[r][c];
    for (i = 0U; i < n; i++) positions[i] = i;
    for (i = n; i > 1U; i--)
    {
        uint8_t j = Random_Range(i);
        uint8_t temp = positions[i - 1U]; positions[i - 1U] = positions[j]; positions[j] = temp;
    }
    for (i = 0U; i < n && removed < target; i++)
    {
        r = (uint8_t)(positions[i] / boardSize);
        c = (uint8_t)(positions[i] % boardSize);
        save = board[r][c]; board[r][c] = 0U;
        if (SudokuRules_CountSolutions((const uint8_t (*)[9])board, boardSize, blockRows, blockCols) == 1U)
            removed++;
        else board[r][c] = save;
    }
    for (r = 0U; r < boardSize; r++)
        for (c = 0U; c < boardSize; c++) puzzleGiven[r][c] = board[r][c];
}


static uint32_t PuzzleHash(void)
{
    uint8_t r, c;
    uint32_t h = 2166136261UL;
    for (r = 0U; r < boardSize; r++)
        for (c = 0U; c < boardSize; c++)
            h = (h ^ (uint32_t)board[r][c]) * 16777619UL;
    return h;
}
static void NoteActivity(void)
{ gameActivityMs = Millis_Get(); }

static void EnterMenu(void)
{
    gameState = STATE_SELECT_LEVEL;
    boardSize = 0U; selectedRow = selectedColumn = 0U; selectedNumber = 1U;
    mistakes = 0U; pauseReason = PAUSE_MANUAL;
    resultPhase = RESULT_PHASE_MEME; choiceSide = CHOICE_RIGHT; choiceArmed = 0U;
    menuActivityMs = Millis_Get();
    LED_Time_AllOff(); SevenSegment_Show(0U);
    Web_SendFullState();
}

static void WakeMenu(void)
{
    if (gameState != STATE_MENU_SLEEP) return;
    gameState = STATE_SELECT_LEVEL;
    menuActivityMs = Millis_Get();
    Web_SendScreen("MENU"); Web_SendStatus();
}

static void SelectLevel(uint8_t level)
{
    if (level == 1U) { boardSize = 4U; blockRows = 2U; blockCols = 2U; }
    else if (level == 2U) { boardSize = 6U; blockRows = 2U; blockCols = 3U; }
    else { boardSize = 9U; blockRows = 3U; blockCols = 3U; }
    
    randomState ^= Millis_Get() ^ ((uint32_t)ADC_Level_GetRaw() << 16U) ^
                   ((uint32_t)level * 0x9E3779B9U);
    if (!randomState) randomState = 0xA341316CU;
    {
        uint8_t attempt;
        uint32_t fingerprint = 0U;
        for (attempt = 0U; attempt < 6U; attempt++)
        {
            LoadBaseSolution(level); ShuffleSolution(); CreatePuzzle();
            fingerprint = PuzzleHash();
            if (previousPuzzleSize != boardSize || fingerprint != previousPuzzleHash)
                break;
            randomState ^= (Random_Next() + 0x9E3779B9U);
        }
        previousPuzzleHash = fingerprint;
        previousPuzzleSize = boardSize;
    }
    selectedRow = selectedColumn = 0U;
    selectedNumber = ADC_Level_MapToNumber(boardSize);
    lastPotActivityRaw = ADC_Level_GetRaw();
    mistakes = 0U; pauseReason = PAUSE_MANUAL;
    resultPhase = RESULT_PHASE_MEME; choiceSide = CHOICE_RIGHT; choiceArmed = 0U;
    SevenSegment_Show(selectedNumber);
    GameTimer_Reset();
    gameState = STATE_PLAYING;
    NoteActivity(); Web_SendFullState();
}

static void MoveColumn(void)
{
    if (gameState != STATE_PLAYING) return;
    selectedColumn = (uint8_t)((selectedColumn + 1U) % boardSize);
    Web_SendCursor();
}
static void MoveRow(void)
{
    if (gameState != STATE_PLAYING) return;
    selectedRow = (uint8_t)((selectedRow + 1U) % boardSize);
    Web_SendCursor();
}
static void TogglePause(void)
{
    if (gameState == STATE_PLAYING)
    {
        pauseReason = PAUSE_MANUAL; gameState = STATE_PAUSED;
        Web_SendStatus(); return;
    }
    if (gameState != STATE_PAUSED) return;
    if (LightSensor_HasValidReading() && LightSensor_IsDark())
    { Web_SendStatus(); Web_SendFeedback("TOO_DARK"); return; }
    gameState = STATE_PLAYING; pauseReason = PAUSE_MANUAL;
    selectedNumber = ADC_Level_MapToNumber(boardSize);
    SevenSegment_Show(selectedNumber); Web_SendNumber();
    NoteActivity(); Web_SendStatus(); Web_SendTime();
}
static void LoseGame(uint8_t reason)
{
    gameState = STATE_LOST; lossReason = reason;
    resultPhase = RESULT_PHASE_MEME;
    choiceSide = CHOICE_RIGHT; choiceArmed = 0U;
    LED_Time_AllOff(); Web_SendLossReason(); Web_SendResultPhase(); Web_SendStatus();
    Web_SendFeedback("LOST"); Web_SendTime();
}


static void RegisterMistake(void)
{
    if (mistakes < 3U) mistakes++;
    Web_SendMistakes();
    if (mistakes >= 3U)
    {
        LoseGame(LOSS_MISTAKES);
        return;
    }
    gameState = STATE_MISTAKE;
    Web_SendStatus();
    Web_SendFeedback("WRONG");
}

static void ConfirmNumber(void)
{
    uint8_t previousValue;

    if (gameState != STATE_PLAYING) return;
    if (puzzleGiven[selectedRow][selectedColumn] != 0U)
    {
        
        Web_SendFeedback("FIXED"); return;
    }
    if (board[selectedRow][selectedColumn] == selectedNumber)
    {
        Web_SendFeedback("ALREADY"); return;
    }


    if (!SudokuRules_IsLegal((const uint8_t (*)[9])board, boardSize, blockRows, blockCols,
                              selectedRow, selectedColumn, selectedNumber))
    {
        RegisterMistake();
        return;
    }

    previousValue = board[selectedRow][selectedColumn];
    board[selectedRow][selectedColumn] = selectedNumber;
    if (SudokuRules_CountSolutions((const uint8_t (*)[9])board, boardSize,
                                   blockRows, blockCols) == 0U)
    {
        board[selectedRow][selectedColumn] = previousValue;
        RegisterMistake();
        return;
    }

    Web_SendBoard();
    if (SudokuRules_IsCompleteValid((const uint8_t (*)[9])board, boardSize, blockRows, blockCols))
    {
        gameState = STATE_WIN;
        resultPhase = RESULT_PHASE_MEME;
        choiceSide = CHOICE_RIGHT; choiceArmed = 0U;
        LED_Time_AllOff();
        Web_SendResultPhase(); Web_SendStatus();
        Web_SendFeedback("WIN");
    }
    else Web_SendFeedback("CORRECT");
}
static void AckMistake(void)
{
    if (gameState != STATE_MISTAKE) return;
    gameState = STATE_PLAYING; NoteActivity();
    Web_SendStatus();
}


static void AckResultMeme(void)
{
    if ((gameState != STATE_WIN && gameState != STATE_LOST) ||
        resultPhase != RESULT_PHASE_MEME) return;
    resultPhase = (gameState == STATE_WIN && boardSize == 9U) ?
                  RESULT_PHASE_COMPLETE : RESULT_PHASE_CHOICE;
    choiceSide = CHOICE_RIGHT; choiceArmed = 0U;
    Web_SendResultPhase();
    if (resultPhase == RESULT_PHASE_CHOICE) Web_SendChoice();
}


static void SelectResultChoice(uint8_t side, uint8_t hoverOnly)
{
    uint8_t oldSide;
    if ((gameState != STATE_WIN && gameState != STATE_LOST) ||
        resultPhase != RESULT_PHASE_CHOICE) return;
    oldSide = choiceSide;
    if (hoverOnly)
    {
        if (oldSide != side || choiceArmed != 0U)
        {
            choiceSide = side; choiceArmed = 0U;
            Web_SendChoice();
        }
        return;
    }
    if (oldSide == side && choiceArmed != 0U)
    {
        
        if (side == CHOICE_LEFT)
        {
            EnterMenu();
        }
        else if (gameState == STATE_LOST)
        {
            SelectLevel(boardSize == 4U ? 1U : boardSize == 6U ? 2U : 3U);
        }
        else if (boardSize < 9U)
        {
            SelectLevel(boardSize == 4U ? 2U : 3U);
        }
        return;
    }
    choiceSide = side; choiceArmed = 1U;
    Web_SendChoice();
}
static void AckCompletion(void)
{
    if (gameState == STATE_WIN && boardSize == 9U &&
        resultPhase == RESULT_PHASE_COMPLETE) EnterMenu();
}

static void HandleButtonEvents(uint8_t events)
{
    if (events == BUTTON_EVENT_NONE) return;
    if (gameState == STATE_MENU_SLEEP) { WakeMenu(); return; } 
    if (gameState == STATE_SELECT_LEVEL)
    {
        menuActivityMs = Millis_Get();
        if (events & BUTTON_EVENT_PA10) SelectLevel(1U);
        else if (events & BUTTON_EVENT_PB3) SelectLevel(2U);
        else if (events & BUTTON_EVENT_PB5) SelectLevel(3U);
        return;
    }
    if (gameState == STATE_MISTAKE)
    { AckMistake(); return; } 
    if (gameState == STATE_WIN || gameState == STATE_LOST)
    {
        if (resultPhase == RESULT_PHASE_MEME) AckResultMeme();
        else if (resultPhase == RESULT_PHASE_COMPLETE) AckCompletion();
        else if (events & BUTTON_EVENT_PB5) SelectResultChoice(CHOICE_LEFT, 0U);
        else if (events & BUTTON_EVENT_PB4) SelectResultChoice(CHOICE_RIGHT, 0U);
        return;
    }
    if (gameState != STATE_PLAYING && gameState != STATE_PAUSED) return;
    NoteActivity();
    if (events & BUTTON_EVENT_PA10) MoveColumn();
    if (events & BUTTON_EVENT_PB3) MoveRow();
    if (events & BUTTON_EVENT_PB5) TogglePause();
    if (events & BUTTON_EVENT_PB4) ConfirmNumber();
}
static void HandleWebCommand(const char *command)
{
    if (strcmp(command, "CMD:SYNC") == 0) { Web_SendFullState(); return; }
    if (gameState == STATE_MENU_SLEEP)
    { WakeMenu(); return; } 
    if (gameState == STATE_MISTAKE)
    { if (strcmp(command, "CMD:ACK_MISTAKE") == 0) AckMistake(); return; }
    if (gameState == STATE_WIN || gameState == STATE_LOST)
    {
        if (strcmp(command, "CMD:ACK_RESULT") == 0) AckResultMeme();
        else if (strcmp(command, "CMD:ACK_COMPLETE") == 0) AckCompletion();
        else if (strcmp(command, "CMD:CHOICE:LEFT") == 0) SelectResultChoice(CHOICE_LEFT, 0U);
        else if (strcmp(command, "CMD:CHOICE:RIGHT") == 0) SelectResultChoice(CHOICE_RIGHT, 0U);
        else if (strcmp(command, "CMD:CHOICE:HOVER:LEFT") == 0) SelectResultChoice(CHOICE_LEFT, 1U);
        else if (strcmp(command, "CMD:CHOICE:HOVER:RIGHT") == 0) SelectResultChoice(CHOICE_RIGHT, 1U);
        return;
    }
    if (strcmp(command, "CMD:MENU") == 0) { EnterMenu(); return; }
    if (gameState == STATE_SELECT_LEVEL)
    {
        if (strcmp(command, "CMD:LEVEL:4") == 0) SelectLevel(1U);
        else if (strcmp(command, "CMD:LEVEL:6") == 0) SelectLevel(2U);
        else if (strcmp(command, "CMD:LEVEL:9") == 0) SelectLevel(3U);
        else if (strcmp(command, "CMD:WAKE") == 0) menuActivityMs = Millis_Get();
        return;
    }
    if (gameState != STATE_PLAYING && gameState != STATE_PAUSED) return;
    if (strcmp(command, "CMD:COLUMN") == 0) { NoteActivity(); MoveColumn(); }
    else if (strcmp(command, "CMD:ROW") == 0) { NoteActivity(); MoveRow(); }
    else if (strcmp(command, "CMD:PAUSE") == 0) { NoteActivity(); TogglePause(); }
    else if (strcmp(command, "CMD:CONFIRM") == 0) { NoteActivity(); ConfirmNumber(); }
}
void Sudoku_Init(void)
{
    gameState = STATE_SELECT_LEVEL;
    resultPhase = RESULT_PHASE_MEME; choiceSide = CHOICE_RIGHT; choiceArmed = 0U;
    boardSize = 0U; mistakes = 0U;
    menuActivityMs = gameActivityMs = Millis_Get();
    LED_Time_AllOff(); Web_SendFullState();
    GameTimer_SetAlarm(1U, menuActivityMs + MENU_SLEEP_MS);
}


static void ScheduleNextDeadline(void)
{
    uint8_t enabled = 0U;
    uint32_t deadline = 0U;
    uint32_t now = Millis_Get();

    if (gameState == STATE_SELECT_LEVEL)
    {
        deadline = menuActivityMs + MENU_SLEEP_MS;
        enabled = 1U;
    }
    else if (gameState == STATE_PLAYING)
    {
        deadline = gameActivityMs + GAME_IDLE_PAUSE_MS;
        enabled = 1U;
    }
GameTimer_SetAlarm(enabled, deadline);
}

void Sudoku_Process(void)
{
    uint32_t eventFlags = GameEvents_Take();
    uint32_t now;
    static uint8_t previouslyDark = 0xFFU;

    if ((eventFlags & GAME_EVENT_BUTTON) != 0U)
    {
        uint8_t buttons = Button_TakeEvents();
        if (buttons != BUTTON_EVENT_NONE) HandleButtonEvents(buttons);
    }

    if ((eventFlags & GAME_EVENT_UART) != 0U)
    {
        char command[48];
        if (UART_ReadLine(command, (uint8_t)sizeof(command)) != 0U)
            HandleWebCommand(command);
    }


    if ((eventFlags & GAME_EVENT_LDR) != 0U)
    {
        LightSensor_Tick();
        if (LightSensor_HasValidReading())
        {
            uint8_t darkNow = LightSensor_IsDark() != 0U ? 1U : 0U;
            if (gameState == STATE_PLAYING && darkNow)
            {
                pauseReason = PAUSE_DARK;
                gameState = STATE_PAUSED;
                Web_SendStatus();
            }
            else if (gameState == STATE_PAUSED && darkNow != previouslyDark)
            {
                Web_SendStatus();
            }
            previouslyDark = darkNow;
        }
    }

    if ((eventFlags & GAME_EVENT_POT) != 0U)
    {
        if (ADC_Level_TakeChanged() != 0U)
        {
            uint16_t raw = ADC_Level_GetRaw();
            uint16_t delta = raw > lastPotActivityRaw ?
                             (uint16_t)(raw - lastPotActivityRaw) :
                             (uint16_t)(lastPotActivityRaw - raw);
            if (gameState == STATE_PLAYING)
            {
                uint8_t mapped = ADC_Level_MapToNumber(boardSize);
                if (mapped != selectedNumber)
                {
                    selectedNumber = mapped;
                    SevenSegment_Show(selectedNumber);
                    Web_SendNumber();
                }
                if (delta >= POT_ACTIVITY_DELTA)
                {
                    lastPotActivityRaw = raw;
                    NoteActivity();
                }
            }
        }
    }

    
    now = Millis_Get();
    if (eventFlags & GAME_EVENT_ALARM)
    {
        if (gameState == STATE_SELECT_LEVEL &&
            (int32_t)(now - (menuActivityMs + MENU_SLEEP_MS)) >= 0)
        {
            gameState = STATE_MENU_SLEEP;
            Web_SendScreen("SLEEP");
            Web_SendStatus();
        }
        if (gameState == STATE_PLAYING &&
            (int32_t)(now - (gameActivityMs + GAME_IDLE_PAUSE_MS)) >= 0)
        {
            pauseReason = PAUSE_IDLE;
            gameState = STATE_PAUSED;
            Web_SendStatus();
        }
    }

    if ((eventFlags & GAME_EVENT_LUX_REPORT) != 0U) Web_SendLux();
    if ((eventFlags & GAME_EVENT_SECOND) != 0U && boardSize != 0U)
    {
        if (GameTimer_TakeSecondEvent() != 0U) Web_SendTime();
    }
    if ((eventFlags & GAME_EVENT_TIMEOUT) != 0U && gameState == STATE_PLAYING)
    {
        if (GameTimer_TakeTimeoutEvent() != 0U) LoseGame(LOSS_TIMEOUT);
    }
    else if ((eventFlags & GAME_EVENT_TIMEOUT) != 0U)
    {
        (void)GameTimer_TakeTimeoutEvent();
    }

    
    ScheduleNextDeadline();
}
uint8_t Sudoku_IsPlaying(void) { return gameState == STATE_PLAYING ? 1U : 0U; }
uint8_t Sudoku_GetBoardSize(void) { return boardSize; }
