/****************************************************************************
 Module
   PICFollower.c

 Notes
 Receives changes in beacon and tape sensor statuses and sends to PIC Leader

 Author:
 Mariam Colborn 2/16/26
****************************************************************************/
#include "ES_Configure.h"
#include "ES_Framework.h"
#include "PICFollower.h"
#include "dbprintf.h"
#include "PIC32_SPI_HAL.h"
#include <proc/p32mx170f256b.h>
#include <sys/attribs.h>
#include "PIC32_AD_Lib.h"


/*----------------------------- Module Defines ----------------------------*/
// bit masks
#define G_BEACON_BITMASK       (1u << 0)
#define B_BEACON_BITMASK       (1u << 1)
#define L_BEACON_BITMASK       (1u << 2)
#define R_BEACON_BITMASK       (1u << 3)
#define TAPE_MIDDLE_BITMASK    (1u << 4)
#define TAPE_LEFT_BITMASK      (1u << 5)
#define TAPE_RIGHT_BITMASK     (1u << 6)
#define TAPE_BACKLEFT_BITMASK  (1u << 7)
#define TAPE_BACKRIGHT_BITMASK (1u << 8)

// bit positions
#define G_BEACON_BIT            0
#define B_BEACON_BIT            1
#define L_BEACON_BIT            2
#define R_BEACON_BIT            3
#define TAPE_MIDDLE_BIT         4
#define TAPE_LEFT_BIT           5
#define TAPE_RIGHT_BIT          6
#define TAPE_BACKLEFT_BIT       7
#define TAPE_BACKRIGHT_BIT      8

// frequencies
#define G_BEACON_FREQ           3333 
#define B_BEACON_FREQ           1427
#define L_BEACON_FREQ           2000
#define R_BEACON_FREQ           909
#define DEADBAND                10 

#define FOLLOWER_TIMER          1
#define TIMEOUT_TICKS           100000UL // 40 ms = 100,000 ticks

/*---------------------------- Module Functions ---------------------------*/
void __ISR(_SPI_1_VECTOR, IPL6SOFT) SetDetection(void);
void __ISR(_INPUT_CAPTURE_1_VECTOR, IPL5SOFT) Beacons(void);
void __ISR(_TIMER_2_VECTOR, IPL4SOFT) Tapes(void);
void __ISR(_TIMER_3_VECTOR, IPL3SOFT) RolloverISR(void); 
void UpdateTapeVals(void);
void PrintCode(uint16_t);
uint32_t AbsDiff(uint32_t a, uint32_t b);
void UpdateBeacon(void);
void BeaconTimeout(void);
/*---------------------------- Module Variables ---------------------------*/
// with the introduction of Gen2, we need a module level Priority variable
static uint8_t MyPriority;
static volatile uint16_t Code;  // code of bits that will be sent to leader. 0 indicates not detected, 1 indicates detected
static uint16_t QueryByte;  // junk value for reading leader query, need somewhere to store it

// Beacon
static volatile uint16_t CaptureTime;
static volatile uint32_t NewCaptureTime;
static volatile uint32_t PrevCaptureTime = 0;
static volatile uint32_t RolloverCount = 0;
static volatile uint32_t PeriodTicks = 0;
static volatile uint32_t BeaconFreq;

