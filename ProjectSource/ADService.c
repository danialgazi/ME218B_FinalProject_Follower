/****************************************************************************
 Module
   ADService.c

 Revision
   1.0.1

 Description
   This service reads and converts analog to digital. Taken from the Events
   and Services Template file.

 Notes

 History
 When           Who     What/Why
 -------------- ---     --------
 01/16/12 09:58 jec      began conversion from TemplateFSM.c
 01/13/26 21:50 DA       start of file. pseudo code to first draft
****************************************************************************/
/*----------------------------- Include Files -----------------------------*/
/* include header files for this state machine as well as any machines at the
   next lower level in the hierarchy that are sub-machines to this machine
*/
#include "ES_Configure.h"
#include "ES_Framework.h"
#include "ADService.h"
#include "PIC32_AD_Lib.h"
#include "dbprintf.h"

/*----------------------------- Module Defines ----------------------------*/
#define AD_TIMER_PERIOD 20    // [ms], AD timer period (20ms = 50Hz)
#define POT_PIN (1 << 4)      // pot data pin (RB2 = AN4, so set 4th bit to 1)
#define POT_RANGE 1024        // Pot value range
/*
DRIVETYPE: (change in StepServiceX.c and ADService.c)
  1 = full step drive
  2 = wave drive
  3 = half step drive
  4 = micro-step drive
*/
#define DRIVETYPE 4     // Change based on comment above

/*---------------------------- Module Functions ---------------------------*/
/* prototypes for private functions for this service.They should be functions
   relevant to the behavior of this service
*/
uint32_t getStepInterval( void );


/*---------------------------- Module Variables ---------------------------*/
// with the introduction of Gen2, we need a module level Priority variable
static uint8_t MyPriority;
static uint32_t currentStepInterval = 10;// [ms], StepTimer Period (set random start val)
uint32_t resultsArray[1];                // An array to store ADC_MultiRead vals
uint32_t maxInterval = 100;
uint32_t minIntervalList[4] = {4, 6, 2, 6}; // Min intervals for each drivetype
// Results array should be size = number of analog channels

/*------------------------------ Module Code ------------------------------*/
/****************************************************************************
 Function
     InitADService

 Parameters
     uint8_t : the priorty of this service

 Returns
     bool, false if error in initialization, true otherwise

 Description
     Saves away the priority, and does any
     other required initialization for this service
 Notes

 Author
     Daniel Algazi, 1/13/2026, 21:51
****************************************************************************/
bool InitADService(uint8_t Priority)
{
  ES_Event_t ThisEvent;

  MyPriority = Priority;
  /********************************************
   in here you write your initialization code
   *******************************************/

  // AD Configure
  ADC_ConfigAutoScan(POT_PIN);  // Configure pot data pin for analog

  // Set pins to digital/analog
  ANSELAbits.ANSA0 = 0;     // RA0 to digital (stepper direction pin)
  ANSELBbits.ANSB2 = 1;     // RB2 (AN4) to analog (pot data pin)
  ANSELBbits.ANSB15 = 0;    // RB15 to digital (stepper phase B)
  // ANSELBbits.ANSB8 = 0;     // RB8 to digital (stepper phase B)
  // ANSELBbits.ANSB10 = 0;    // RB10 to digital (stepper phase A)
  ANSELBbits.ANSB13 = 0;    // RB13 to digital (stepper phase A)

  // Set pins to input/output
  TRISAbits.TRISA0 =  1;    // RA0 to input (stepper direction)
  TRISBbits.TRISB2 =  1;    // RB2 to input (pot data)
  TRISBbits.TRISB15 = 0;    // RB15 to output (stepper phase B)
  TRISBbits.TRISB8 =  0;    // RB8 to output (stepper phase B)
  TRISBbits.TRISB10 = 0;    // RB10 to output (stepper phase A)
  TRISBbits.TRISB13 = 0;    // RB13 to output (stepper phase A)


  // Start AD Timer to keep track of potentiometer polling frequency
  ES_Timer_InitTimer(AD_TIMER, AD_TIMER_PERIOD);

  // Start Step Timer to keep track of motor steps (motor speed)
  ES_Timer_InitTimer(STEP_TIMER, currentStepInterval);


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
     PostADService

 Parameters
     EF_Event_t ThisEvent ,the event to post to the queue

 Returns
     bool false if the Enqueue operation failed, true otherwise

 Description
     Posts an event to this state machine's queue
 Notes

 Author
     Daniel Algazi, 1/13/2026, 21:51
****************************************************************************/
bool PostADService(ES_Event_t ThisEvent)
{
  return ES_PostToService(MyPriority, ThisEvent);
}

/****************************************************************************
 Function
    RunADService

 Parameters
   ES_Event_t : the event to process

 Returns
   ES_Event, ES_NO_EVENT if no error ES_ERROR otherwise

 Description
   add your description here
 Notes

 Author
     Daniel Algazi, 1/13/2026, 21:51
****************************************************************************/
ES_Event_t RunADService(ES_Event_t ThisEvent)
{
  ES_Event_t ReturnEvent;
  ReturnEvent.EventType = ES_NO_EVENT; // assume no errors
  /********************************************
   in here you write your service code
   *******************************************/
  // DB_printf("RunADService: ES_TIMOUT \n");

  // Check if AD Timer elapsed
  if (ThisEvent.EventType == ES_TIMEOUT && ThisEvent.EventParam == AD_TIMER) {

    // Read analog/digital signal
    ADC_MultiRead(resultsArray);
    
    // Scale signal to set time interval between steps
    // currentStepInterval = 200 * (resultsArray[0] + 1) / (POT_RANGE - 1);
    // Change the interval depending on the drivetype
    uint32_t minInterval = minIntervalList[DRIVETYPE - 1];
    currentStepInterval = minInterval + ((maxInterval - minInterval) * resultsArray[0]) / (POT_RANGE * 0.90);

    // Reset timer
    ES_Timer_InitTimer(AD_TIMER, AD_TIMER_PERIOD);

    // Debug print statement
    DB_printf("CurrentStepInterval (pot scaled): %d \n", currentStepInterval);
  }

  return ReturnEvent;
}

/***************************************************************************
 private functions
 ***************************************************************************/

/*
Name: getStepInterval()
Function: Public function to share information with StepServiceX.
          Doesn't do anything this time, but lets you call getStepInterval
*/
uint32_t getStepInterval( void ) {
  return currentStepInterval;
}

/*------------------------------- Footnotes -------------------------------*/
/*------------------------------ End of file ------------------------------*/

