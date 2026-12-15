/* The airframe file names the GPS UART (<X>_GPS_LINK); on the host every GPS module reads the
 * fake UART mayhem_gps_uart, whose link_device delivers the fuzz input (see fake_uart.h). */
#include "mcu_periph/uart.h"
extern struct uart_periph mayhem_gps_uart;
#define NMEA_GPS_LINK mayhem_gps_uart
#define SKYTRAQ_GPS_LINK mayhem_gps_uart
#define SIRF_GPS_LINK mayhem_gps_uart
