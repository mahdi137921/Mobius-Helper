# Phase 2: upload the input board through TX/RX

[New][`bootloader/bootloader.c`]
```c
// Serial bootloader for ATmega32U4 @16 MHz on UART1 (57600). Lives at 0x7000.
// Build: avr-gcc -mmcu=atmega32u4 -DF_CPU=16000000UL -Os -Wl,--section-start=.text=0x7000
#include <avr/io.h>
#include <avr/boot.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <util/delay.h>

static int rx(uint16_t ms) {
  while (ms--) {
    for (uint8_t i = 0; i < 100; i++) {
      if (UCSR1A & _BV(RXC1)) return UDR1;
      _delay_us(10);
    }
  }
  return -1;
}

static void tx(uint8_t c) {
  while (!(UCSR1A & _BV(UDRE1)));
  UDR1 = c;
}

static void runApp(void) {
  if (pgm_read_word(0) == 0xFFFF) return;   // no app: stay in bootloader
  _delay_ms(5);
  UCSR1B = 0;
  UCSR1A = 0;
  PORTD = 0;
  ((void (*)(void))0)();
}

static uint8_t page(void) {
  uint8_t buf[SPM_PAGESIZE];
  int hi = rx(500), lo = rx(500);
  if (hi < 0 || lo < 0) return 0;
  uint16_t addr = (hi << 8) | lo;
  uint8_t sum = hi + lo;
  for (uint8_t i = 0; i < SPM_PAGESIZE; i++) {
    int c = rx(500);
    if (c < 0) return 0;
    buf[i] = c;
    sum += c;
  }
  int check = rx(500);
  if (check != sum || addr >= 0x7000 || (addr % SPM_PAGESIZE)) return 0;
  boot_page_erase(addr);
  boot_spm_busy_wait();
  for (uint8_t i = 0; i < SPM_PAGESIZE; i += 2)
    boot_page_fill(addr + i, buf[i] | (buf[i + 1] << 8));
  boot_page_write(addr);
  boot_spm_busy_wait();
  boot_rww_enable();
  for (uint8_t i = 0; i < SPM_PAGESIZE; i++)
    if (pgm_read_byte(addr + i) != buf[i]) return 0;
  return 1;
}

int main(void) {
  MCUSR = 0;
  wdt_disable();
  PORTD = _BV(2);               // pull-up on RX
  UCSR1A = _BV(U2X1);
  UBRR1 = 34;                   // 57600
  UCSR1C = _BV(UCSZ11) | _BV(UCSZ10);
  UCSR1B = _BV(RXEN1) | _BV(TXEN1);
  uint16_t idle = 3000;         // wait 3 s for an uploader
  for (;;) {
    int c = rx(1);
    if (c < 0) {
      if (idle) idle--;
      else { runApp(); idle = 3000; }
      continue;
    }
    if (c == 'S') { tx('K'); idle = 5000; }
    else if (c == 'P') { tx(page() ? 'K' : 'E'); idle = 5000; }
    else if (c == 'X') { tx('K'); runApp(); }
  }
}
```

[New][`bootloader/bootloader.hex`]
```
:107000000C9456380C9460380C9460380C946038AA
:107010000C9460380C9460380C9460380C94603890
:107020000C9460380C9460380C9460380C94603880
:107030000C9460380C9460380C9460380C94603870
:107040000C9460380C9460380C9460380C94603860
:107050000C9460380C9460380C9460380C94603850
:107060000C9460380C9460380C9460380C94603840
:107070000C9460380C9460380C9460380C94603830
:107080000C9460380C9460380C9460380C94603820
:107090000C9460380C9460380C9460380C94603810
:1070A0000C9460380C9460380C94603811241FBE26
:1070B000CFEFDAE0DEBFCDBF0E9494380C945C398C
:1070C0000C9400389091C80095FFFCCF8093CE00BF
:1070D0000895019718F48FEF9FEF089524E63091FB
:1070E000C80037FF04C08091CE0090E0089535E3DA
:1070F0003A95F1F70000215091F7EBCF90E080E056
:10710000FC01259134912F3F3F4F69F0EFE1FEE400
:107110003197F1F700C000001092C9001092C8002A
:107120001BB8FC0109940895CF93DF93CDB7DEB768
:10713000C058D1090FB6F894DEBF0FBECDBF14BE44
:107140000FB6F894A89580916000886180936000E4
:10715000109260000FBE84E08BB982E08093C8007B
:1071600082E290E09093CD008093CC0086E0809303
:10717000CA0088E18093C90008EB1BE0CE010196AC
:107180007C0193E0992E8824839425E0722E31E1CE
:10719000632E81E090E00E94693897FF0BC00115D3
:1071A000110519F001501109F4CF0E947E3808EB47
:1071B0001BE0EFCF8335910511F48BE411C08035CE
:1071C000910509F06FC084EF91E00E9469388C014D
:1071D00084EF91E00E9469386C0117FF06C085E4D6
:1071E0000E94623808E813E1D4CF97FDF8CF502E03
:1071F000580E5701412C84EF91E00E94693897FDA9
:10720000EECFF50181935F01580E4394F0E84F12E1
:10721000F2CF84EF91E00E94693858161906F9F60A
:10722000902F88278C299D29811520E79207B8F691
:107230009C012F773327232B91F6FC019092570066
:10724000E89507B600FCFDCFD70140E09C012E1960
:107250003F09F901EA0FFB1F11966C9111975C91A0
:10726000762F652F0B0180925700E89511244E5F11
:107270001296403871F7FC0170925700E89507B6F6
:1072800000FCFDCF60925700E895D70180E0F9013E
:10729000EA0FFB1FE4919D91E913A1CF8F5F803826
:1072A000B1F78BCF8835910509F073CF8BE40E943D
:0C72B00062380E947E386DCFF894FFCF4A
:040000030000700089
:00000001FF
```

