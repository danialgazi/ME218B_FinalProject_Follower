/****************************************************************************
 Module
   PICFollower.c

 Notes
 Receives changes in beacon and tape sensor statuses and sends to PIC Leader

****************************************************************************/
#include "ES_Configure.h"
#include "ES_Framework.h"
#include "PICFollower.h"
#include "dbprintf.h"
#include "PIC32_SPI_HAL.h"
#include <proc/p32mx170f256b.h>
#include <sys/attribs.h>
#include "MotorService.h"

/*----------------------------- Module Defines ----------------------------*/
#define G_BEACON_BITMASK        (1u << 0)
#define B_BEACON_BITMASK        (1u << 1)
#define TAPE_MIDDLE_BITMASK       (1u << 2)
#define TAPE_LEFT_BITMASK      (1u << 3)
#define TAPE_RIGHT_BITMASK     (1u << 4)

#define G_BEACON_BIT            0
#define B_BEACON_BIT            1
#define TAPE_MIDDLE_BIT         2
#define TAPE_LEFT_BIT           3
#define TAPE_RIGHT_BIT          4
/*---------------------------- Module Functions ---------------------------*/
void __ISR(_SPI_1_VECTOR, IPL5SOFT) SetDetection(void);
void __ISR(_INPUT_CAPTURE_1_VECTOR, IPL7SOFT) BeaconG(void);
void __ISR(_INPUT_CAPTURE_2_VECTOR, IPL7SOFT) BeaconB(void);
//void __ISR(_TIMER_2_VECTOR, IPL6SOFT) TapeM(void);
//void __ISR(_TIMER_3_VECTOR, IPL6SOFT) TapeL(void);
//void __ISR(_TIMER_4_VECTOR, IPL6SOFT) TapeR(void);
/*---------------------------- Module Variables ---------------------------*/
// with the introduction of Gen2, we need a module level Priority variable
static uint8_t MyPriority;
static volatile uint8_t Code;
static uint8_t QueryByte;
static volatile uint8_t curPin_G;
static volatile uint8_t curPin_B;
static volatile uint8_t curPin_M;
static volatile uint8_t curPin_L;
static volatile uint8_t curPin_R;
/*------------------------------ Module Code ------------------------------*/
/****************************************************************************

****************************************************************************/
bool InitPICFollowerService(uint8_t Priority)
{
  ES_Event_t ThisEvent;
  __builtin_disable_interrupts();
  
  // init beacon and tape pins
  TRISAbits.RA2 = 1;  // beacon green
  TRISAbits.RA3 = 1;  // beacon blue
  TRISAbits.RA0 = 1;  // tape left
  TRISAbits.RA1 = 1; // tape middle
  TRISBbits.RB2 = 1; // tape right
  ANSELBbits.RB2 = 1; 
  ANSELAbits.RA0 = 1;
  ANSELAbits.RA1 = 1;

  // init input capture 1 for beacon G
  IC1CONbits.ON = 0;       // disable before config
  IEC0CLR = _IEC0_IC1IE_MASK;     // Disable
  IPC1bits.IC1IP = 7;
  IPC2bits.IC2IS = 0;  // subpriority 0
  IC1Rbits.IC1R = 0;
  IC1CONbits.ICI = 0;      // interrupt on every capture
  IC1CONbits.C32 = 0;      // 16-bit capture mode
  IC1CONbits.ICM = 1;  // capture every edge
  IFS0CLR = _IFS0_IC1IF_MASK;     // Clear flag 
  IEC0SET = _IEC0_IC1IE_MASK;     // Enable
  IC1CONbits.ON = 1; 

  // init input capture 2 for beacon B
  IC2CONbits.ON = 0;       // disable before config
  IEC0CLR = _IEC0_IC2IE_MASK;     // Disable
  IPC2bits.IC2IP = 7;
  IPC2bits.IC2IS = 1;  // subpriority 1
  IC2Rbits.IC2R = 0;
  IC2CONbits.ON = 0;       // disable before config
  IC2CONbits.ICI = 0;      // interrupt on every capture
  IC2CONbits.C32 = 0;      // 16-bit capture mode
  IC2CONbits.ICM = 1;  // capture every edge
  IFS0CLR = _IFS0_IC2IF_MASK;     // Clear flag
  IEC0SET = _IEC0_IC2IE_MASK;     // Enable
  IC2CONbits.ON = 1; 

/*
  // init timer 2 for middle tape
  IPC2bits.T2IP = 6;
  // set sub priority
  T2CONbits.ON = 0;
  T2CONbits.TCKPS = 0b011; // 1:8 prescaler
  PR2 = 4999; // 500 Hz -> Fires every 2 ms
  TMR2 = 0;
  IFS0CLR = _IFS0_T2IF_MASK;
  IEC0SET = _IEC0_T2IE_MASK;
  T2CONbits.ON = 1;

  // init timer 3 for left tape
  IPC3bits.T3IP = 6;
  // set sub priority
  T3CONbits.ON = 0;
  T3CONbits.TCKPS = 0b011; // 1:8 prescaler
  PR3 = 4999; // 500 Hz -> Fires every 2 ms
  TMR3 = 0;
  IFS0CLR = _IFS0_T3IF_MASK;
  IEC0SET = _IEC0_T3IE_MASK;
  T3CONbits.ON = 1;

  // init timer 4 for right tape
  IPC4bits.T4IP = 6;
  // set subpriority
  T4CONbits.ON = 0;
  T4CONbits.TCKPS = 0b011; // 1:8 prescaler
  PR4 = 4999; // 500 Hz -> Fires every 2 ms
  TMR4 = 0;
  IFS0CLR = _IFS0_T4IF_MASK;
  IEC0SET = _IEC0_T4IE_MASK;
  T4CONbits.ON = 1;
*/

  // init spi 
  SPISetup_DisableSPI(SPI_SPI1);
  IEC1bits.SPI1RXIE = 0; // disable interrupts in SPI
  IPC6bits.SPI1IP = 6; // high priority
  SPISetup_BasicConfig(SPI_SPI1);
  SPISetup_SetFollower(SPI_SPI1, SPI_SMP_MID);
  SPISetup_SetBitTime(SPI_SPI1, 10000); // max sample time
  SPISetup_MapSDOutput(SPI_SPI1, SPI_RPB5);  // RB5 SDO
  SPISetup_MapSDInput(SPI_SPI1, SPI_RPB8); // RB8 SDI
  SPISetup_MapSSInput(SPI_SPI1, SPI_RPB3);  // rb3 SS
  SPISetup_SetClockIdleState(SPI_SPI1, SPI_CLK_HI);  // ckp = 1
  SPISetup_SetActiveEdge(SPI_SPI1, SPI_SECOND_EDGE); // cke = 0
  SPISetEnhancedBuffer(SPI_SPI1, false);
  SPISetup_SetXferWidth(SPI_SPI1, SPI_8BIT);  // 8 bit transfer
  SPISetup_EnableSPI(SPI_SPI1);
  SPI1STATbits.SPIROV = 0;
  IFS1bits.SPI1RXIF = 0; // clear interrupts
  IEC1bits.SPI1RXIE = 1;  // enable interrupts
  
  Code = 0;
  SPI1BUF = Code;
  __builtin_enable_interrupts();
  MyPriority = Priority;
  return true;
}

