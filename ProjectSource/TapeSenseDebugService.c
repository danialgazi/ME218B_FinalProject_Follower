/****************************************************************************
 Module
   TapeSenseDebugService.c

 Description
   Debug service to print analog tape sensor readings (5 channels) to TeraTerm
   using DB_printf. Prints on change (with threshold) and periodic heartbeat.

 Notes
   Uses PIC32_AD_Lib auto-scan + ADC_MultiRead like your PICFollower. :contentReference[oaicite:3]{index=3} :contentReference[oaicite:4]{index=4}
****************************************************************************/

#include "ES_Configure.h"
#include "ES_Framework.h"
#include "TapeSenseDebugService.h"
#include "dbprintf.h"
#include "PIC32_AD_Lib.h"
#include <xc.h>
#include <stdint.h>
#include <stdbool.h>

/*----------------------------- Tunables ----------------------------------*/
// How often to sample (ms)
#define TAPE_DBG_SAMPLE_MS     25

// Heartbeat print (ms) - prints even if no change
#define TAPE_DBG_HEARTBEAT_MS  500

// Minimum ADC delta to consider a "change" (to avoid noise spam)
#define TAPE_DBG_DELTA         20

// If you want more/less averaging, change this (simple box average)
#define TAPE_DBG_AVG_N         4

/*----------------------------- ADC channels ------------------------------*/
/*
 Your follower uses 5 tape channels and configures AutoScan with:
   ADC_ConfigAutoScan(BIT0HI | BIT1HI | BIT4HI | BIT5HI | BIT12HI); :contentReference[oaicite:5]{index=5}
 and later reads into ADC_Results[5] via ADC_MultiRead(). :contentReference[oaicite:6]{index=6}

 We keep that exact channel set and interpret them in the same order the follower code uses:
   Results[0]=AN0 (RA0)  = Tape Left
   Results[1]=AN1 (RA1)  = Tape Middle
   Results[2]=AN4 (RB2)  = Tape Right
   Results[3]=AN5 (RB3)  = Tape Back Left
   Results[4]=AN12 (RB12)= Tape Back Right
*/

/*---------------------------- Module Variables ---------------------------*/
static uint8_t MyPriority;
static uint16_t LastRaw[5] = {0};
static uint16_t AvgAcc[5]  = {0};
static uint8_t  AvgCount   = 0;

static uint16_t HeartbeatMs = 0;

/*---------------------------- Private Helpers ----------------------------*/
static inline uint16_t abs_u16(uint16_t a, uint16_t b) { return (a > b) ? (a - b) : (b - a); }

static void PrintTapeLine(const uint16_t v[5], const char *tag)
{
  // Print in a single line so it’s easy to copy/paste or watch scroll.
  // L  M  R  BL  BR
  DB_printf("[TAPE %s] L=%u  M=%u  R=%u  BL=%u  BR=%u\r\n",
            tag, (unsigned)v[0], (unsigned)v[1], (unsigned)v[2], (unsigned)v[3], (unsigned)v[4]);
}

static bool AnyChanged(const uint16_t v[5])
{
  for (int i = 0; i < 5; i++) {
    if (abs_u16(v[i], LastRaw[i]) >= TAPE_DBG_DELTA) return true;
  }
  return false;
}

static void UpdateLast(const uint16_t v[5])
{
  for (int i = 0; i < 5; i++) LastRaw[i] = v[i];
}

/*------------------------------ Module Code ------------------------------*/
bool InitTapeSenseDebugService(uint8_t Priority)
{
  ES_Event_t ThisEvent;

  MyPriority = Priority;

  __builtin_disable_interrupts();

  // Configure the same tape pins as analog inputs (matching your follower intent):
  // RA0, RA1, RB2, RB3, RB12 as analog.
  TRISAbits.TRISA0 = 1;
  TRISAbits.TRISA1 = 1;
  TRISBbits.TRISB2 = 1;
  TRISBbits.TRISB3 = 1;
  TRISBbits.TRISB12 = 1;

  ANSELAbits.ANSA0 = 1;
  ANSELAbits.ANSA1 = 1;
  ANSELBbits.ANSB2 = 1;
  ANSELBbits.ANSB3 = 1;
  ANSELBbits.ANSB12 = 1;

  // Configure auto-scan over AN0, AN1, AN4, AN5, AN12 (same set as follower)
  ADC_ConfigAutoScan(BIT0HI | BIT1HI | BIT4HI | BIT5HI | BIT12HI);

  __builtin_enable_interrupts();

  // Start sampling timer
  ES_Timer_InitTimer(TAPE_DBG_TIMER, TAPE_DBG_SAMPLE_MS);

  ThisEvent.EventType = ES_INIT;
  return ES_PostToService(MyPriority, ThisEvent);
}

bool PostTapeSenseDebugService(ES_Event_t ThisEvent)
{
  return ES_PostToService(MyPriority, ThisEvent);
}

ES_Event_t RunTapeSenseDebugService(ES_Event_t ThisEvent)
{
  ES_Event_t ReturnEvent;
  ReturnEvent.EventType = ES_NO_EVENT;

  if (ThisEvent.EventType == ES_TIMEOUT && ThisEvent.EventParam == TAPE_DBG_TIMER) {

    uint32_t results32[5] = {0};
    uint16_t raw[5] = {0};

    ADC_MultiRead(results32);

    // Convert to 16-bit (ADC lib returns in uint32_t array in your follower pattern)
    for (int i = 0; i < 5; i++) raw[i] = (uint16_t)results32[i];

    // Simple averaging (optional) to reduce noise
    for (int i = 0; i < 5; i++) AvgAcc[i] += raw[i];
    AvgCount++;

    bool doPrint = false;
    const char *tag = "CHG";

    HeartbeatMs += TAPE_DBG_SAMPLE_MS;
    if (HeartbeatMs >= TAPE_DBG_HEARTBEAT_MS) {
      HeartbeatMs = 0;
      doPrint = true;
      tag = "HB";
    }

    if (AvgCount >= TAPE_DBG_AVG_N) {
      uint16_t avg[5];
      for (int i = 0; i < 5; i++) {
        avg[i] = (uint16_t)(AvgAcc[i] / TAPE_DBG_AVG_N);
        AvgAcc[i] = 0;
      }
      AvgCount = 0;

      // Print on change OR heartbeat
      if (!doPrint && AnyChanged(avg)) doPrint = true;

      if (doPrint) {
        PrintTapeLine(avg, tag);
        UpdateLast(avg);
      }
    }

    ES_Timer_InitTimer(TAPE_DBG_TIMER, TAPE_DBG_SAMPLE_MS);
  }

  return ReturnEvent;
}