// Tape
static volatile uint32_t TapeSenseM; 
static volatile uint32_t TapeSenseL;
static volatile uint32_t TapeSenseR;
static volatile uint32_t TapeSenseBL;
static volatile uint32_t TapeSenseBR;
static uint32_t TapeThreshold = 40;  // val to start with
static volatile uint32_t InitReading = 0;  // starting tape val of 0
static uint32_t ADC_Results[5];  // array of tape sensor results
/*------------------------------ Module Code ------------------------------*/
/****************************************************************************

****************************************************************************/
bool InitPICFollowerService(uint8_t Priority)
{
  ES_Event_t ThisEvent;
  __builtin_disable_interrupts();
  
  // init beacon and tape pins
  TRISAbits.TRISA2 = 1;  // beacon output
  TRISAbits.TRISA0 = 1;  // tape left
  TRISAbits.TRISA1 = 1; // tape middle
  TRISBbits.TRISB2 = 1; // tape right
  TRISBbits.TRISB3 = 1; // tape back left
  TRISBbits.TRISB12 = 1; // tape back right
  TRISBbits.TRISB4 = 1; // tape back right
  ANSELAbits.ANSA0 = 1;
  ANSELAbits.ANSA1 = 1;
  ANSELBbits.ANSB2 = 1; 
  ANSELBbits.ANSB3 = 1;
  ANSELBbits.ANSB12 = 1;
  //ANSELBbits.ANSB4 = 0;  // rB4 ss as digital
  ANSELBbits.ANSB14 = 0; // rb14 clock digital
  ADC_ConfigAutoScan(BIT0HI | BIT1HI | BIT4HI | BIT5HI | BIT12HI);

  // init input capture 1 for beacons
  IC1CONbits.ON = 0;       // disable before config
  IEC0CLR = _IEC0_IC1IE_MASK;     // Disable
  IPC1bits.IC1IP = 5;
  IPC1bits.IC1IS = 0;  // subpriority 0
  IC1Rbits.IC1R = 0;  // ra2, pin 9
  IC1CONbits.ICI = 0;      // interrupt on every capture
  IC1CONbits.C32 = 0;      // 16-bit capture mode
  IC1CONbits.ICM = 0b011;  // capture every rising edge
  IFS0CLR = _IFS0_IC1IF_MASK;     // Clear flag 
  IEC0SET = _IEC0_IC1IE_MASK;     // Enable
  IC1CONbits.ON = 1; 

  // init timer 2 for tapes
  T2CONbits.ON = 0;
  IEC0CLR = _IEC0_T2IE_MASK;   // Disable
  IPC2bits.T2IP = 4;
  T2CONbits.TCKPS = 0b011; // 1:8 prescaler
  PR2 = 4999; // 500 Hz -> Fires every 2 ms
  TMR2 = 0;
  IFS0CLR = _IFS0_T2IF_MASK;
  IEC0SET = _IEC0_T2IE_MASK;
  T2CONbits.ON = 1;

  // init timer 3 for beacon rollover
  T3CONbits.ON = 0;
  IEC0CLR = _IEC0_T3IE_MASK;      // Disable timer 3 interrupts
  T3CONbits.TCKPS = 0b011;  // 1:8 prescaler
  PR3 = 0xFFFF;          // free run max
  TMR3 = 0; 
  IPC3bits.T3IP = 3;
  IPC3bits.T3IS = 0;
  IC1CONbits.ICTMR = 0;   // timer 3 = 0
  IFS0CLR = _IFS0_T3IF_MASK;
  IEC0SET = _IEC0_T3IE_MASK;
  T3CONbits.ON = 1;     // Start Timer 3

  // init spi 
  SPISetup_DisableSPI(SPI_SPI1);
  IEC1bits.SPI1RXIE = 0; // disable interrupts in SPI
  IPC7bits.SPI1IP = 6; // high priority
  SPISetup_BasicConfig(SPI_SPI1);
  SPISetup_SetFollower(SPI_SPI1);
  SPISetup_SetBitTime(SPI_SPI1, 10000); // max sample time
  SPISetup_MapSDOutput(SPI_SPI1, SPI_RPB5);  // RB5 SDO
  SPISetup_MapSDInput(SPI_SPI1, SPI_RPB8); // RA4 SDI
  SPISetup_MapSSInput(SPI_SPI1, SPI_RPB4);  // rpa3 SS
  SPISetup_SetClockIdleState(SPI_SPI1, SPI_CLK_HI);  // ckp = 1
  SPISetup_SetActiveEdge(SPI_SPI1, SPI_SECOND_EDGE); // cke = 0
  SPISetEnhancedBuffer(SPI_SPI1, false);
  SPISetup_SetXferWidth(SPI_SPI1, SPI_16BIT);  // 16 bit transfer
  SPISetup_EnableSPI(SPI_SPI1);
  SPI1STATbits.SPIROV = 0;
  IFS1bits.SPI1RXIF = 0; // clear interrupts
  IEC1bits.SPI1RXIE = 1;  // enable interrupts
  
  Code = 0;
  TapeSenseL = InitReading;
  TapeSenseM = InitReading;
  TapeSenseR = InitReading;
  TapeSenseBR = InitReading;
  TapeSenseBL = InitReading;
  __builtin_enable_interrupts();
  MyPriority = Priority;
  ThisEvent.EventType = ES_INIT;
  ES_Timer_InitTimer(FOLLOWER_TIMER, 20);
  if (ES_PostToService(MyPriority, ThisEvent) == true)
  {
    return true;
  }
  else
  {
    return false;
  }
}


