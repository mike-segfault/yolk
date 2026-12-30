# Yolk 0.1: text terminal OS for ESP32

Yolk is a very small text terminal. It shows text on the screen.
You type commands on your computer. The ESP32 gets the commands through the USB cable.
The output shows on the screen and in the serial monitor.

The name comes from the yellow board.

![Yolk running help, mem, ls and cat in green text on a black screen](docs/screenshot.png)

*Simulated screenshot*

Board: ESP32-2432S028R ("Cheap Yellow Display", ILI9341 320x240).
Memory use: approximately 25 KB RAM, 340 KB flash.

## Commands

| Command | What it does |
|---|---|
| `help` | Shows all commands. |
| `info` | Shows chip, CPU and flash data. |
| `mem` | Shows free RAM. |
| `uptime` | Shows the time since start. |
| `clear` | Clears the screen. |
| `echo <text>` | Shows the text. |
| `bright 0-255` | Sets the screen backlight. |
| `ls [dir]` | Lists the files on the microSD card (FAT32). |
| `cat <file>` | Shows a text file from the card. Push `q` to stop. |
| `reboot` | Restarts the ESP32. |

## How to flash

1. Install VS Code and the PlatformIO extension. Or install the PlatformIO CLI (`pip install platformio`).
2. Copy the `yolk` folder to your computer.
3. Connect the board with a USB cable.
4. Open a terminal in the `yolk` folder.
5. Type `pio run -t upload`. The first build downloads the tools. This can take some minutes.
6. Type `pio device monitor`. This opens the serial monitor at 115200 baud.
7. Type `help` and push Enter.

If the upload does not start, push and hold the BOOT button on the board when the upload starts.

## If the screen is not correct

- Colors are wrong or the image is bad: in `platformio.ini`, change `ILI9341_2_DRIVER` to `ILI9341_DRIVER`.
- Colors are inverted: add `-D TFT_INVERSION_ON=1` to `build_flags`.
- Another screen: change the `TFT_*` pins in `platformio.ini` and the rotation in `src/board.h`.

## How to add a command

1. In `src/main.cpp`, write a function: `void cmdName(char *arg) { out("text\n"); }`.
2. Add one line to the `cmds[]` table: `{"name", cmdName, "help text"},`.

## License

MIT. See [LICENSE](LICENSE).
