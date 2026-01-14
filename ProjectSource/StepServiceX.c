/****************************************************************************
 Module
   StepServiceX.c

 Revision
   1.0.1

 Description
   Generates the appropriate waveforms for stepper motor stepping.

 Notes

 History
 When           Who     What/Why
 -------------- ---     --------
 01/16/12 09:58 jec      began conversion from TemplateFSM.c
 01/13/26 23:28 DA       started converting template to first draft
****************************************************************************/
/*----------------------------- Include Files -----------------------------*/
/* include header files for this state machine as well as any machines at the
   next lower level in the hierarchy that are sub-machines to this machine
*/
#include "ES_Configure.h"
#include "ES_Framework.h"
#include "StepServiceX.h"

/*----------------------------- Module Defines ----------------------------*/
/*
DRIVETYPE:
  1 = full step drive
  2 = wave drive
  3 = half step drive
  4 = micro-step drive
*/
#define DRIVETYPE 1     // Change based on comment above
#define DIRECTION 0     // 0 = clockwise, 1 = counter-clockwise

uint8_t const fullStepSequence[] {
  1010,
  1001,
  0101,
  0110
}

uint8_t const halfStepSequence[] {
  1010,
  1000,
  1001,
  0001,
  0101,
  0100,
  0110,
  0010
}

uint8_t const waveStepSequence[] {
  1000,
  0001,
  0100,
  0010,
}

uint8_t const microStepSequence[] {
  // TODO
}

// what number step the motor is on
static uint8_t stepIndex = 0;


/*---------------------------- Module Functions ---------------------------*/
/* prototypes for private functions for this service.They should be functions
   relevant to the behavior of this service
*/
void handleFullStep( void );

/*---------------------------- Module Variables ---------------------------*/
// with the introduction of Gen2, we need a module level Priority variable
static uint8_t MyPriority;

/*------------------------------ Module Code ------------------------------*/
/****************************************************************************
 Function
     InitStepServiceX

 Parameters
     uint8_t : the priorty of this service

 Returns
     bool, false if error in initialization, true otherwise

 Description
     Saves away the priority, and does any
     other required initialization for this service
 Notes

 Author
     Daniel Algazi, 01/13/26, 23:29
****************************************************************************/
bool InitStepServiceX(uint8_t Priority)
{
  ES_Event_t ThisEvent;

  MyPriority = Priority;
  /********************************************
   in here you write your initialization code
   *******************************************/
  // post the initial transition event
  ThisEvent.EventType = ES_INIT;
  if (ES_PostToService(MyPriority, ThisEvent) == true)
  {
    return true;
  }
  else
  {
    return false;
  }
}

/****************************************************************************
 Function
     PostStepServiceX

 Parameters
     EF_Event_t ThisEvent ,the event to post to the queue

 Returns
     bool false if the Enqueue operation failed, true otherwise

 Description
     Posts an event to this state machine's queue
 Notes

 Author
    Daniel Algazi, 01/13/26, 23:29
****************************************************************************/
bool PostStepServiceX(ES_Event_t ThisEvent)
{
  return ES_PostToService(MyPriority, ThisEvent);
}

/****************************************************************************
 Function
    RunStepServiceX

 Parameters
   ES_Event_t : the event to process

 Returns
   ES_Event, ES_NO_EVENT if no error ES_ERROR otherwise

 Description
   add your description here
 Notes

 Author
    Daniel Algazi, 01/13/26, 23:29
****************************************************************************/
ES_Event_t RunStepServiceX(ES_Event_t ThisEvent)
{
  ES_Event_t ReturnEvent;
  ReturnEvent.EventType = ES_NO_EVENT; // assume no errors
  /********************************************
   in here you write your service code
   *******************************************/
  if (Timer_IntervalElapsed(STEP_TIMER, ThisEvent.EventType)) {
    switch (DRIVETYPE) {
      case 1: // full step
      {

      }
      break;

      case 2: // wave drive
      {

      }
      break;

      case 3: // half step
      {

      }
      break;

      case 4: // micro-step
      {

      }
      break;

      default:
        ;
    }
  }

  return ReturnEvent;
}

/***************************************************************************
 private functions
 ***************************************************************************/

/*------------------------------- Footnotes -------------------------------*/
/*------------------------------ End of file ------------------------------*/

