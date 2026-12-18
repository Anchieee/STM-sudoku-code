#ifndef CONFIG_H
#define CONFIG_H
#include <stdint.h>


#define MAX_BOARD_SIZE               9U
#define GAME_TIME_SECONDS          300U
#define LED_STAGE_SECONDS           75U

#define BUTTON_DEBOUNCE_MS          40U

#define BUTTON_RELEASE_STABLE_MS    40U

#define BUTTON_REARM_GUARD_MS       35U
#define ADC_SAMPLE_PERIOD_MS        40U


#define MENU_SLEEP_MS           300000UL

#define GAME_IDLE_PAUSE_MS       75000UL

#define POT_ACTIVITY_DELTA         64U


#define LIGHT_DARK_THRESHOLD_LUX_X10    300U
#define LIGHT_BRIGHT_THRESHOLD_LUX_X10  500U
#endif
