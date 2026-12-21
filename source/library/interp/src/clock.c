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
#include <string.h>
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

/**
 * @brief      The image's time zone. Time class>>currentTime: treats the seconds clock as
 *             GMT and applies a zone held in its literal 4 (Xerox's : 8 hours west, with US
 *             summer time). The clock here is local time (the Blue Book's definition), so
 *             the zone is set to 366 : which that code reads as 0 hours, 0 minutes and no
 *             summer time. (hardware.md, Clocks.)
 */
void INTSetLocalTimeZone(void) {
    OOP time = OMGlobalValue("Time");
    if (time == 0 || OMIsInteger(time)) return;
    OOP dictionary = OMFetchPointer(OMClassOf(time),1);                            // The metaclass's methods
    OOP methods = OMFetchPointer(dictionary,1);
    char text[32];
    for (uint32_t i = 2;i < OMWordLength(dictionary);i++) {
        char *s = OMSymbolText(OMFetchPointer(dictionary,i),text,sizeof(text));
        if (s == NULL || strcmp(s,"currentTime:") != 0) continue;
        OOP m = OMFetchPointer(methods,i - 2);
        OOP zone = OMFetchPointer(m,1 + 4);
        if (!OMIsInteger(zone) && OMClassOf(zone) == OOP_CLASS_LARGEPOSITIVEINTEGER) {
            OMStorePointer(m,1 + 4,OMIntegerObject(366));
            LOG("Time zone : local");
        }
        return;
    }
}
