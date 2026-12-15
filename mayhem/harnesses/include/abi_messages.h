/* Host stand-in for the generated abi_messages.h (made by the OCaml gen_abi from conf/abi.xml in a
 * firmware build). Only the GPS message the NMEA parser publishes is needed; publishing is a no-op. */
#ifndef MAYHEM_ABI_MESSAGES_H
#define MAYHEM_ABI_MESSAGES_H
#include <stdint.h>
#include "modules/core/abi_sender_ids.h"
struct GpsState;
static inline void AbiSendMsgGPS(uint8_t sender_id, uint32_t stamp, struct GpsState *gps_s)
{
  (void)sender_id; (void)stamp; (void)gps_s;
}
#endif
