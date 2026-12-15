/*
 * Fuzz the optical-flow corner detectors in sw/airborne/modules/computer_vision/lib/vision:
 * FAST9 (fast_rosten.c) and ACT-FAST (act_fast.c), on a camera frame built from the input.
 *
 * Only the frame is untrusted. Everything else is set the way the one caller,
 * modules/computer_vision/opticflow/opticflow_calculator.c, sets it: the grayscale previous frame
 * (prev_img_gray), padding/min_dist/ACT-FAST parameters at the airframe defaults
 * (OPTICFLOW_FAST9_PADDING 20, OPTICFLOW_FAST9_MIN_DISTANCE 10, n_agents 25, n_time_steps 10,
 * OPTICFLOW_ACTFAST_LONG_STEP 10, _SHORT_STEP 2, _MIN_GRADIENT 10, _GRADIENT_METHOD 1), and the ROI
 * from its region grid (OPTICFLOW_FAST9_NUM_REGIONS 9, opticflow_calculator.c:964-967). The frame is
 * larger than the detection border on both axes (w, h > 2 * (3 + padding)), as any camera frame is.
 *   byte 0: flags (bit0: per-region detection with a ROI, bit1: run act_fast)
 *   byte 1,2: width - 47, height - 47
 *   byte 3: FAST threshold (adaptive at runtime, so any value)
 *   byte 4: region index (mod 9)
 *   rest: pixel data (zero-padded if short) -- the frame the camera delivers.
 */
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "lib/vision/image.h"
#include "lib/vision/fast_rosten.h"
#include "lib/vision/act_fast.h"

#define HDR 5
#define FAST9_PADDING 20
#define FAST9_MIN_DISTANCE 10
#define NUM_REGIONS 9
#define MIN_DIM (2 * (3 + FAST9_PADDING) + 1)
#define FAST9_MAX_CORNERS 512 /* opticflow_calculator.h; the caller allocates this many corners */

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  if (size < HDR) {
    return 0;
  }
  uint8_t flags = data[0];
  struct image_t img;
  image_create(&img, (uint16_t)data[1] + MIN_DIM, (uint16_t)data[2] + MIN_DIM, IMAGE_GRAYSCALE);
  size_t n = size - HDR < img.buf_size ? size - HDR : img.buf_size;
  memset(img.buf, 0, img.buf_size);
  memcpy(img.buf, data + HDR, n);
  uint8_t threshold = data[3];

  /* The region grid exactly as opticflow_calculator.c builds it. */
  uint16_t root_regions = 3; /* (uint16_t)sqrtf(NUM_REGIONS) */
  uint16_t region = data[4] % NUM_REGIONS;
  uint16_t roi[4];
  roi[0] = (region % root_regions) * (img.w / root_regions);
  roi[1] = (region / root_regions) * (img.h / root_regions);
  roi[2] = roi[0] + (img.w / root_regions);
  roi[3] = roi[1] + (img.h / root_regions);

  uint16_t num_corners = 0;
  uint16_t corners_len = FAST9_MAX_CORNERS; /* opticflow_calculator.c:426 */
  struct point_t *corners = malloc(sizeof(struct point_t) * corners_len);
  fast9_detect(&img, threshold, FAST9_MIN_DISTANCE, FAST9_PADDING, FAST9_PADDING, &num_corners, &corners_len,
               &corners, (flags & 1) ? roi : NULL);

  if (flags & 2) {
    srand(1); /* act_fast seeds its agents from rand(); reset so each input replays the same */
    uint16_t n_act = 0;
    uint16_t act_len = FAST9_MAX_CORNERS;
    struct point_t *act_corners = malloc(sizeof(struct point_t) * act_len);
    act_fast(&img, threshold, &n_act, &act_corners, 25, 10, 10.0f, 2.0f, 10, 1, 0);
    free(act_corners);
  }

  free(corners);
  image_free(&img);
  return 0;
}
