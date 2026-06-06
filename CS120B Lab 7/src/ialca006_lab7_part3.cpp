/*        Your Name & E-mail: Isaiah Alcayde ialca006@ucr.edu

*          Discussion Section: 022

 *         Assignment: Lab 7  Exercise 1

 *         Exercise Description:

 *         I acknowledge all content contained herein, excluding template or example code, is my own original work.

 *         Demo Link: 

 */
#include <avr/interrupt.h>
#include <avr/io.h>
#include "timerISR_lab7_sp2025-1.h"
#include "helper_lab7_sp2025-1.h"
#include "periph_lab7_sp2025-1.h"


#define NUM_TASKS 6 //TODO: Change to the number of tasks being used

//Task struct for concurrent synchSMs implmentations
typedef struct _task{
	signed 	 char state; 		//Task's current state
	unsigned long period; 		//Task period
	unsigned long elapsedTime; 	//Time elapsed since last task tick
	int (*TickFct)(int); 		//Task tick function
} task;

volatile unsigned char joystick_y = 0;  // 0=idle 1=up(CW) 2=down(CCW)
volatile unsigned char joystick_x = 0;  // 0=center 1=left 2=right
volatile unsigned int  servo_pos = 2999; // OCR1A value, start at center
volatile unsigned long stepper_speed = 3;
volatile unsigned char buzzer_state = 0; // 0 = off, 1 = speed up, 2 - speed down, 3 idle
volatile unsigned long idle_timer = 0; // idle time tracker for 3 note alert 

const unsigned long JOYSTICK_PERIOD = 100;
const unsigned long STEPPER_PERIOD = 1;
const unsigned long LED_PERIOD = 300;
const unsigned long SERVO_PERIOD = 100;
const unsigned long GCD_PERIOD = 1;
const unsigned long BUTTON_PERIOD = 100;
const unsigned long BUZZER_PERIOD = 200;

task tasks[NUM_TASKS]; // declared task array with 5 tasks


void TimerISR() {
	for ( unsigned int i = 0; i < NUM_TASKS; i++ ) {                   // Iterate through each task in the task array
		if ( tasks[i].elapsedTime == tasks[i].period ) {           // Check if the task is ready to tick
			tasks[i].state = tasks[i].TickFct(tasks[i].state); // Tick and set the next state for this task
			tasks[i].elapsedTime = 0;                          // Reset the elapsed time for the next tick
		}
		tasks[i].elapsedTime += GCD_PERIOD;                        // Increment the elapsed time by GCD_PERIOD
	}
}


// int stages[8] = {0b0001, 0b0011, 0b0010, 0b0110, 0b0100, 0b1100, 0b1000, 0b1001};//Stepper motor phases
int stages[8] = {0b0001, 0b0011, 0b0010, 0b0110, 0b0100, 0b1100, 0b1000, 0b1001};

enum Joystick_States{JoystickStart, Joystick_Read};
int TickFct_Joystick(int state);

enum Stepper_states{StepperStart, Stepper_Move};
int TickFct_Stepper(int state);

enum LED_States{LedStart, LEDRun};
int TickFct_LED(int state);

enum Servo_States{ServoStart, ServoRun };
int TickFct_Servo(int state);

enum Button_States{ButtonStart, ButtonRead};
int TickFct_Button(int state);

enum Buzzer_States{BuzzerStart, BuzzerIdle, BuzzerPlay};
int TickFct_Buzzer(int state);

