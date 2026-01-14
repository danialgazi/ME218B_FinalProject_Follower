/****************************************************************************

  Header file for StepServiceX
  based on the Gen 2 Events and Services Framework

 ****************************************************************************/

#ifndef ServStepX_H
#define ServStepX_H

#include "ES_Types.h"

// Public Function Prototypes

bool InitStepServiceX(uint8_t Priority);
bool PostStepServiceX(ES_Event_t ThisEvent);
ES_Event_t RunStepServiceX(ES_Event_t ThisEvent);

#endif /* ServStepX_H */

