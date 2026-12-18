# STM32 Sudoku Game with Web Interface

A Sudoku game built on the **STM32F411RE** microcontroller, paired with a companion web interface for displaying game state and interacting with the board.

## Tech Stack & Hardware
- **Embedded:** C, STM32F411RE (Nucleo-F411RE), STM32CubeIDE
- **Peripherals / Modules:** GPIO, UART, I2C, ADC, Timer, Button, LED, 7-Segment Display, Light Sensor
- **Web Interface:** HTML, CSS, JavaScript, Node.js (`server.js`)

## Project Structure
- `Code/SudokuSTM32/` — Bare-metal C firmware (`Inc/`, `Src/`)
- `Code/SudokuWeb/` — Web UI and Node.js server (`index.html`, `app.js`, `style.css`, `server.js`, `assets/`, `images/`)

## How to Run
### Firmware (STM32CubeIDE)
1. Open **STM32CubeIDE** and import `Code/SudokuSTM32/` as an existing project.
2. Build and flash the firmware to an **STM32F411RE** board.

### Web Interface
1. Navigate to `Code/SudokuWeb/`:
   ```bash
   cd Code/SudokuWeb
