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
#include "PWM_PIC32.h"

/*----------------------------- Module Defines ----------------------------*/
/*
DRIVETYPE: (change in StepServiceX.c and ADService.c)
  1 = full step drive
  2 = wave drive
  3 = half step drive
  4 = micro-step drive
*/
#define DRIVETYPE 4     // Change based on comment above
#define DIRECTION  PORTAbits.RA0     // 0 = clockwise, 1 = counter-clockwise
#define PH_A_PLUS  LATBbits.LATB10   // Write to Stepper Phase A+
#define PH_A_MINUS LATBbits.LATB13   // Write to Stepper Phase A-
#define PH_B_PLUS  LATBbits.LATB15   // Write to Stepper Phase B+
#define PH_B_MINUS LATBbits.LATB8    // Write to Stepper Phase B-

// Set PWM Pins for Stepper Phases (A+, A-, B+, B-)
#define PWM_PIN_PH_B_PLUS   PWM_RPB15
#define PWM_PIN_PH_B_MINUS  PWM_RPB8
#define PWM_PIN_PH_A_PLUS   PWM_RPB10
#define PWM_PIN_PH_A_MINUS  PWM_RPB13

// Set PWM Channels
#define PWM_CH_PH_B_PLUS    1
#define PWM_CH_PH_B_MINUS   2
#define PWM_CH_PH_A_PLUS    3
#define PWM_CH_PH_A_MINUS   4





/*---------------------------- Module Functions ---------------------------*/
/* prototypes for private functions for this service.They should be functions
   relevant to the behavior of this service
*/
void handleFullStep( void );
void handleWaveStep( void );
void handleHalfStep( void );
void handleMicroStep( void );


/*---------------------------- Module Variables ---------------------------*/
// with the introduction of Gen2, we need a module level Priority variable
static uint8_t MyPriority;

uint8_t const fullStepSequence[4][4] = 
{
  {1, 0, 1, 0},
  {1, 0, 0, 1},
  {0, 1, 0, 1},
  {0, 1, 1, 0}
};

uint8_t const halfStepSequence[8][4] =
{
  {1, 0, 1, 0},
  {1, 0, 0 ,0},
  {1, 0, 0, 1},
  {0, 0, 0, 1},
  {0, 1, 0, 1},
  {0, 1, 0, 0},
  {0, 1, 1, 0},
  {0, 0, 1, 0}
};

uint8_t const waveStepSequence[4][4] =
{
  {1, 0, 0, 0},
  {0, 0, 0, 1},
  {0, 1, 0, 0},
  {0, 0, 1, 0},
};

// PWM library expects whole # btwn 0-100, so round to nearest whole percent
// Tables are all based on Lecture 20 slides
uint8_t const microStepSequence[][4] =
{
  {71, 0, 71, 0},
  {92, 0, 38, 0},
  {100, 0, 0, 0},
  {92, 0, 0, 38},
  {71, 0, 0, 71},
  {38, 0, 0, 92},
  {0, 0, 0, 100},
  {0, 38, 0, 92},
  {0, 71, 0, 71},
  {0, 92, 0, 38},
  {0, 100, 0, 0},
  {0, 92, 38, 0},
  {0, 71, 71, 0},
  {0, 38, 92, 0},
  {0, 0, 100, 0},
  {38, 0, 92, 0}
};

// what number step the motor is on
static uint8_t stepIndex = 0;

// count to determine max speed
static uint32_t stepCounter = 0;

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

  // **** PWM ****
  // Set PWM for 4 phases
  if (DRIVETYPE == 4) {
    PWMSetup_BasicConfig(4);

    // Assign PWM timers to channels 1-4
    PWMSetup_AssignChannelToTimer(PWM_CH_PH_B_PLUS,   _Timer2_);
    PWMSetup_AssignChannelToTimer(PWM_CH_PH_B_MINUS,  _Timer2_);
    PWMSetup_AssignChannelToTimer(PWM_CH_PH_A_PLUS,   _Timer2_);
    PWMSetup_AssignChannelToTimer(PWM_CH_PH_A_MINUS,  _Timer2_);

    // Set timer freq (try 50 Hz)
    PWMSetup_SetPeriodOnTimer(2500, _Timer2_);

    // Set output pins for each PWM channel
    PWMSetup_MapChannelToOutputPin(PWM_CH_PH_B_PLUS,  PWM_PIN_PH_B_PLUS);
    PWMSetup_MapChannelToOutputPin(PWM_CH_PH_B_MINUS, PWM_PIN_PH_B_MINUS);
    PWMSetup_MapChannelToOutputPin(PWM_CH_PH_A_PLUS,  PWM_PIN_PH_A_PLUS);
    PWMSetup_MapChannelToOutputPin(PWM_CH_PH_A_MINUS, PWM_PIN_PH_A_MINUS);
  }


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
  // DB_printf("RunStepServiceX \n");
  
  if (ThisEvent.EventType == ES_TIMEOUT && ThisEvent.EventParam == STEP_TIMER) {

    // DB_printf("STEP_TIMER EXPIRED \n");

    if (DRIVETYPE == 1) handleFullStep();
    else if (DRIVETYPE == 2) handleWaveStep();
    else if (DRIVETYPE == 3) handleHalfStep();
    else if (DRIVETYPE == 4) handleMicroStep();

    // Query the ADService to find out what the next time interval should be
    uint32_t nextInterval = getStepInterval();

    // Restart the step timer at the new interval
    ES_Timer_InitTimer(STEP_TIMER, nextInterval);
  }

  return ReturnEvent;
}

