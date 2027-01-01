# RTMON

RTMON (Real-Time Monitor) measures how quickly an STM32F103 responds to an interrupt and how CPU load and interrupt priority affect that response time.

It compares three modes. The first has no added load. The second adds load and gives the measured interrupt the highest priority. The third keeps the same load but uses the lowest priority. On my board, the average response time was about 0.5 µs in the first two modes. In the third, individual responses took up to 41 µs.

The most important part is one white jumper wire. It connects an output pin of the STM32 to one of its own input pins. The chip sends a signal through this wire and measures how long it takes to respond. It also creates the load itself, with a second timer.

The project is written in bare-metal C with no HAL, no CMSIS and no RTOS. The repository includes the register definitions, startup code and linker script.

## Results

I ran the test six times on one board at 72 MHz. Each mode ran for about one second per run. A response slower than 5 µs counts as late.

| Mode | Load | Priority | Average per run (µs) | Slowest (µs) | Late |
|---|---|---|---|---|---|
| 0 | off | 0 (highest) | 0.46 to 0.47 | 0.54 | 0 of 11,996 |
| 1 | 40 µs | 0 (highest) | 0.46 | 0.54 | 0 of 12,018 |
| 2 | 40 µs | 15 (lowest) | 2.35 to 2.67 | 40.90 | 1,085 of 12,007 |

The load is the same in modes 1 and 2. Only the priority changes.

In mode 2, the average response time stayed below 3 µs in all six runs, comfortably within the 5 µs limit. However, 9% of the individual responses were late, and the slowest took 40.90 µs. The average alone does not show this, so RTMON also records the slowest response and counts the late ones.

The late rate matches the timing of the load. The load repeats every 416.5 µs, and a signal that arrives in its first 35 µs has to wait longer than the limit. That gives 8.4%, before interrupt entry and exit are added. A longer test measured 8.7%.

The first two runs were recorded without the OLED display and the external flash. Both were connected for the remaining four.

Each run and two longer tests are in [measurements.md](measurements.md).

## How it works

### Measuring the response time

Timer 3 → PB1 → white jumper → PA2 → interrupt handler reads Timer 3

1. Timer 3 counts from 0 to 35,999 at 72 MHz and starts again. This takes 500 µs.
2. At 18,000, the timer raises pin PB1. This happens in hardware, so a busy CPU cannot delay it.
3. The jumper carries the signal to PA2, an external interrupt input (EXTI2).
4. The interrupt handler reads the same timer on entry. The difference between the two counts is the response time. For example, 18,033 means 33 ticks, or 0.46 µs.

The test repeats 2000 times per second. One tick is 13.9 ns.

The measurement includes the signal travelling through both pins, interrupt entry and the instructions executed before the timer is read. It is therefore not the latency of the CPU core alone.

### Creating the load

Timer 1 interrupts the CPU every 416.5 µs. Its handler waits in a loop until 40 µs have passed since the timer restarted. This interrupt has priority 4. On this chip, a lower number means a higher priority.

In mode 1, the measured interrupt has priority 0 and can interrupt the load. In mode 2, it has priority 15. If the signal arrives during the load, it has to wait until the load is finished.

The two timer periods, 29,989 and 36,000 ticks, share no common factor. This way the signal does not always meet the load at the same point.

### Other tasks

Timer 2 ticks 50 times per second. On each tick, the main loop checks the buttons, reads the potentiometer and the light sensor through the ADC, and adjusts the brightness of the green LED using PWM. It refreshes the display 5 times per second. Between ticks, it handles serial commands and saves results to flash.

These tasks run in all three modes, so mode 0 means no added load, not an idle CPU.

### Hardware

I built it on a breadboard with a Blue Pill (STM32F103C6T6, 32 KB flash, 10 KB RAM, 8 MHz crystal). The board is powered over USB, and the other parts run at 3.3 V.

