#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/cpufunc.h>
#include <util/delay.h>

static volatile uint8_t mode_timer  = 0, mode = 0;
static volatile uint8_t debounce_timer = 0;
static volatile uint8_t debounce_timer_enabled = 0;
static volatile uint16_t button_timer = 0;
static volatile uint8_t evt_button_pressed = 0;
static volatile uint8_t evt_button_released = 0;
static volatile uint8_t buttonState = 0; // 0 - not pressed, 1 - pressed

void setDebounceTimer(uint8_t time) {
    debounce_timer = time / 10;
    debounce_timer_enabled = 1;
}

ISR(TIMER0_COMPA_vect) {
    if (debounce_timer_enabled) {
        debounce_timer--;
        if(debounce_timer == 0) {
            debounce_timer_enabled = 0;
            if (!(PIND & (1 << PD2)) && !buttonState) evt_button_pressed = 1;
            else if ((PIND & (1 << PD2)) && buttonState) evt_button_released = 1;
            else EIMSK |= (1 << INT0); // Re-enable INT0 if no state change
        }
    }

    if (buttonState) button_timer++;
    if (mode) mode_timer++;
}

ISR(INT0_vect) {
    setDebounceTimer(50);
    EIMSK &= ~(1 << INT0); // Disable INT0
}

void main(void) {
    sei(); // Enable global interrupts
    EICRA |= (1 << ISC01); // Trigger INT0 on falling edge
    EIMSK |= (1 << INT0); // Enable INT0

    DDRD |= (0 << PD2); // Set PD2 as input
    PORTD |= (1 << PD2); // Enable pull-up resistor on PD2

    DDRB |= (1 << PB5); // Set PB5 as output (LED)
    PORTB = (0 << PB5); // Turn on LED

    TCCR0A = (1 << WGM01); // CTC mode
    TCNT0 = 0;
    OCR0A = 77; // Set compare value for 10ms at 16MHz with prescaler 1024
    TIMSK0 |= (1 << OCIE0A); // Enable Timer0 compare interrupt for OCR0B
    TCCR0B = (1 << CS02) | (1 << CS00); // Prescaler 1024

    while(1) {
        if(evt_button_pressed) {
            evt_button_pressed = 0;
            buttonState = 1;
            EICRA |= (1 << ISC00) | (1 << ISC01); // Set INT0 to trigger on rising edge
            EIMSK |= (1 << INT0); // Re-enable INT0
        }
        if(evt_button_released) {
            evt_button_released = 0;
            buttonState = 0;
            if (button_timer < 47 && !mode) {
                // Short press action
                PORTB ^= (1 << PB5); // Toggle LED
            }
            else if (button_timer >= 47 && button_timer < 300) {
                mode ^= 1;
            }

            button_timer = 0;
            EICRA = (EICRA & ~(1 << ISC00)) | (1 << ISC01); // Set INT0 to trigger on falling edge
            EIMSK |= (1 << INT0); // Re-enable INT0
        }

        if (mode && mode_timer >= 50) {
            mode_timer = 0;
            PORTB ^= (1 << PB5); // Toggle LED in mode
        }
    }
}