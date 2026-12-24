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