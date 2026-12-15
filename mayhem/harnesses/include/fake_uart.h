/* A receive-only fake of the GPS UART: its link_device hands out the fuzz input byte by byte,
 * so a GPS module's own <module>_event() reads it exactly as it reads the serial port. */
#ifndef MAYHEM_FAKE_UART_H
#define MAYHEM_FAKE_UART_H
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "mcu_periph/uart.h"
#include "mcu_periph/sys_time.h"

struct sys_time sys_time;
uint32_t get_sys_time_usec(void) { return 0; }
struct uart_periph mayhem_gps_uart;

static const uint8_t *fake_data;
static size_t fake_len, fake_pos;

static int fake_char_available(void *p) { (void)p; return fake_pos < fake_len; }
static uint8_t fake_get_byte(void *p) { (void)p; return fake_pos < fake_len ? fake_data[fake_pos++] : 0; }

static void fake_uart_feed(const uint8_t *data, size_t size)
{
  memset(&mayhem_gps_uart, 0, sizeof(mayhem_gps_uart));
  mayhem_gps_uart.device.char_available = fake_char_available;
  mayhem_gps_uart.device.get_byte = fake_get_byte;
  mayhem_gps_uart.device.periph = &mayhem_gps_uart;
  fake_data = data;
  fake_len = size;
  fake_pos = 0;
}
#endif
