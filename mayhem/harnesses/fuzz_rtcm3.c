/*
 * Fuzz the RTCM3 + UBX stream decoder in sw/airborne/modules/gps/librtcm3/rtcm3.h
 * exactly as the ground tool sw/ground_segment/misc/rtcm2ivy.c drives it: every
 * received byte goes through the same RTCM/UBX class dispatch as
 * parse_device_data(), and the registered callbacks decode the frames like
 * rtcm2ivy's (CRC24Q check, 1005 station fields, ECEF->LLA, the UBX NAV-SVIN fields it reads).
 */
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <rtcm3.h>
#include "math/pprz_geodetic_float.h"

extern unsigned int crc24q(const unsigned char *buff, int len);

static volatile double sink;
static unsigned msg_cnt;

static void rtcm3_1005_callback(uint8_t len, uint8_t msg[])
{
  if (len > 0) {
    if (crc24q(msg, len - 3) == RTCMgetbitu(msg, (len - 3) * 8, 24)) {
      struct EcefCoor_f posEcef;
      struct LlaCoor_f posLla;
      msg_cnt++;
      u16 StaId = RTCMgetbitu(msg, 24 + 12, 12);
      u8 ItRef = RTCMgetbitu(msg, 24 + 24, 6);
      u8 indGPS = RTCMgetbitu(msg, 24 + 30, 1);
      u8 indGlonass = RTCMgetbitu(msg, 24 + 31, 1);
      u8 indGalileo = RTCMgetbitu(msg, 24 + 32, 1);
      u8 indRefS = RTCMgetbitu(msg, 24 + 33, 1);
      posEcef.x = RTCMgetbits_38(msg, 24 + 34) * 0.0001;
      posEcef.y = RTCMgetbits_38(msg, 24 + 74) * 0.0001;
      posEcef.z = RTCMgetbits_38(msg, 24 + 114) * 0.0001;
      lla_of_ecef_f(&posLla, &posEcef);
      sink = posLla.lat + posLla.lon + posLla.alt + StaId + ItRef + indGPS + indGlonass + indGalileo + indRefS;
    }
  }
}

static void rtcm3_generic(uint8_t len, uint8_t msg[])
{
  if (len > 0 && crc24q(msg, len - 3) == RTCMgetbitu(msg, (len - 3) * 8, 24)) {
    msg_cnt++;
  }
}

static void ubx_navsvin_callback(uint8_t len, uint8_t msg[])
{
  if (len > 0) {
    sink = UBX_NAV_SVIN_ITOW(msg) + UBX_NAV_SVIN_dur(msg) + 0.1f * UBX_NAV_SVIN_meanACC(msg) +
           UBX_NAV_SVIN_Valid(msg) + UBX_NAV_SVIN_Active(msg);
  }
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
  static msg_state_t msg_state;
  static rtcm3_msg_callbacks_node_t n4072, n1230, n1005, n1077, n1087, n1097, nsvin;

  /* fresh decoder state for every input (the header keeps some file-scope counters too) */
  memset(&msg_state, 0, sizeof(msg_state));
  msg_state_init(&msg_state);
  rd_msg_len = rd_msg_len1 = byteIndex = checksumCounter = rawIndex = 0;
  rtcm3_register_callback(&msg_state, RTCM3_MSG_4072, &rtcm3_generic, &n4072);
  rtcm3_register_callback(&msg_state, RTCM3_MSG_1230, &rtcm3_generic, &n1230);
  rtcm3_register_callback(&msg_state, RTCM3_MSG_1005, &rtcm3_1005_callback, &n1005);
  rtcm3_register_callback(&msg_state, RTCM3_MSG_1077, &rtcm3_generic, &n1077);
  rtcm3_register_callback(&msg_state, RTCM3_MSG_1087, &rtcm3_generic, &n1087);
  rtcm3_register_callback(&msg_state, RTCM3_MSG_1097, &rtcm3_generic, &n1097);
  rtcm3_register_callback(&msg_state, UBX_NAV_SVIN, &ubx_navsvin_callback, &nsvin);

  for (size_t i = 0; i < size; i++) {
    unsigned char b = data[i];
    if (msg_state.msg_class == RTCM_CLASS) {
      rtcm3_process(&msg_state, b);
    } else if (msg_state.msg_class == UBX_CLASS) {
      ubx_process(&msg_state, b);
    } else {
      msg_state.state = UNINIT;
      rtcm3_process(&msg_state, b);
      if (msg_state.msg_class != RTCM_CLASS) {
        ubx_process(&msg_state, b);
      }
    }
  }
  return 0;
}