/***************************************************************************
 private functions
 ***************************************************************************/
void handleFullStep( void ) {
  
  // Set the bits according to stepIndex
  PH_A_PLUS = fullStepSequence[stepIndex][0];
  PH_A_MINUS = fullStepSequence[stepIndex][1];
  PH_B_PLUS = fullStepSequence[stepIndex][2];
  PH_B_MINUS = fullStepSequence[stepIndex][3];

  // Get size of sequence
  uint8_t sizeOfSequence = sizeof(fullStepSequence) / sizeof(fullStepSequence[0]);
  

  // // ****** TEST BLOCK *******
  // stepCounter++;

  // if (stepCounter <= 200) {
  //     // DIRECTION 1: Forward
  //     stepIndex = (stepIndex + 1) % sizeOfSequence; 
  // } 
  // else if (stepCounter <= 400) {
  //     // DIRECTION 2: Reverse
  //     stepIndex = (stepIndex + (sizeOfSequence - 1)) % sizeOfSequence;
  // }

  // // Reset the cycle
  // if (stepCounter >= 400) {
  //     stepCounter = 0;
  // }

  // // ****** TEST BLOCK END ********

  if (DIRECTION == 0) {   // clockwise
    if (stepIndex >= sizeOfSequence - 1) {
      stepIndex = 0;   // Reset
    } else {
      stepIndex += 1;
    }
  } else {                // counter-clockwise
    if (stepIndex <= 0) {
      stepIndex = sizeOfSequence - 1;   // Reset
    } else {
      stepIndex -= 1;
    }
  }


}


void handleWaveStep( void ) {
  
  // Set the bits according to stepIndex
  PH_A_PLUS = waveStepSequence[stepIndex][0];
  PH_A_MINUS = waveStepSequence[stepIndex][1];
  PH_B_PLUS = waveStepSequence[stepIndex][2];
  PH_B_MINUS = waveStepSequence[stepIndex][3];

  // Get size of sequence
  uint8_t sizeOfSequence = sizeof(waveStepSequence) / sizeof(waveStepSequence[0]);

  // Increment or decrement depending on motor direction
  if (DIRECTION == 0) {   // clockwise
    if (stepIndex >= sizeOfSequence - 1) {
      stepIndex = 0;   // Reset
    } else {
      stepIndex += 1;
    }
  } else {                // counter-clockwise
    if (stepIndex <= 0) {
      stepIndex = sizeOfSequence - 1;   // Reset
    } else {
      stepIndex -= 1;
    }
  }
}

void handleHalfStep( void ) {
  
    // Set the bits according to stepIndex
  PH_A_PLUS = halfStepSequence[stepIndex][0];
  PH_A_MINUS = halfStepSequence[stepIndex][1];
  PH_B_PLUS = halfStepSequence[stepIndex][2];
  PH_B_MINUS = halfStepSequence[stepIndex][3];

  DB_printf("PHASE_A+: %d", PH_A_PLUS);
  DB_printf("PHASE_A-: %d", PH_A_MINUS);
  DB_printf("PHASE_B+: %d", PH_B_PLUS);
  DB_printf("PHASE_B-: %d", PH_B_MINUS);


  // Get size of sequence
  uint8_t sizeOfSequence = sizeof(halfStepSequence) / sizeof(halfStepSequence[0]);
  

  // Increment or decrement depending on motor direction
  if (DIRECTION == 0) {   // clockwise
    if (stepIndex >= sizeOfSequence - 1) {
      stepIndex = 0;   // Reset
    } else {
      stepIndex += 1;
    }
  } else {                // counter-clockwise
    if (stepIndex <= 0) {
      stepIndex = sizeOfSequence - 1;   // Reset
    } else {
      stepIndex -= 1;
    }
  }
}

void handleMicroStep( void ) {

  // Set the PWM according to stepIndex
  PWMOperate_SetDutyOnChannel(microStepSequence[stepIndex][0], PWM_CH_PH_A_PLUS);
  PWMOperate_SetDutyOnChannel(microStepSequence[stepIndex][1], PWM_CH_PH_A_MINUS);
  PWMOperate_SetDutyOnChannel(microStepSequence[stepIndex][2], PWM_CH_PH_B_PLUS);
  PWMOperate_SetDutyOnChannel(microStepSequence[stepIndex][3], PWM_CH_PH_B_MINUS);

  // Get size of sequence
  uint8_t sizeOfSequence = sizeof(microStepSequence) / sizeof(microStepSequence[0]);

  // Increment or decrement depending on motor direction
  if (DIRECTION == 0) {   // clockwise
    if (stepIndex >= sizeOfSequence - 1) {
      stepIndex = 0;   // Reset
    } else {
      stepIndex += 1;
    }
  } else {                // counter-clockwise
    if (stepIndex <= 0) {
      stepIndex = sizeOfSequence - 1;   // Reset
    } else {
      stepIndex -= 1;
    }
  }
}


/*------------------------------- Footnotes -------------------------------*/
/*------------------------------ End of file ------------------------------*/

