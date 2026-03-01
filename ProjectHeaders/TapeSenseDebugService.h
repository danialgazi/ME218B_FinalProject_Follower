#ifndef TapeSenseDebugService_H
#define TapeSenseDebugService_H

#include "ES_Configure.h"
#include "ES_Framework.h"
#include <stdbool.h>
#include <stdint.h>

bool InitTapeSenseDebugService(uint8_t Priority);
bool PostTapeSenseDebugService(ES_Event_t ThisEvent);
ES_Event_t RunTapeSenseDebugService(ES_Event_t ThisEvent);

#endif /* TapeSenseDebugService_H */