/***************************************************************************
 private functions
 ***************************************************************************/
void __ISR(_SPI_1_VECTOR, IPL5SOFT) SetDetection(void) {
    if (SPI1STATbits.SPIROV == 1) {SPI1STATbits.SPIROV = 0;}  // clear overflow flag
    QueryByte = (uint8_t)SPI1BUF;  // read buf to clear it
    SPI1BUF = Code;
    IFS1bits.SPI1RXIF = 0;  // clear flag 
}

void __ISR(_INPUT_CAPTURE_1_VECTOR, IPL7SOFT) BeaconG(void) {
  while (IC1CONbits.ICBNE) { volatile uint16_t time = IC1BUF; }  // drain the time val of input capture, dont need it
  curPin_G = PORTAbits.RA2;
  if (curPin_G != ((Code & G_BEACON_BITMASK) >> G_BEACON_BIT)){ // change in state
    ES_Event_t NewEvent;
    if (curPin_G == 1) { // detected
      Code |= G_BEACON_BITMASK; 
    }
    else {
      Code &= ~G_BEACON_BITMASK;
    }
  }
  IFS0CLR = _IFS0_IC1IF_MASK;
}

void __ISR(_INPUT_CAPTURE_2_VECTOR, IPL7SOFT) BeaconB(void) {
  while (IC2CONbits.ICBNE) { volatile uint16_t time = IC2BUF; }  // drain the time val of input capture, dont need it
  curPin_B = PORTAbits.RA3;
  if (curPin_B != ((Code & B_BEACON_BITMASK) >> B_BEACON_BIT)){ // change in state
    ES_Event_t NewEvent;
    if (curPin_B == 1) { // detected
      Code |= B_BEACON_BITMASK; 
    }
    else {
      Code &= ~B_BEACON_BITMASK; 
    }
  }
  IFS0CLR = _IFS0_IC2IF_MASK;
}

//void __ISR(_TIMER_2_VECTOR, IPL6SOFT) TapeM(void) {}

//void __ISR(_TIMER_3_VECTOR, IPL6SOFT) TapeL(void) {}

//void __ISR(_TIMER_4_VECTOR, IPL6SOFT) TapeR(void) {}
/*------------------------------- Footnotes -------------------------------*/
/*------------------------------ End of file ------------------------------*/

