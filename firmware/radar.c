// Sweep an SG90 servo with an HC-SR04 on top and report distance per angle.
// ATmega328P @ 16 MHz. Servo = D6 (PD6), Trig = D10 (PB2), Echo = D9 (PB1).
// Prints "SCAN <angle> <cm>" at 115200; cm = -1 means no echo.
#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>

#define SERVO PD6
#define TRIG PB2
#define ECHO PB1
#define TIMEOUT_TICKS 60000u  // 30 ms at 0.5 us/tick (~5 m)

#define ANGLE_MIN 15   // stay clear of the servo's end stops
#define ANGLE_MAX 165
#define ANGLE_STEP 3
#define SETTLE_FRAMES 8  // 20 ms servo frames after each move, so the arm stops wobbling
#define PINGS 3          // readings per angle; the median is reported
#define PING_GAP_FRAMES 3  // >= 60 ms between pings so old echoes die out
// ~0.33 s per step -> ~17 s per side.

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

// Timer1 at clk/8 = 0.5 us per tick; shared by servo pulse and echo timing (never at once).
static void timer1_start(void) {
    TCCR1B = 0;
    TCNT1 = 0;
    TCCR1B = _BV(CS11);
}

// One servo frame: 600–2400 us pulse for 0–180°, then rest of the ~20 ms frame.
static void servo_frame(uint8_t angle) {
    uint16_t ticks = (600u + (uint16_t)angle * 10u) * 2u;
    timer1_start();
    PORTD |= _BV(SERVO);
    while (TCNT1 < ticks) {}
    PORTD &= ~_BV(SERVO);
    _delay_ms(18);
}

// Echo pulse width in ticks, or 0 on timeout.
static uint16_t echo_ticks(void) {
    PORTB |= _BV(TRIG);
    _delay_us(10);
    PORTB &= ~_BV(TRIG);

    timer1_start();
    while (!(PINB & _BV(ECHO)))
        if (TCNT1 > TIMEOUT_TICKS) return 0;

    TCNT1 = 0;
    while (PINB & _BV(ECHO))
        if (TCNT1 > TIMEOUT_TICKS) return 0;
    return TCNT1;
}

// Median of the valid pings (0 = timeout); 0 if none echoed.
static uint16_t median_ticks(uint8_t angle) {
    uint16_t v[PINGS];
    uint8_t n = 0;
    for (uint8_t i = 0; i < PINGS; i++) {
        uint16_t t = echo_ticks();
        if (t) {
            uint8_t j = n++;
            for (; j > 0 && v[j - 1] > t; j--) v[j] = v[j - 1];  // insertion sort
            v[j] = t;
        }
        for (uint8_t f = 0; f < PING_GAP_FRAMES; f++) servo_frame(angle);  // keep holding
    }
    return n ? v[(n - 1) / 2] : 0;
}

static void step(uint8_t angle) {
    for (uint8_t i = 0; i < SETTLE_FRAMES; i++) servo_frame(angle);
    uint16_t t = median_ticks(angle);
    if (t == 0) {
        printf("SCAN %u -1\n", angle);
    } else {
        uint32_t mm = (uint32_t)t * 10u / 116u;  // cm = us/58, us = ticks/2
        printf("SCAN %u %lu.%lu\n", angle, mm / 10, mm % 10);
    }
}

int main(void) {
    DDRD |= _BV(SERVO);
    DDRB |= _BV(TRIG);
    DDRB &= ~_BV(ECHO);
    uart_init();
    stdout = &uart_out;
    printf("RADAR ready\n");

    for (;;) {
        for (uint8_t a = ANGLE_MIN; a <= ANGLE_MAX; a += ANGLE_STEP) step(a);
        for (uint8_t a = ANGLE_MAX; a >= ANGLE_MIN; a -= ANGLE_STEP) step(a);
    }
}
