/*
 * Fuzz the NMEA 0183 GPS parser (sw/airborne/modules/gps/gps_nmea.c) through its event loop
 * gps_nmea_event(), which reads the receiver's UART (here the fuzz input), frames sentences
 * (nmea_parse_char) and decodes GGA/RMC/GSA/GSV into the GPS state (nmea_parse_msg).
 */
#include <string.h>
#include "modules/gps/gps_nmea.h"
#include "fake_uart.h"

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  memset(&gps_nmea, 0, sizeof(gps_nmea));
  gps_nmea_init();
  fake_uart_feed(data, size);
  if (!gps_nmea.is_configured) {
    gps_nmea_event();   /* first event only configures the receiver (nmea_configure) */
  }
  gps_nmea_event();
  return 0;
}
