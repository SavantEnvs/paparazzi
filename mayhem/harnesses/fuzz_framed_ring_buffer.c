/*
 * Fuzz the framed ring buffer API (sw/airborne/utils/framed_ring_buffer.c), used to queue
 * variable-length frames (datalink/uavcan). The input is an op script:
 *   byte 0: buffer size - 3 (3..258)
 *   then ops: 0 put(len=next byte, data from input), 1 get(dst size=next byte),
 *             2 drop_last, 3 available, 4 clear
 * Every get is checked against a FIFO model of the frames that were accepted, so a
 * corrupted frame (not only a memory error) aborts.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "framed_ring_buffer.h"

#define MAXQ 512

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < 1) {
    return 0;
  }
  /* framed_ring_buffer_available() reserves 3 bytes (2-byte length header + 1 margin) of every
   * buffer (framed_ring_buffer.c), so a buffer shorter than 3 bytes cannot hold any frame. */
  size_t blen = (size_t)data[0] + 3;
  uint8_t *buf = malloc(blen);
  struct framed_ring_buffer cb;
  framed_ring_buffer_init(&cb, buf, blen);

  /* model: queue of (offset,len) into the input */
  size_t q_off[MAXQ], q_len[MAXQ];
  size_t q_head = 0, q_tail = 0;
  uint8_t dst[256];

  size_t i = 1;
  while (i < size) {
    uint8_t op = data[i++] % 5;
    switch (op) {
      case 0: {
        if (i >= size) { break; }
        size_t len = data[i++];
        if (len > size - i) { len = size - i; }
        int r = framed_ring_buffer_put(&cb, data + i, len);
        if (r == 0 && q_tail - q_head < MAXQ) {
          q_off[q_tail % MAXQ] = i;
          q_len[q_tail % MAXQ] = len;
          q_tail++;
        } else if (r == 0) {
          goto out; /* model full: stop */
        }
        i += len;
        break;
      }
      case 1: {
        if (i >= size) { break; }
        size_t dl = data[i++];
        int r = framed_ring_buffer_get(&cb, dst, dl);
        if (r >= 0) {
          if (q_head == q_tail) { abort(); }
          size_t o = q_off[q_head % MAXQ], l = q_len[q_head % MAXQ];
          if ((size_t)r != l || memcmp(dst, data + o, l) != 0) { abort(); }
          q_head++;
        } else if (r == CIR_ERROR_NO_MSG && q_head != q_tail) {
          abort();
        }
        break;
      }
      case 2:
        if (framed_ring_buffer_drop_last(&cb) == 0 && q_tail > q_head) {
          q_tail--;
        }
        break;
      case 3:
        (void)framed_ring_buffer_available(&cb);
        break;
      case 4:
        framed_ring_buffer_clear(&cb);
        q_head = q_tail = 0;
        break;
    }
  }
out:
  free(buf);
  return 0;
}
