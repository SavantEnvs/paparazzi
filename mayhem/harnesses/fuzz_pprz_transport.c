/*
 * Fuzz the PPRZ uplink framing (pprzlink lib/v2.0/C/pprz_transport.c, pinned in
 * /opt/toolchains/deps/pprzlink-eb8c6f0): the bytes the ground station sends over the datalink
 * radio are read through a link_device and framed by pprz_check_and_parse(), exactly as the
 * firmware's pprz_dl_event() (sw/airborne/modules/datalink/pprz_dl.c) does into datalink.c's
 * dl_buffer[DATALINK_MSG_SIZE]. On each complete frame the payload is read the way
 * dl_parse_msg() starts: sender, class and message id, then the whole payload.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "pprzlink/pprz_transport.h"

#define DATALINK_MSG_SIZE 256 /* sw/airborne/modules/datalink/datalink.h */

static const uint8_t *in_data;
static size_t in_len, in_pos;
static volatile uint32_t sink;

static int char_available(void *p) { (void)p; return in_pos < in_len; }
static uint8_t get_byte(void *p) { (void)p; return in_pos < in_len ? in_data[in_pos++] : 0; }

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  static uint8_t dl_buffer[DATALINK_MSG_SIZE] __attribute__((aligned));
  struct link_device dev;
  struct pprz_transport tp;
  bool dl_msg_available = false;

  memset(&dev, 0, sizeof(dev));
  dev.char_available = char_available;
  dev.get_byte = get_byte;
  in_data = data;
  in_len = size;
  in_pos = 0;
  memset(&tp, 0, sizeof(tp));
  pprz_transport_init(&tp);
  memset(dl_buffer, 0, sizeof(dl_buffer));

  while (in_pos < in_len) {
    pprz_check_and_parse(&dev, &tp, dl_buffer, &dl_msg_available);
    if (dl_msg_available) {
      /* pprzlink v2 header: source, destination, class/component, message id */
      uint32_t acc = dl_buffer[0] | (dl_buffer[1] << 8) | (dl_buffer[2] << 16) | ((uint32_t)dl_buffer[3] << 24);
      for (int i = 0; i < tp.trans_rx.payload_len; i++) {
        acc += dl_buffer[i];
      }
      sink = acc;
      dl_msg_available = false;
    }
  }
  return 0;
}