int TickFct_Joystick(int state){
    static unsigned char i;
    switch(state){ // transitions
        case JoystickStart:
            state = Joystick_Read;
            break;
        case Joystick_Read:
            state = Joystick_Read;
            break;
        
        default:
            state = JoystickStart;
            break;
    }
    switch(state){ // state actions
        case JoystickStart:
            break;
        case Joystick_Read:{
            unsigned int vry = ADC_read(1); // y axis - stepper
            unsigned int vrx = ADC_read(0); // x axis - servo
            // Y axis: stepper
            if (vry < 300){
                joystick_y = 1; //left
            }
            else if(vry > 700){
                joystick_y = 2; //right
            }
            else{
                joystick_y = 0; //idle
            }
            // start idle timer if joystick not moving
            if(joystick_y == 0){
                idle_timer++;
            }
            else{ // joystick moving
                idle_timer = 0;
                if(buzzer_state == 3){
                    buzzer_state = 0;
                }
            }

            // if idle for more than 10 seconds, idle buzzer sound flag plays
            if(idle_timer >= 100 && buzzer_state == 0){
                buzzer_state = 3;
            }

            // x axis: servo
            servo_pos = map_value(0, 1023, 999, 4999, vrx);

            if(vrx < 300){
                joystick_x = 1; // left
            }
            else if(vrx > 700){
                joystick_x = 2;
            }
            else{
                joystick_x = 0;
            }
            break;
        }
        default:
            break;
    }
    return state;
}

int TickFct_Stepper(int state){
    static signed char i = 0;  // controls the magnets on each tick of the motor. 8 ticks is 1 full rotation, move the stepper motor a different angle every i
    static unsigned long phase__speed_timer = 0;

    switch(state){ // transitions
        case StepperStart:
            state = Stepper_Move;
            break;
        case Stepper_Move:
            state = Stepper_Move;
            break;
        default:
            state = StepperStart;
            break;
    }
    switch(state){ // state actions
        case StepperStart:
            break;
        case Stepper_Move:
            // check if joystick idle, stop motor and reset timer
            if(joystick_y == 0){
                PORTB = (PORTB & 0x03);
                phase__speed_timer = 0;
                break;
            }

            // tick every 1 ms
            phase__speed_timer++;

            // if not enough time has passed, wait
            if(phase__speed_timer < stepper_speed){
                break;
            }
            // time threshold good, move motor
            phase__speed_timer = 0;


            if(joystick_y == 1){
                i--;
                if(i < 0) i = 7;
            }
            else if(joystick_y == 2){
                i++;
                if(i > 7) i = 0;
            }
            PORTB = (PORTB & 0x03) | (stages[i] << 2);
            break;
        default:
            break;
    }
    return state;
}

int TickFct_Servo(int state){
    switch(state){ // transitions
        case ServoStart:
            state = ServoRun;
            break;
        case ServoRun:
            state = ServoRun;
            break;
        default:
            state = ServoStart;
            break;
    }
    switch(state){ // actions
        case ServoStart:
            break;
        case ServoRun:
            OCR1A = servo_pos;
            break;
        default:
            break;
    }
    return state;
}


// stepper LED: d2 = left, d3 = middle, d4 = right (ports 2 3 4)
// servo LED: d5 = red (45-90) d6 = blue(-45 to 45) d7= green(-90 to -45)
int TickFct_LED(int state){
    static unsigned char led_step = 0;
    static unsigned char last_y_value = 0;

    switch(state){ // transitions
        case LedStart:
            state = LEDRun;
            break;
        case LEDRun:
            state = LEDRun;
            break;
        default:
            state = LedStart;
            break;
    }
    switch(state){// actions
        case LedStart:
            break;
        case LEDRun:
            if(joystick_y != last_y_value){
                led_step = 0;
                last_y_value = joystick_y;
            }

            // clear bits
            PORTD &= 0b11100011;  // clear D2,D3,D4
            PORTD &= 0b00011111; 
            PORTB &= ~(1 << 0);  // clear blue LED on PB0

            // stepper motor LED
            if(joystick_y == 1){ // left to right turn on
                led_step++;
                if (led_step > 3){
                    led_step = 1; // reset back to start to loop the blinking motion
                }

                if(led_step == 1){
                    PORTD = (PORTD & 0b11100011) | 0b00000100;
                }
                else if(led_step == 2){
                    PORTD = (PORTD & 0b11100011) | 0b00001100;
                }
                else if(led_step == 3){
                    PORTD = (PORTD & 0b11100011) | 0b00011100;
                }
            }
            else if(joystick_y == 2){ // right to left turn on
                led_step++;
                if (led_step > 3){
                    led_step = 1; // reset back to start to loop the blinking motion
                }

                if(led_step == 1){
                    PORTD = (PORTD & 0b11100011) | 0b00010000;
                }
                else if(led_step == 2){
                    PORTD = (PORTD & 0b11100011) | 0b00011000;
                }
                else if(led_step == 3){
                    PORTD = (PORTD & 0b11100011) | 0b00011100;
                }
            }
            else{ // idle, pulse from middle on left right on all off, middle on 
                led_step++;
                if(led_step > 3){
                    led_step = 1;
                }

                if(led_step == 1){
                    PORTD = (PORTD & 0b11100011) | 0b00001000; // middle on
                }
                else if(led_step == 2){
                    PORTD = (PORTD & 0b11100011) | 0b00010100; // left right on
                }
                else if(led_step == 3){
                    PORTD = (PORTD & 0b11100011); // all off
                }
            }

            // servo LED

            if(servo_pos >= 3999){
                PORTD |= (1 << 5); // red led
            }
            else if(servo_pos >= 1999){
                PORTB |= (1 << 0);  // blue led
            }
            else{
                PORTD |= (1 << 7); // green led
            }
            break;
        default:
            break;
    }
    return state;
}