bool PostPICFollowerService(ES_Event_t ThisEvent)
{
  return ES_PostToService(MyPriority, ThisEvent);
}

ES_Event_t RunPICFollowerService(ES_Event_t ThisEvent)
{
  ES_Event_t ReturnEvent;
  ReturnEvent.EventType = ES_NO_EVENT; // assume no errors
  if (ThisEvent.EventType == ES_TIMEOUT && ThisEvent.EventParam == FOLLOWER_TIMER) {
      PrintCode(Code);
      BeaconTimeout();
      UpdateBeacon();
  
      
      ES_Timer_InitTimer(FOLLOWER_TIMER, 500);
  }
  return ReturnEvent;
}
/***************************************************************************
 private functions
 ***************************************************************************/

 /*------------------------------- ISRs -------------------------------*/
void __ISR(_SPI_1_VECTOR, IPL6SOFT) SetDetection(void) {
    if (SPI1STATbits.SPIROV == 1) {SPI1STATbits.SPIROV = 0;}  // clear overflow flag
    QueryByte = (uint16_t)SPI1BUF;  // read buf to clear it
    SPI1BUF = Code;
    IFS1bits.SPI1RXIF = 0;  // clear flag 
}

void __ISR(_INPUT_CAPTURE_1_VECTOR, IPL5SOFT) Beacons(void) {
  while (IC1CONbits.ICBNE) { CaptureTime = IC1BUF; } 
  if (IFS0bits.T3IF && (CaptureTime < 0x8000u)) { // check for rollovers
        RolloverCount++;
        IFS0CLR = _IFS0_T3IF_MASK;
    }
    NewCaptureTime = (RolloverCount << 16) | (uint32_t)CaptureTime;
    if (PrevCaptureTime != 0) {     // Not first time around
      PeriodTicks = NewCaptureTime - PrevCaptureTime;
        if (PeriodTicks != 0) {
        BeaconFreq = 2500000UL / PeriodTicks; 
      }
     }
  PrevCaptureTime = NewCaptureTime;
  IFS0CLR = _IFS0_IC1IF_MASK;
}

void __ISR(_TIMER_3_VECTOR, IPL3SOFT) RolloverISR(void) 
{  
    // If Timer 3 is pending
    if (IFS0bits.T3IF) {
        RolloverCount++;
        IFS0CLR = _IFS0_T3IF_MASK;
    }
}

void __ISR(_TIMER_2_VECTOR, IPL4SOFT) Tapes(void) {
  IFS0CLR = _IFS0_T2IF_MASK;
  UpdateTapeVals();
  if (TapeSenseM > TapeThreshold) { // middle tape detected
    Code |= TAPE_MIDDLE_BITMASK;
  }
  if (TapeSenseM <= TapeThreshold) {
    Code &= ~TAPE_MIDDLE_BITMASK;
  }
    if (TapeSenseL > TapeThreshold) { // left tape detected
    Code |= TAPE_LEFT_BITMASK;
  }
  if (TapeSenseL <= TapeThreshold) {
    Code &= ~TAPE_LEFT_BITMASK;
  }
    if (TapeSenseR > TapeThreshold) { // right tape detected
    Code |= TAPE_RIGHT_BITMASK;
  }
  if (TapeSenseR <= TapeThreshold) {
    Code &= ~TAPE_RIGHT_BITMASK;
  }
  if (TapeSenseBR > TapeThreshold) { // back right tape detected
    Code |= TAPE_BACKRIGHT_BITMASK;
  }
  if (TapeSenseBR <= TapeThreshold) {
    Code &= ~TAPE_BACKRIGHT_BITMASK;
  }
  if (TapeSenseBL > TapeThreshold) { // back left tape detected
    Code |= TAPE_BACKLEFT_BITMASK;
  }
  if (TapeSenseBL <= TapeThreshold) {
    Code &= ~TAPE_BACKLEFT_BITMASK;
  }
}

