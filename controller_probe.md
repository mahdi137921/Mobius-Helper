# Controller probe and serial upload

## Adapter to input board (used for both running and uploading)
| Adapter | Pro Micro |
|---|---|
| GND (black) | GND |
| 5V (red) | VCC |
| RXD (green) | TXO |
| TXD (white) | RXI |

Assumes a 5 V, 16 MHz board. No multiplexer pins are used.

## Upload
1. Arduino IDE: board "Arduino Leonardo", Sketch > Export Compiled Binary.
2. Close the web app and Serial Monitor.
3. Run `flash_serial.ps1` with the adapter's COM port. Do not use the IDE Upload button.

## Data (57600 baud)
`R` then 46 values: 0-15 A0 mux, 16-19 A2 mux, 20-35 A1 mux, 36-45 pin 6 mux.