| Part | Connection | What it does |
|---|---|---|
| White jumper wire | PB1 to PA2 | carries the test signal |
| CH340 USB serial adapter | PA9 to RXD, PA10 to TXD, GND to GND | commands and results |
| SSD1306 display, 128×64 | PB6 to SCL, PB7 to SDA, address 0x3C | shows the live results over I²C |
| W25Q32 flash | PA4 to CS, PA5 to CLK, PA6 to DO, PA7 to DI | keeps the results across power cycles, over SPI |
| Two buttons | PB12 and PB13 to GND | next mode, run the test |
| Yellow LED | PB9 | the load is on |
| Red LED | PB8 | a response was just late |
| Green LED | PB0 | dimmed with PWM |
| 10 kΩ potentiometer | PA0 to the middle pin, outer pins to 3.3 V and GND | sets the brightness of the green LED |
| Light sensor (LDR) | between 3.3 V and PA1, with 10 kΩ from PA1 to GND | dims the display in the dark |

Each LED has a 330 Ω resistor. The buttons use the pull-ups inside the chip.

The measurement only needs the board, the jumper and the serial adapter. The rest is optional.

## Build and run

You need `make`, `arm-none-eabi-gcc`, STM32CubeProgrammer, a board with an 8 MHz crystal and a 3.3 V USB serial adapter.

If you connect a W25Q32, note that the log uses its first 64 KB and overwrites what is there.

1. Run `make` in the main folder of the repository.
2. Connect the jumper and the serial adapter as in the table above. Leave the adapter's VCC pin unconnected and power the board over its own USB port.
3. Set BOOT0 to 1, keep BOOT1 at 0 and reset the board.
4. In STM32CubeProgrammer, connect over UART at 115200 baud with even parity and write `rtmon.hex`.
5. Disconnect STM32CubeProgrammer, set BOOT0 back to 0 and reset the board.
6. Open the serial port at 115200 baud, 8N1, then type `RUN` and press Enter.

The results appear after about three seconds. This is the output of the first run. The "missed" column counts the late responses.

```
Scenario (us)        min     avg     max  jitter   missed
NO LOAD             0.46    0.46    0.54    0.08   0/1998
LOAD, HIGH PRIO     0.46    0.46    0.54    0.08   0/2000
LOAD, LOW PRIO      0.46    2.65   40.90   40.44   188/2000
```

| Command | Action |
|---|---|
| `RUN` | compare the three modes |
| `MODE 0`, `MODE 1`, `MODE 2` | stay in one mode |
| `SET 5` | set the limit, 1 to 400 µs |
| `LOAD 40` | set the length of the load, 5 to 200 µs |
| `STATUS` | show the statistics and the state of the hardware |
| `DUMP` | list the last 12 results saved in flash |
| `HELP` | list all commands |

The command handling can also be tested without a board. On Windows with Visual Studio, run `test/run.ps1`.

## Limits

* The slowest time is the slowest I saw on one board, not a guaranteed worst case.
* Single measurements are not stored, so the distribution is not visible.
* Responses of 500 µs or longer would wrap around and read too short.
* In mode 2, the other interrupts in the program can also delay the response.
* The timing has not been checked with an oscilloscope or logic analyzer.

The results come from v1.0. In v1.1, `RESET` is refused while a test is running, because it used to clear the statistics halfway through. A mode change no longer causes a false missing signal warning, and a mode without any samples shows `NO SIGNAL` instead of zeros. This version compiles with `arm-none-eabi-gcc` 14.2 and passes the PC test, but it has not run on the board yet.

## Future work

I am still working on RTMON. These are the next steps.

* Change the load from 5 to 200 µs and plot the measured late rate next to the calculated one.
* Map the delay at every position. The two timers repeat the same pattern about every 15 seconds. In that time, the signal meets the load once at each of its 29,989 possible positions, one clock cycle apart. Recording the delay at each position would show the whole pattern instead of a sample.
* Let the board configure itself. It would test different priorities and loads, then choose settings that gave no late responses.
* Run the same test on a RISC-V processor that I plan to design. In simulation, I could follow each clock cycle of the response and change the interrupt hardware itself, not only its priority.
