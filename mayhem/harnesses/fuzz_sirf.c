/*
 * Fuzz the SiRF binary GPS protocol decoder (sw/airborne/modules/gps/gps_sirf.c) through its
 * event loop gps_sirf_event(), which reads the receiver's UART (here the fuzz input), frames
 * messages (sirf_parse_char) and decodes messages 2 and 41 (sirf_parse_msg).
 */
#include "modules/gps/gps.h"
#include "modules/gps/gps_sirf.h"
#include "fake_uart.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  memset(&gps_sirf, 0, sizeof(gps_sirf));
  gps_sirf_init();
  fake_uart_feed(data, size);
  gps_sirf_event();
  return 0;
}
