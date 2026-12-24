# Controller probe

Sends raw readings from the input Pro Micro through a USB-to-serial adapter.

## Wiring when running (adapter to input board)
| Adapter | Pro Micro |
|---|---|
| GND (black) | GND |
| 5V (red) | VCC |
| RXD (green) | TXO (pin 1) |

The adapter's TXD is not needed. Remove the ISP wires and any other power first.
This assumes a 5 V, 16 MHz board.

## Format (57600 baud)
`R` followed by 46 comma-separated values:
0-15 = A0 mux, 16-19 = A2 mux, 20-35 = A1 mux, 36-45 = pin 6 mux (digital).
The control-to-channel mapping is made in the web app and saved in the browser.