/*
 * Fuzz the Crazyflie syslink frame parser (sw/airborne/modules/datalink/bitcraze/syslink.c):
 * the byte stream from the nRF51 is fed to syslink_parse_char() one byte at a time, as the
 * firmware's syslink_dl event loop does; on each complete frame its payload is touched.
 */
#include <stddef.h>
#include <stdint.h>
#include "modules/datalink/bitcraze/syslink.h"

static volatile uint32_t sink;

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  syslink_parse_state state;
  syslink_message_t msg;
  syslink_parse_init(&state);
  for (size_t i = 0; i < size; i++) {
    if (syslink_parse_char(&state, data[i], &msg)) {
      uint32_t acc = msg.type;
      for (int j = 0; j < msg.length; j++) {
        acc += msg.data[j];
      }
      sink = acc;
    }
  }
  return 0;
}