[New][`flash_isp.ps1`]
```powershell
# Flash a whole hex over the 6 ISP wires (programmer.ino on the LED board).
# Erases the chip first. Use it to install the bootloader or restore flash.hex.
param([Parameter(Mandatory)][string]$Port, [Parameter(Mandatory)][string]$Hex)
$ErrorActionPreference = "Stop"
$mem = New-Object byte[] 32768
for ($i = 0; $i -lt 32768; $i++) { $mem[$i] = 255 }
foreach ($line in Get-Content $Hex) {
  if (-not $line.StartsWith(":") -or $line.Substring(7, 2) -ne "00") { continue }
  $n = [Convert]::ToInt32($line.Substring(1, 2), 16)
  $a = [Convert]::ToInt32($line.Substring(3, 4), 16)
  for ($i = 0; $i -lt $n; $i++) { $mem[$a + $i] = [Convert]::ToByte($line.Substring(9 + 2 * $i, 2), 16) }
}
$p = New-Object System.IO.Ports.SerialPort $Port, 115200
$p.DtrEnable = $true; $p.ReadTimeout = 5000; $p.NewLine = "`n"
$p.Open()
function Send($cmd) {
  $p.WriteLine($cmd)
  $r = $p.ReadLine().Trim()
  if ($r -ne "OK") { throw "Programmer said: $r" }
}
try {
  Send "E"
  for ($a = 0; $a -lt 32768; $a += 128) {
    $chunk = $mem[$a..($a + 127)]
    if (-not ($chunk | Where-Object { $_ -ne 255 })) { continue }
    Send ("P{0:X4}{1}" -f $a, (($chunk | ForEach-Object { $_.ToString("X2") }) -join ""))
  }
  Send "X"
  "Flashed and verified."
} finally { $p.Close() }
```

[New][`flash_serial.ps1`]
```powershell
# Upload an app to the input board through the USB-to-serial adapter.
param([Parameter(Mandatory)][string]$Port, [Parameter(Mandatory)][string]$App)
$ErrorActionPreference = "Stop"
$mem = New-Object byte[] 32768
for ($i = 0; $i -lt 32768; $i++) { $mem[$i] = 255 }
$top = 0
foreach ($line in Get-Content $App) {
  if (-not $line.StartsWith(":") -or $line.Substring(7, 2) -ne "00") { continue }
  $n = [Convert]::ToInt32($line.Substring(1, 2), 16)
  $a = [Convert]::ToInt32($line.Substring(3, 4), 16)
  if ($a + $n -gt 0x7000) { throw "Use the plain .ino.hex, not with_bootloader" }
  for ($i = 0; $i -lt $n; $i++) { $mem[$a + $i] = [Convert]::ToByte($line.Substring(9 + 2 * $i, 2), 16) }
  $top = [Math]::Max($top, $a + $n)
}
$p = New-Object System.IO.Ports.SerialPort $Port, 57600
$p.ReadTimeout = 300
$p.Open()
function Ask([byte[]]$bytes) {
  $p.Write($bytes, 0, $bytes.Length)
  if ($p.ReadByte() -ne [int][char]'K') { throw "Board rejected the data" }
}
function Page($addr, [byte[]]$data) {
  $hi = $addr -shr 8; $lo = $addr -band 255
  $sum = $hi + $lo
  foreach ($b in $data) { $sum += $b }
  Ask ([byte[]](@([int][char]'P', $hi, $lo) + $data + @($sum % 256)))
}
try {
  "Waiting for the board (if nothing happens, unplug and replug the adapter)..."
  $found = $false
  for ($t = 0; $t -lt 60 -and -not $found; $t++) {
    try {
      $p.Write("BOOT!"); Start-Sleep -Milliseconds 100
      $p.DiscardInBuffer(); $p.Write("S")
      $found = $p.ReadByte() -eq [int][char]'K'
    } catch [System.TimeoutException] {}
  }
  if (-not $found) { throw "No answer from the bootloader" }
  Start-Sleep -Milliseconds 200; $p.DiscardInBuffer()
  $p.ReadTimeout = 3000
  $blank = [byte[]](,255 * 128)
  Page 0 $blank                       # page 0 goes last, so a failed upload stays safe
  for ($a = 128; $a -lt $top; $a += 128) { Page $a $mem[$a..($a + 127)] }
  Page 0 $mem[0..127]
  Ask ([byte[]]@([int][char]'X'))
  "Uploaded and verified."
} finally { $p.Close() }
```

[Delete][`flash.ps1`]

[New][`controller_probe/controller_probe.ino`]
```cpp
// Input Pro Micro: stream raw values on Serial1, 57600 baud.
// Line: R, A0 mux x16, A2 mux x4, A1 mux x16, pin 6 mux x10
#include <avr/wdt.h>
const byte SEL[4] = {2, 3, 4, 5};

