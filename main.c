/*****************************************************************************
 * @file main.c
 * @brief Button-controlled LED with debounce, press-time measurement, and auto-toggle mode
 * @version 1.0
 * @date 2025-12-20
 * @author Alexandr Kim
 *
 * @details
 * This firmware implements a simple LED controller for an Arduino Nano (ATmega328P).
 * A single pushbutton connected to PD2 (external interrupt INT0) controls the onboard
 * LED on PB5. Timing and debounce are driven by a Timer0-based system tick (CTC mode).
 *
 * Behavior:
 * - Short press (< 500 ms): immediately toggle the LED (manual toggle).
 * - Long press (>= 500 ms and < 3000 ms): enter or exit auto-toggle mode.
 *   In auto-toggle mode the LED toggles automatically every 500 ms, and manual toggles
 *   are ignored while auto-toggle is active.
 *
 * Implementation notes:
 * - INT0 (PD2) is used to detect button edges. On each detected edge the code starts a
 *   debounce timer and temporarily disables INT0. When debounce expires the button state
 *   is sampled and a `pressed` or `released` event is posted for processing in the main loop.
 * - Timer0 in CTC mode (OCR0A) generates the system tick; handlers use that tick to:
 *   - decrement debounce counters,
 *   - measure how long the button is held (button_timer),
 *   - increment a mode timer used for periodic auto-toggle.
 * - Debounce API: `setDebounceTimer(time_ms)` sets the debounce timeout in milliseconds
 *   (the code divides the requested timeout by 10 internally, so the system tick is
 *   intended to have a 10 ms resolution in the current logic).
 *
 * Hardware:
 * - MCU: ATmega328P (Arduino Nano)
 * - Button: PD2 (INT0) with internal pull-up enabled
 * - LED: PB5 (onboard LED)
 *
 * Timing and constants:
 * - Short press threshold: 500 ms
 * - Long press threshold: 3000 ms
 * - Auto-toggle period: 500 ms
 * - Debounce default used in code: 50 ms (setDebounceTimer(50))
 *
 * Validation note:
 * - The intended debounce and press-duration math assumes the system tick equals 10 ms.
 *   Verify the Timer0 prescaler and OCR0A value produce the expected tick period.
 *   (If the OCR0A or prescaler are changed, update `setDebounceTimer` behavior or the
 *   tick division logic accordingly.)
 *
 * Usage:
 * - Build with AVR toolchain for `atmega328p` and flash to the board.
 * - Press the button to toggle LED or enter auto-toggle mode depending on press duration.
 ****************************************************************************/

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