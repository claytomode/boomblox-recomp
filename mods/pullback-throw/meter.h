/* Strength meter for the pull-back throw, drawn with the host overlay API. */
#ifndef PULLBACK_METER_H
#define PULLBACK_METER_H

#include "moderngekko/mod_abi.h"

/* Call once from on_load. Does nothing when the host cannot draw. */
void meter_init(const ModernGekkoModHostApi* api);
void meter_shutdown(void);

/* CPU thread, from the throw hooks. pct is 0..1. */
void meter_charge(double pct);
void meter_release(double pct, int grade); /* grade 0..3, or -1 if unknown */
void meter_cancel(void);
void meter_set_log(int on); /* log state changes to stderr (tests) */

#endif