// Keep this in every sketch: it lets flash_serial.ps1 restart the board.
void checkBoot() {
  static byte n = 0;
  while (Serial1.available()) {
    char c = Serial1.read();
    n = (c == "BOOT!"[n]) ? n + 1 : (c == 'B');
    if (n == 5) { wdt_enable(WDTO_15MS); for (;;) {} }
  }
}

void pick(byte ch) {
  for (byte i = 0; i < 4; i++) digitalWrite(SEL[i], (ch >> i) & 1);
  delayMicroseconds(10);
}

void analogBank(byte pin, byte count) {
  for (byte ch = 0; ch < count; ch++) {
    pick(ch);
    analogRead(pin);  // let the ADC settle
    Serial1.print(',');
    Serial1.print(analogRead(pin));
  }
}

void setup() {
  for (byte i = 0; i < 4; i++) pinMode(SEL[i], OUTPUT);
  pinMode(6, INPUT);
  pinMode(0, INPUT_PULLUP);
  Serial1.begin(57600);
}

void loop() {
  checkBoot();
  Serial1.print('R');
  analogBank(A0, 16);
  analogBank(A2, 4);
  analogBank(A1, 16);
  for (byte ch = 0; ch < 10; ch++) {
    pick(ch);
    Serial1.print(',');
    Serial1.print(digitalRead(6));
  }
  Serial1.println();
  delay(15);
}
```

[New][`controller_probe.md`]
```markdown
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
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
  through a USB-to-serial adapter.
```
```markdown
  through a USB-to-serial adapter. USB is abandoned on this board: a custom serial
  bootloader on UART1 handles uploads (see `controller_probe.md`).
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
| `programmer/programmer.ino`, `flash.ps1` | Flash input board through LED board | Untested |
```
```markdown
| `programmer/programmer.ino`, `flash_isp.ps1` | ISP flashing: install bootloader, restore | Untested |
| `bootloader/`, `flash_serial.ps1` | Upload input board through the adapter | Compiled, untested |
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
## 8. Setup
```
```markdown
### Serial bootloader (input board)
57600 baud. `S` sync, `P` + address (2 bytes) + 128 data + checksum, `X` run.
Each reply is `K` or `E`. A running sketch reboots into it when it receives `BOOT!`,
so every sketch must keep `checkBoot()`.

## 8. Setup
```

[Edit][ReplaceWith][`PROJECT.md`]
```markdown
5. Flash the probe, map controls, finish FL/Patcher, then write standalone firmware.
```
```markdown
5. Install the bootloader, upload the probe, map controls, finish FL/Patcher, then
   write standalone firmware (it will need a serial-to-MIDI route, since USB is unused).
```

[End]
11 steps ok | New: 6, Delete: 1, Rename: 0, Move: 0, Duplicate: 0, AddAt: 0, ReplaceWith: 4 -> 7 files written, 1 deleted

---

# What to do (all from the project root, in PowerShell)

## 1. Apply
    python .apply.py patches\phase2.md . --dry
    python .apply.py patches\phase2.md .

## 2. Install the bootloader (once)
`programmer.ino` stays on the LED board. Connect the six ISP wires, with the adapter
disconnected. Use the LED board's port:

    powershell -ExecutionPolicy Bypass -File .\flash_isp.ps1 -Port COM7 -Hex .\bootloader\bootloader.hex

## 3. Swap the wires
Remove the ISP wires, upload `led_receiver.ino` back to the LED board, then connect
the adapter's four wires (GND, 5V to VCC, RXD to TXO, TXD to RXI).

## 4. Upload the probe
Export the binary again (the sketch changed), find the adapter's port in Device
Manager, and replace COM8:

    powershell -ExecutionPolicy Bypass -File .\flash_serial.ps1 -Port COM8 -App .\controller_probe\build\arduino.avr.leonardo\controller_probe.ino.hex

## 5. Use it
Open the web app, click **Connect controller** and pick the adapter's port.

## Restore the original firmware
With the ISP wires and `programmer.ino` again:

    powershell -ExecutionPolicy Bypass -File .\flash_isp.ps1 -Port COM7 -Hex .\flash.hex
