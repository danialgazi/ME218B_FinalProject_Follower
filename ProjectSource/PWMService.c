/****************************************************************************
 Module
   PWMService.c

 Revision
   1.0.1

 Description
   This is a PWM service file for implementing a simple PWM service under the
   Gen2 Events and Services Framework.

 Notes

 History
 When           Who     What/Why
 -------------- ---     --------
 01/16/12 09:58 jec      began conversion from TemplateFSM.c
 01/20/26 23:27 DA       created new PWM service file
****************************************************************************/
/*----------------------------- Include Files -----------------------------*/
/* include header files for this state machine as well as any machines at the
   next lower level in the hierarchy that are sub-machines to this machine
*/
#include "ES_Configure.h"
#include "ES_Framework.h"
#include "PWMService.h"
#include "ADService.h"
#include "dbprintf.h"
#include <sys/attribs.h>  // For creating ISRs
#include <xc.h>           // Also for interrupts

/*----------------------------- Module Defines ----------------------------*/
#define PRESCALER2 0b00       // 1:1 (for timer 2: PWM)
#define PRESCALER3 0b011      // 1:8 (for timer 3: encoder)
#define POT_RANGE 1023        // potentiometer value range
#define PWM_TIMER_PERIOD 100  // [ms], PWM timer period (100ms = 10Hz)
#define PWM_CHANNEL 0b0101    // PWM channel for motor pins 1 and 2 (OC1 and OC2)
#define ENC_MIN_PERIOD 370    // Encoder Min period (found empirically)
#define ENC_MAX_PERIOD 3000   // Encoder Max period (found empirically)
#define NUM_LEDS       8      // Number of LEDs in bar graph
#define MOTOR_GEAR_RATIO 5.9  // Motor Gear reduction (5.9:1)
#define MOTOR_PPR 512         // Motor pulses per rev
#define MOTOR_DIR_STATE PORTAbits.RA0  // Read motor direction pin
#define PRINT_RPM_TIMER_PERIOD 200   // [ms], ES timer for printing RPM to monitor (200ms = 5 Hz)

// LEDs
#define LED1 LATBbits.LATB3
#define LED2 LATBbits.LATB4
#define LED3 LATBbits.LATB5
#define LED4 LATBbits.LATB11
#define LED5 LATBbits.LATB12
#define LED6 LATBbits.LATB13
#define LED7 LATBbits.LATB14
#define LED8 LATAbits.LATA1



/*---------------------------- Module Functions ---------------------------*/
/* prototypes for private functions for this service.They should be functions
   relevant to the behavior of this service
*/
void EncoderPeriodHandler(void);
uint16_t GetMotorRPM(uint16_t encoderPeriod);
void SetMotorDrive(bool directionPinState, uint32_t dutyCycle);

/*---------------------------- Module Variables ---------------------------*/
// with the introduction of Gen2, we need a module level Priority variable
static uint8_t MyPriority;
volatile uint16_t encoderCount = 0;
volatile uint16_t prevEncoderEdgeTime = 0;
volatile uint16_t encoderPeriod = 0;
uint8_t numLEDsOn = 0;

