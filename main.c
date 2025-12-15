#include <avr/io.h>
#include <avr/interrupt.h>

void main(void) {
    DDRD |= (0 << PD2); // Set PD2 as input
    PORTD |= (1 << PD2); // Enable pull-up resistor on PD2

    DDRB |= (1 << PB5); // Set PB5 as output (LED)
    PORTB = (1 << PB5); // Turn on LED

    while(1) if(!(PIND & (1 << PD2))) PORTB ^= (1 << PB5); // Toggle LED if button pressed
}