/*------------------------------- Beacon Helpers -------------------------------*/
void UpdateBeacon(void) {
  uint32_t curFreq = BeaconFreq;

  // find the closest target frequency 
  uint32_t Blue = AbsDiff(curFreq, B_BEACON_FREQ);
  uint32_t Green = AbsDiff(curFreq, G_BEACON_FREQ);
  uint32_t Left = AbsDiff(curFreq, L_BEACON_FREQ);
  uint32_t Right = AbsDiff(curFreq, R_BEACON_FREQ);

  uint32_t closest = Blue;
  uint8_t MaskToUse = B_BEACON_BITMASK;
  if (Green < closest) {
    closest = Green;
    MaskToUse = G_BEACON_BITMASK;
  }
  if (Left < closest) {
    closest = Left;
    MaskToUse = L_BEACON_BITMASK;
  }
  if (Right < closest) {
    closest = Right;
    MaskToUse = R_BEACON_BITMASK;
  }

  if (closest <= DEADBAND) {
    uint16_t LocalCode = Code;
    LocalCode &= ~(G_BEACON_BITMASK | B_BEACON_BITMASK | L_BEACON_BITMASK | R_BEACON_BITMASK);
    LocalCode |= MaskToUse;
    Code = LocalCode;
  }
}

// check if beacon is no longer detected
void BeaconTimeout(void) {
  uint32_t curTime = (RolloverCount << 16) | (uint32_t)TMR3;
  uint32_t ticksSince = curTime - NewCaptureTime;
  if (NewCaptureTime != 0 && ticksSince > TIMEOUT_TICKS) { // if the difference between current time and the last capture is large enough, beacon gone
    BeaconFreq = 0;
    uint16_t code = Code;
    code &= ~(G_BEACON_BITMASK | B_BEACON_BITMASK | L_BEACON_BITMASK | R_BEACON_BITMASK);
    Code = code;
  }
}

uint32_t AbsDiff(uint32_t a, uint32_t b)
{
    uint32_t diff;
    if (a > b) {
        diff = a - b;
    }
    else {
        diff = b - a;
    }
    return diff;
}
/*------------------------------- Tape Helpers -------------------------------*/
void UpdateTapeVals(void){
  ADC_MultiRead(ADC_Results);
  TapeSenseL = ADC_Results[0];
  TapeSenseM = ADC_Results[1];
  TapeSenseR = ADC_Results[2];
  TapeSenseBL = ADC_Results[3];
  TapeSenseBR = ADC_Results[4];
}
/*------------------------------- Print Helpers -------------------------------*/
void PrintCode(uint16_t code)
{
    DB_printf("Code: %d ", code);
    if (code & G_BEACON_BITMASK)
    {
        DB_printf("Green Beacon Detected\n");
    }
    if (code & B_BEACON_BITMASK)
    {
        DB_printf("Blue Beacon Detected\n");
    }
    if (code & L_BEACON_BITMASK)
    {
        DB_printf("Left Beacon Detected\n");
    }
    if (code & R_BEACON_BITMASK)
    {
        DB_printf("Right Beacon Detected\n");
    }
        if (code & TAPE_LEFT_BITMASK)
    {
        DB_printf("Left Tape Detected\n");
    }
            if (code & TAPE_MIDDLE_BITMASK)
    {
        DB_printf("Middle Tape Detected\n");
    }
    if (code & TAPE_RIGHT_BITMASK)
    {
        DB_printf("Right Tape Detected\n");
   }
   if (code & TAPE_BACKRIGHT_BITMASK)
    {
        DB_printf("Back Right Tape Detected\n");
    }
    if (code & TAPE_BACKLEFT_BITMASK)
    {
        DB_printf("Back Left Tape Detected\n");
    }
}
/*------------------------------ End of file ------------------------------*/