/*------------------------------ Module Code ------------------------------*/
/****************************************************************************
 Function
     InitPWMService

 Parameters
     uint8_t : the priorty of this service

 Returns
     bool, false if error in initialization, true otherwise

 Description
     Saves away the priority, and does any
     other required initialization for this service
 Notes

 Author
     Daniel Algazi, 1/20/2026, 23:28
****************************************************************************/
bool InitPWMService(uint8_t Priority)
{
  DDPCONbits.JTAGEN = 0;  // *** RB10 and RB11 need this disabled to work
  ES_Event_t ThisEvent;

  MyPriority = Priority;
  /********************************************
   in here you write your initialization code
   *******************************************/

  // Set pins to digital/analog
  ANSELAbits.ANSA0 = 0;     // RA0 to digital (motor direction pin)
//  ANSELBbits.ANSB9 = 0;   // RB9 to digital (encoder A pin)
//  ANSELBbits.ANSB10 = 0;  // RB10 to digital (encoder B pin)
  ANSELBbits.ANSB15 = 0;    // RB15 to digital (Motor pin)
  // ANSELBbits.ANSB8 = 0;  // RB8 to digital (Motor pin)
  ANSELBbits.ANSB3 = 0;     // RB3 to digital  (LED 1)
//  ANSELBbits.ANSB4 = 0;     // RB4 to digital  (LED 2)
//  ANSELBbits.ANSB5 = 0;     // RB5 to digital  (LED 3)
//  ANSELBbits.ANSB11 = 0;    // RB11 to digital (LED 4)
  ANSELBbits.ANSB12 = 0;    // RB12 to digital (LED 5)
  ANSELBbits.ANSB13 = 0;    // RB13 to digital (LED 6)
  ANSELBbits.ANSB14 = 0;    // RB14 to digital (LED 7)
  ANSELAbits.ANSA1 = 0;     // RA1 to digital  (LED 8)
//  ANSELAbits.ANSA2 = 0;     // RA2 to digital (for measuring runtime, part 2.3)


  // Set pins to input/output
  TRISAbits.TRISA0 = 1;     // RA0 to input (motor direction pin)
  TRISBbits.TRISB9 =  1;    // RB9 to input (encoder A pin)
  TRISBbits.TRISB10 = 1;    // RB10 to input (encoder B pin)
  TRISBbits.TRISB8 = 0;     // RB8 to output (Motor DC pin #1)
  TRISBbits.TRISB15 = 0;    // RB15 to output (for Motor DC pin #2)
  TRISBbits.TRISB3 = 0;     // RB3 to output  (LED 1)
  TRISBbits.TRISB4 = 0;     // RB4 to output  (LED 2)
  TRISBbits.TRISB5 = 0;     // RB5 to output  (LED 3)
  TRISBbits.TRISB11 = 0;    // RB11 to output (LED 4)
  TRISBbits.TRISB12 = 0;    // RB12 to output (LED 5)
  TRISBbits.TRISB13 = 0;    // RB13 to output (LED 6)
  TRISBbits.TRISB14 = 0;    // RB14 to output (LED 7)
  TRISAbits.TRISA1 = 0;     // RA1 to output  (LED 8)
  TRISAbits.TRISA2 = 0;     // RA2 to output (for measuring runtime, part 2.3)

  // Set one of the motor DC pins to low, just to start
  LATBbits.LATB15 = 0;

  // Use a pin for measuring math calculation runtime (part 2.3)
  LATAbits.LATA2 = 0;
  
  // Timer Setup ****************************************
  
  // Start ES PWM Timer to check for next duty cycle value
  ES_Timer_InitTimer(PWM_TIMER, PWM_TIMER_PERIOD);

  // Start ES Timer for printing out RPM
  ES_Timer_InitTimer(PRINT_RPM_TIMER, PRINT_RPM_TIMER_PERIOD);

  // Turn off Timers
  T2CONbits.ON = 0;     // Timer2 (for PWM)
  T3CONbits.ON = 0;     // Timer3 (for encoder)

  // Base Timer2 on PBClk / prescaler
  T2CONbits.TCS = 0;           // use PBClk as clock source
  T2CONbits.TCKPS = PRESCALER2; // set the prescale value

  // Base Timer3 on PBClk / prescaler
  T3CONbits.TCS = 0;           // use PBClk as clock source
  T3CONbits.TCKPS = PRESCALER3; // set the prescale value

  // 1. Set PWM period by writing to the selected timer period register (PRy)
  // f_pwm = f_pb / ((prescaler * (PRy + 1))
  // PR2 = f_pb / (prescaler * f_pwm) - 1 = 20,000,000 / (6300) - 1
  PR2 = 3174;    // For Timer 2 (PWM frequency), assuming 1:1 prescaler
  
  // For timer3: set to max WHY???
  PR3 = 0xFFFF;

  // PWM Setup ******************************************
  // OC1 (Motor Pin 1)
  // OC2 (Motor Pin 2)

  // Turn off OC systems before changing anything
  OC1CONbits.ON = 0;    // PWM for motor pin #1
  OC2CONbits.ON = 0;    // PWM for other pin #2

  // Output Compare Timer Select: set timer2 as default for both motor pins
  OC1CONbits.OCTSEL = 0;    // motor pin #1
  OC2CONbits.OCTSEL = 0;    // motor pin #2

  // Set PWM mode with no fault detect
  OC1CONbits.OCM = 0b110;   // motor pin #1
  OC2CONbits.OCM = 0b110;   // motor pin #2

  // 2. Set the PWM duty cycle by writing to the OCxRS register.
  OC1RS = 0;    // Repeating cycle, set to 0 initially
  OC2RS = 0;    // Repeating cycle, set to 0 initially
  
  // 3. Write to OCxR register with the initial duty cycle (just for first loop) 
  OC1R = 0;     // Initial cycle, set to 0
  OC2R = 0;     // Initial cycle, set to 0

  // Map OC1 (channel 1) and OC2 (channel 2) to the correct motor pins
  RPB8Rbits.RPB8R = PWM_CHANNEL;  // initialize motor pin 1 to PWM
  RPB15Rbits.RPB15R = PWM_CHANNEL; // initialize motor pin 2 to PWM

  // **** Interrupt (Input compare module) setup ****

  IC2CONbits.ON = 0;             // Disable input capture 2 (IC2) module before editing

  INTCONbits.MVEC = 1;           // Multi-Vector Mode
  IC2CONbits.ICM = 0b011;        // Count every rising edge
  IC2CONbits.ICTMR = 0;          // Use Timer3 for edge counting
  IPC2bits.IC2IP = 3;            // Set interrupt priority (1 = low, 7 = high), match ISR priority
  IPC2bits.IC2IS = 0;            // Set interrupt sub priority
  IFS0CLR = _IFS0_IC2IF_MASK;    // Clear pending interrupts
  IEC0bits.IC2IE = 1;            // Enable Input Capture 2 (IC2)
  IC2Rbits.IC2R =  0b0100;       // Map Encoder A pin (RPB9) to Input Capture 2

  __builtin_enable_interrupts(); // Global enable

  IC2CONbits.ON = 1;             // Enable input capture module after editing


  // **** end interrupt setup ****

  // Turn PWM modules back on for both motor pins
  OC1CONbits.ON = 1;
  OC2CONbits.ON = 1;

  // Turn clocks back on
  T2CONbits.ON = 1;   // PWM clock
  T3CONbits.ON = 1;   // Encoder clock

  // Post the initial transition event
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
     PostPWMService

 Parameters
     EF_Event_t ThisEvent ,the event to post to the queue

 Returns
     bool false if the Enqueue operation failed, true otherwise

 Description
     Posts an event to this state machine's queue
 Notes

 Author
     Daniel Algazi, 1/20/2026, 23:28
****************************************************************************/
bool PostPWMService(ES_Event_t ThisEvent)
{
  return ES_PostToService(MyPriority, ThisEvent);
}

/****************************************************************************
 Function
    RunPWMService

 Parameters
   ES_Event_t : the event to process

 Returns
   ES_Event, ES_NO_EVENT if no error ES_ERROR otherwise

 Description
   add your description here
 Notes

 Author
     Daniel Algazi, 1/20/2026, 23:28
****************************************************************************/
ES_Event_t RunPWMService(ES_Event_t ThisEvent)
{
  ES_Event_t ReturnEvent;
  ReturnEvent.EventType = ES_NO_EVENT; // assume no errors
  /********************************************
   in here you write your service code
   *******************************************/

  if (ThisEvent.EventType == ES_TIMEOUT) {
    if (ThisEvent.EventParam == PWM_TIMER) {
      // Calculate new duty cycle
      uint32_t newDutyCycle = (getPotVal() * (PR2 + 1)) / POT_RANGE;  // "HIGH time" in timer tick units

      // ***** CRITICAL REGION *****
      // Keep encoder value from changing while we're using it
      __builtin_disable_interrupts(); // Global disable
      uint16_t currentEncoderPeriod = encoderPeriod;
      __builtin_enable_interrupts();
      // ***** END CRITICAL REGION *****

      // Set the LED bars according to encoder period length
      // 8 = max speed (encoder period small), 1 = min speed (enc period large)
      numLEDsOn = (NUM_LEDS - 1) * currentEncoderPeriod / (ENC_MAX_PERIOD - ENC_MIN_PERIOD);

      if (numLEDsOn > NUM_LEDS) numLEDsOn = NUM_LEDS;   // Never exceed actual number of LEDS available
      if (numLEDsOn < 1) numLEDsOn = 1;                 // Never go below 1 LED on

      // Set the LEDs
      LED1 = (numLEDsOn >= 1);
      LED2 = (numLEDsOn >= 2);
      LED3 = (numLEDsOn >= 3);
      LED4 = (numLEDsOn >= 4);
      LED5 = (numLEDsOn >= 5);
      LED6 = (numLEDsOn >= 6);
      LED7 = (numLEDsOn >= 7);
      LED8 = (numLEDsOn >= 8);

      // Set motor direction (0, 1) and duty cycle (0-100)
      SetMotorDrive(MOTOR_DIR_STATE, PR2 * 95/100);

      // Reset timer
      ES_Timer_InitTimer(PWM_TIMER, PWM_TIMER_PERIOD);

    } else if (ThisEvent.EventParam == PRINT_RPM_TIMER) { // Print slower than calculation

      // ***** CRITICAL REGION *****
      // Keep encoder value from changing while we're using it
      __builtin_disable_interrupts(); // Global disable
      uint16_t currentEncoderPeriod = encoderPeriod;
      __builtin_enable_interrupts();
      // ***** END CRITICAL REGION *****

      // Print out Motor RPM
      DB_printf("RPM: %d\n", GetMotorRPM(currentEncoderPeriod));

      // Restart RPM print timer
      ES_Timer_InitTimer(PRINT_RPM_TIMER, PRINT_RPM_TIMER_PERIOD);

    }
  }

  return ReturnEvent;
}

/***************************************************************************
 private functions
 ***************************************************************************/

/*
Name: EncoderPeriodHandler
Function: ISR for DC motor encoder period calculations.
Params: None
Outputs: None
*/
void __ISR(_INPUT_CAPTURE_2_VECTOR, IPL3AUTO) EncoderPeriodHandler(void) {

  uint32_t encoderEdgeTime = IC2BUF;  // Read the buffer to clear it

  encoderPeriod = encoderEdgeTime - prevEncoderEdgeTime;    // Calc the encoder period

  prevEncoderEdgeTime = encoderEdgeTime;  // Reset previous to current
  IFS0CLR = _IFS0_IC2IF_MASK;             // Clear pending interrupts
}

/*
Name: GetMotorRPM
Function: Calculate motor RPM and return it.
Params: None
Outputs: Motor RPM
*/
uint16_t GetMotorRPM(uint16_t encoderPeriod) {

  if (encoderPeriod == 0) return 0;   // don't divide by zero

  // Pre-calculate constants to avoid overflow
  // rpm = FREQ_PB_CLK * secToMinConversion / (prescaler * motor pulses per rev * gear ratio * encoder period);
  // rpm = 20000000 * 60 / (8 * 512 * 5.9) / encoderPeriod;

  uint16_t rpm = 49656UL / encoderPeriod; // Unsigned Long to avoid overflow

  return rpm;
}


/*
Name: SetMotorDrive
Function: Set motor direction and duty cycle with Drive-Brake Mode
Params: direction pin value and duty cycle
Outputs: None
*/
void SetMotorDrive(bool directionPinState, uint32_t dutyCycle) {
  // DRIVE-BRAKE MODE
  if (directionPinState == 1) {
    OC1RS = dutyCycle;
    OC2RS = 0;
  } else if (directionPinState == 0) {
    OC1RS = 0;
    OC2RS = dutyCycle;
  }
}

/*------------------------------- Footnotes -------------------------------*/
/*------------------------------ End of file ------------------------------*/

