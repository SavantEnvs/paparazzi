/*
 * Fuzz the Skytraq binary GPS protocol decoder (sw/airborne/modules/gps/gps_skytraq.c) through
 * its event loop gps_skytraq_event(), which reads the receiver's UART (here the fuzz input),
 * frames messages (gps_skytraq_parse) and decodes them (gps_skytraq_read_message).
 */
#include "modules/gps/gps.h"
#include "modules/gps/gps_skytraq.h"
#include "fake_uart.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  memset(&gps_skytraq, 0, sizeof(gps_skytraq));
  gps_skytraq_init();
  fake_uart_feed(data, size);
  gps_skytraq_event();
  return 0;
}
