/****************************************************************************
 Module
   TapeSenseDebugService.c

 Description
   Debug service: prints analog tape sensor readings on a fixed timer
   using DB_printf. Intended for quick calibration / visibility in TeraTerm.

 Notes
   Uses PIC32_AD_Lib auto-scan + ADC_MultiRead like your PICFollower.
****************************************************************************/

#include "ES_Configure.h"
#include "ES_Framework.h"
#include "TapeSenseDebugService.h"
#include "dbprintf.h"
#include "PIC32_AD_Lib.h"
#include <xc.h>
#include <stdint.h>

/*----------------------------- Tunables ----------------------------------*/
#define TAPE_DBG_PERIOD_MS   100   // print rate (10 Hz). Change to taste.

/*
 Channel set matches your follower auto-scan:
   ADC_ConfigAutoScan(BIT0HI | BIT1HI | BIT4HI | BIT5HI | BIT12HI); 

 Interpretation (common ME218 convention, and matches your follower intent):
   [0]=AN0  (RA0)  Tape Left
   [1]=AN1  (RA1)  Tape Middle
   [2]=AN4  (RB2)  Tape Right
   [3]=AN5  (RB3)  Tape Back Left
   [4]=AN12 (RB12) Tape Back Right
*/

static uint8_t MyPriority;

bool InitTapeSenseDebugService(uint8_t Priority)
{
  MyPriority = Priority;

  __builtin_disable_interrupts();

  // Ensure tape sensor pins are configured as analog inputs (same pins you use elsewhere)
  TRISAbits.TRISA0 = 1; ANSELAbits.ANSA0 = 1;  // AN0
  TRISAbits.TRISA1 = 1; ANSELAbits.ANSA1 = 1;  // AN1
  TRISBbits.TRISB2 = 1; ANSELBbits.ANSB2 = 1;  // AN4
  TRISBbits.TRISB3 = 1; ANSELBbits.ANSB3 = 1;  // AN5
  TRISBbits.TRISB12 = 1; ANSELBbits.ANSB12 = 1; // AN12

  // Configure ADC autoscan for the 5 channels
  ADC_ConfigAutoScan(BIT0HI | BIT1HI | BIT4HI | BIT5HI | BIT12HI);

  __builtin_enable_interrupts();

  // Kick off periodic timer
  ES_Timer_InitTimer(TAPE_DBG_TIMER, TAPE_DBG_PERIOD_MS);

  // Optional: one-time banner
  DB_printf("\r\n[TAPE DBG] Printing analog tape readings every %u ms\r\n",
            (unsigned)TAPE_DBG_PERIOD_MS);

  return true;
}

bool PostTapeSenseDebugService(ES_Event_t ThisEvent)
{
  return ES_PostToService(MyPriority, ThisEvent);
}

ES_Event_t RunTapeSenseDebugService(ES_Event_t ThisEvent)
{
  ES_Event_t ReturnEvent;
  ReturnEvent.EventType = ES_NO_EVENT;

  if ((ThisEvent.EventType == ES_TIMEOUT) && (ThisEvent.EventParam == TAPE_DBG_TIMER)) {

    uint32_t results32[5] = {0};
    ADC_MultiRead(results32);  // follower uses same call pattern 

    // Print as unsigned ints for safe DB_printf varargs
    DB_printf("[TAPE] L=%u  M=%u  R=%u  BL=%u  BR=%u\r\n",
              (unsigned)results32[0],
              (unsigned)results32[1],
              (unsigned)results32[2],
              (unsigned)results32[3],
              (unsigned)results32[4]);

    ES_Timer_InitTimer(TAPE_DBG_TIMER, TAPE_DBG_PERIOD_MS);
  }

  return ReturnEvent;
}