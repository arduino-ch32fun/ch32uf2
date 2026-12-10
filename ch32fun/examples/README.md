# CH32UF2 examples for ch32fun

These are applications for boards with CH32UF2 already installed in system flash. Each directory builds with the upstream ch32fun Makefile. By default the examples look for a ch32fun checkout next to the CH32UF2 checkout. Set `CH32FUN` to the directory containing `ch32fun.mk` if your checkout is elsewhere.

| Example | Target | How to try it |
| --- | --- | --- |
| [V103 double reset](v103_double_reset/) | CH32V103R8T6 | Connect an active-high LED and series resistor to PA0. The LED blinks while the application monitors the 500 ms window. Press RESET twice within that window to start CH32UF2. |
| [V203 button entry](v203_button_entry/) | CH32V203C8T6 | Connect a momentary switch from PA0 to GND. Press it while the application is running to start CH32UF2. |
| [V203 UART entry](v203_uart_entry/) | CH32V203C8T6 | Connect a 3.3 V UART to PA9 (TX), PA10 (RX), and GND. At 115200 baud, 8N1, send an uppercase `B`. |
| [V208 port report](v208_port_report/) | CH32V208WBU6 | Read USART1 TX on PA9 at 115200 baud, 8N1. The application prints the USB controller from the installed loader's marker. |
| [V208 CDC touch and double reset](v208_cdc_touch/) | CH32V208WBU6 | Connect the port that matches the installed loader. Press RESET twice within 500 ms or use 1200-baud CDC touch. |
| [V307 CDC touch and double reset](v307_cdc_touch/) | CH32V307VCT6 EVT | Connect P6 (USB-HS). Press RESET twice within 500 ms or use 1200-baud CDC touch. |

From the CH32UF2 repository root, build an example with:

```sh
make -C ch32fun/examples/v103_double_reset CH32FUN=/path/to/ch32fun/ch32fun
```

The default target writes the application binaries to the example directory. Use the explicit `flash` target to upload application flash with the upstream programmer.

## V208 1200-baud touch

Build for USBFS on PB6/PB7 or USBD on PA11/PA12:

```sh
make -C ch32fun/examples/v208_cdc_touch USB_PORT=fs
make -C ch32fun/examples/v208_cdc_touch USB_PORT=fsdev
```

Both commands write `v208_cdc_touch.bin`. The example builds one upstream CDC driver at a time and checks that choice against the loader's port marker on startup. If the marker identifies the other port, USART1 reports the mismatch. Older loaders with no port tag use the build's selected port.

## V307 USB-HS CDC touch and double reset

Build the example for the EVT board's P6 connector and 8 MHz crystal. The matching system bootloader target is `ch32v307_evt_hs`.

```sh
make -C ch32fun/examples/v307_cdc_touch CH32FUN=/path/to/ch32fun/ch32fun
```

Both entry methods are enabled in the same application. Use `TARGET_MCU_MEMORY_SPLIT` to match the board's configured flash and SRAM split if it differs from the ch32fun split 3 default used here.

## Trigger CDC touch on Linux

Use the CDC device assigned to the application. This command opens and closes it with hangup enabled:

```sh
stty -F /dev/ttyACM0 1200 hupcl
```

The application should disconnect and the CH32UF2 drive should appear. The CDC data endpoints are idle in this example.
