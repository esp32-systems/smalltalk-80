// *******************************************************************************************
// *******************************************************************************************
//
//      Name :      clock.c
//      Purpose :   The clocks the image reads (primitives 98, 99, 100 ; hardware.md).
//      Date :      21st December 2026
//      Author :    Paul Robson (paul@robsons.org.uk) and claude.ai
//
// *******************************************************************************************
// *******************************************************************************************

#include <time.h>
#include "interp_local.h"

#define SECONDS_1901_TO_1970    (2177452800u)                                       // 69 years, 17 of them leap

/**
 * @return     Seconds since midnight before 1 January 1901, local time. (The board has no
 *             clock of its own : there it counts from 1970 until it is set.)
 */
uint32_t INTSecondsSince1901(void) {
    time_t now = time(NULL);
    #ifdef RUNTIME                                                                  // The PC : its time zone
    struct tm local;
    localtime_r(&now,&local);
    now += local.tm_gmtoff;
    #endif                                                                          // The board : no time zone (newlib)
    return (uint32_t)now + SECONDS_1901_TO_1970;
}

/**
 * @return     The millisecond clock : milliseconds since the VM started.
 */
uint32_t INTMilliseconds(void) {
    return COMClock();
}