int TickFct_Button(int state){
    switch(state){ // transition
        case ButtonStart:
            state = ButtonRead;
            break;
        case ButtonRead:
            state = ButtonRead;
            break;
        default:
            state = ButtonStart;
            break;
    }
    switch(state){ // action
        case ButtonStart:
            break;
        case ButtonRead:
            if(((PINC >> 3) & 0x01) && stepper_speed > 5){ // left button
                stepper_speed -= 5;
                buzzer_state = 1;
            }
            if(((PINC >> 4) & 0x01) && stepper_speed < 30){ // right button
                stepper_speed += 5;
                buzzer_state = 2;
            }
            break;
        default:
            break;
    }

    return state;
}

int TickFct_Buzzer(int state){
    static unsigned char note = 0; // tone we are playing
    static unsigned char note_count = 0; // how many notes play

    switch(state){ // transitions
        case BuzzerStart:
            state = BuzzerIdle;
            break;
        case BuzzerIdle:
            if(buzzer_state != 0){
                state = BuzzerPlay;
            }
            else{
                state = BuzzerIdle;
            }
            break;
        case BuzzerPlay:
            if(note_count == 0 && buzzer_state == 0){
                state = BuzzerIdle;
            }
            else{
                state = BuzzerPlay;
            }
            break;
        default:
            state = BuzzerStart;
            break;
    }
    switch(state){ // actions
        case BuzzerStart:
            break;
        case BuzzerIdle:
            OCR0A = 255;
            note = 0;
            note_count = 0;
            break;
            break;
        case BuzzerPlay:
            if(buzzer_state == 1){
                if(note == 0){
                    TCCR0B = (TCCR0B & 0xF8) | 0x02; 
                    OCR0A = 128;
                    note = 1;
                    note_count = 1;
                }
                else if(note == 1){
                    TCCR0B = (TCCR0B & 0xF8) | 0x03; 
                    OCR0A = 128;
                    note = 2;
                    note_count = 2;
                }
                else{
                    OCR0A = 255;   // off
                    note = 0;
                    note_count = 0;
                    buzzer_state = 0;  // done
                }
            }
            else if(buzzer_state == 2){
                if(note == 0){
                    TCCR0B = (TCCR0B & 0xF8) | 0x04;
                    OCR0A = 128;
                    note = 1;
                    note_count = 1;
                }
                else if(note == 1){
                    TCCR0B = (TCCR0B & 0xF8) | 0x05;
                    OCR0A = 128;
                    note = 2;
                    note_count = 2;
                }
                else{
                    OCR0A = 255;
                    note = 0;
                    note_count = 0;
                    buzzer_state = 0;
                }
            }
            else if(buzzer_state == 3){
                if(note == 0){
                    TCCR0B = (TCCR0B & 0xF8) | 0x02;
                    OCR0A = 128;
                    note = 1;
                }
                else if(note == 1){
                    TCCR0B = (TCCR0B & 0xF8) | 0x03;
                    OCR0A = 128;
                    note = 2;
                }
                else if(note == 2){
                    TCCR0B = (TCCR0B & 0xF8) | 0x04;
                    OCR0A = 128;
                    note = 3;
                }
                else{
                    OCR0A = 255;   // off, wait for next 5 second trigger
                    note = 0;
                    buzzer_state = 0;
                    idle_timer = 50; 
                }
            }
            break;
        default:
            break;
    }
    return state;
}

