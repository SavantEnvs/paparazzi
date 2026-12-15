/* CRC24Q.h defines crc24q() and its own RTCMgetbitu(); rtcm3.h defines RTCMgetbitu() too.
 * Compile CRC24Q.h in its own TU and rename its copy so both link (rtcm2ivy.c includes both). */
#define RTCMgetbitu crc24q_tu_RTCMgetbitu
#include <CRC24Q.h>
