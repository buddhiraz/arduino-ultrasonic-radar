// HC-SR04 distance reader for ATmega328P @ 16 MHz (Uno/Nano).
// Trig = D10 (PB2), Echo = D9 (PB1). Prints "DIST <cm>" ~10x/s at 115200; "DIST -1" = no echo.
#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>

#define TRIG PB2
#define ECHO PB1
#define TIMEOUT_TICKS 60000u  // 30 ms at 0.5 us/tick (~5 m)

static void uart_init(void) {
    UCSR0A = _BV(U2X0);
    UBRR0 = 16;  // 115200 baud with U2X
    UCSR0B = _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static int uart_putc(char c, FILE *f) {
    (void)f;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = c;
    return 0;
}

static FILE uart_out = FDEV_SETUP_STREAM(uart_putc, NULL, _FDEV_SETUP_WRITE);

// Echo pulse width in timer ticks (0.5 us each), or 0 on timeout.
static uint16_t echo_ticks(void) {
    PORTB |= _BV(TRIG);
    _delay_us(10);
    PORTB &= ~_BV(TRIG);

    TCCR1B = 0;
    TCNT1 = 0;
    TCCR1B = _BV(CS11);  // clk/8
    while (!(PINB & _BV(ECHO)))
        if (TCNT1 > TIMEOUT_TICKS) return 0;

    TCNT1 = 0;
    while (PINB & _BV(ECHO))
        if (TCNT1 > TIMEOUT_TICKS) return 0;
    return TCNT1;
}

int main(void) {
    DDRB |= _BV(TRIG);
    DDRB &= ~_BV(ECHO);
    uart_init();
    stdout = &uart_out;
    printf("HC-SR04 ready\n");

    for (;;) {
        uint16_t t = echo_ticks();
        if (t == 0) {
            printf("DIST -1\n");
        } else {
            // us = t/2; cm = us/58  ->  mm = t*10/116
            uint32_t mm = (uint32_t)t * 10u / 116u;
            printf("DIST %lu.%lu\n", mm / 10, mm % 10);
        }
        _delay_ms(100);
    }
}