int main(void) {
    //TODO: initialize all your inputs and ouputs
    DDRC  = 0x00;           // A0, A1, A2 all inputs
    PORTC = 0b00011000;     // pull-up on PC2 (SW button) A0 is Vrx, A1 is Vry, A2 is the joystick button
    
    DDRB  = 0b00111111;   // Pb1(D9) = servo, PB2-PB5 = stepper
    PORTB = 0x00;

    DDRD  = 0b11111100;     // PD2-PD7 outputs LEDS
    PORTD = 0x00;

    ADC_init();

    //TODO: Initialize the buzzer timer/pwm(timer0)
    TCCR1A |= (1 << WGM11) | (1 << COM1A1); //COM1A1 sets it to channel A
    TCCR1B |= (1 << WGM12) | (1 << WGM13) | (1 << CS11); //CS11 sets the prescaler to be 8
    //WGM11, WGM12, WGM13 set timer to fast pwm mode

    ICR1 = 39999; //20ms pwm period

    OCR1A = 2999;

    //TODO: Initialize the servo timer/pwm(timer1)
    OCR0A = 255; //sets duty cycle to 50% since TOP is always 256

    TCCR0A |= (1 << COM0A1);// use Channel A
    TCCR0A |= (1 << WGM01) | (1 << WGM00);// set fast PWM Mode
    TCCR0B = (TCCR0B & 0xF8) | 0x02; //set prescaler to 8
    // TCCR0B = (TCCR0B & 0xF8) | 0x03;//set prescaler to 64
    // TCCR0B = (TCCR0B & 0xF8) | 0x04;//set prescaler to 256
    // TCCR0B = (TCCR0B & 0xF8) | 0x05;//set prescaler to 1024


    tasks[0].period      = JOYSTICK_PERIOD;
    tasks[0].state       = JoystickStart;
    tasks[0].elapsedTime = JOYSTICK_PERIOD;
    tasks[0].TickFct     = &TickFct_Joystick;

    tasks[1].period      = STEPPER_PERIOD;
    tasks[1].state       = StepperStart;
    tasks[1].elapsedTime = STEPPER_PERIOD;
    tasks[1].TickFct     = &TickFct_Stepper;

    tasks[2].period      = SERVO_PERIOD;
    tasks[2].state       = ServoStart;
    tasks[2].elapsedTime = SERVO_PERIOD;
    tasks[2].TickFct     = &TickFct_Servo;

    tasks[3].period      = LED_PERIOD;
    tasks[3].state       = LedStart;
    tasks[3].elapsedTime = LED_PERIOD;
    tasks[3].TickFct     = &TickFct_LED;

    tasks[4].period      = BUTTON_PERIOD;
    tasks[4].state       = ButtonStart;
    tasks[4].elapsedTime = BUTTON_PERIOD;
    tasks[4].TickFct     = &TickFct_Button;

    tasks[5].period      = BUZZER_PERIOD;
    tasks[5].state       = BuzzerStart;
    tasks[5].elapsedTime = BUZZER_PERIOD;
    tasks[5].TickFct     = &TickFct_Buzzer;


    TimerSet(GCD_PERIOD);
    TimerOn();

    while (1) {}

    return 0;
}