/* Three-slot parking slot monitor. MPLAB XC8, PIC16F877, 4 MHz XT.
 * HC-SR04 TRIG: RA0/RA1/RA2, ECHO: RC1/RC2/RC3 (slot order).
 * LEDs: RB0/RB1, RB2/RB3, RB4/RB5 (green/red). Buzzer driver: RC0.
 * LCD: RS=RA3, E=RA5, R/W=GND, D0..D7=RD0..RD7.
 * Bluetooth UART: RC6=TX, RC7=RX, 9600 8N1. Send '?' for a report.
 */
#include <xc.h>
#include <stdint.h>

#define _XTAL_FREQ 4000000UL
#pragma config FOSC = XT, WDTE = OFF, PWRTE = ON, BOREN = ON
#pragma config LVP = OFF, CPD = OFF, WRT = ON, CP = OFF

#define SLOT_COUNT 3
#define MIN_US     116u
#define PARK_US    1160u
#define CLEAR_US   1450u
#define MAX_US     23200u

static char slots[SLOT_COUNT] = {'?', '?', '?'};
static uint8_t free_count, occupied_count, unknown_count;
static volatile uint8_t scan_ticks, echo_ticks, query_pending;

void __interrupt() parking_isr(void)
{
    if (PIR1bits.TMR2IF) {
        PIR1bits.TMR2IF = 0;
        if (scan_ticks) --scan_ticks;
        if (echo_ticks) --echo_ticks;
    }

    while (PIR1bits.RCIF) {
        if (RCSTAbits.OERR) {
            RCSTAbits.CREN = 0;
            RCSTAbits.CREN = 1;
            break;
        }
        /* FERR describes the byte at the head of the receive FIFO. */
        uint8_t framing_error = RCSTAbits.FERR;
        uint8_t received = RCREG;
        if (!framing_error && received == '?') query_pending = 1;
    }
}

/* Write whole port values because PORTA also drives the trigger lines. */
static void lcd_write(uint8_t value, uint8_t rs)
{
    PORTA = rs;
    PORTD = value;
    __delay_us(1);
    PORTA = rs | 0x20;
    __delay_us(1);
    PORTA = rs;
    __delay_us(60);
}

static void lcd_text(const char *s)
{
    while (*s) lcd_write(*s++, 0x08);
}

static void lcd_init(void)
{
    __delay_ms(30);
    lcd_write(0x30, 0);
    __delay_ms(5);
    lcd_write(0x30, 0);
    __delay_ms(1);
    lcd_write(0x30, 0);
    lcd_write(0x38, 0);  /* 8-bit interface, two lines */
    lcd_write(0x08, 0);
    lcd_write(0x01, 0);
    __delay_ms(3);
    lcd_write(0x06, 0);
    lcd_write(0x0C, 0);
}

static void uart_char(char c)
{
    while (!PIR1bits.TXIF) { }
    TXREG = c;
}

static void uart_text(const char *s)
{
    while (*s) uart_char(*s++);
}

static void send_status(void)
{
    uint8_t i;
    uart_text("T=3 F=");
    uart_char('0' + free_count);
    uart_text(" O=");
    uart_char('0' + occupied_count);
    uart_text(" U=");
    uart_char('0' + unknown_count);
    uart_text(" S=");
    for (i = 0; i < SLOT_COUNT; ++i) uart_char(slots[i]);
    if (occupied_count == SLOT_COUNT) uart_text(" PARKING FULL");
    uart_text("\r\n");
}

static void refresh(void)
{
    uint8_t i, green = 1, leds = 0;
    free_count = occupied_count = unknown_count = 0;
    for (i = 0; i < SLOT_COUNT; ++i) {
        if (slots[i] == 'F') {
            ++free_count;
            leds |= green;
        } else if (slots[i] == 'O') {
            ++occupied_count;
            leds |= (uint8_t)(green << 1);
        } else {
            ++unknown_count;
        }
        green <<= 2;
    }
    PORTB = leds;
    PORTC = (occupied_count == SLOT_COUNT) ? 1 : 0;
    lcd_write(0x80, 0);
    if (occupied_count == SLOT_COUNT) lcd_text("Parking Full T:3");
    else lcd_text("Total spaces: 3 ");
    lcd_write(0xC0, 0);
    lcd_text("Free:");
    lcd_write('0' + free_count, 0x08);
    lcd_text(" Occ:");
    lcd_write('0' + occupied_count, 0x08);
    lcd_text(" U:");
    lcd_write('0' + unknown_count, 0x08);
    send_status();
}

/* Timer1 runs at Fosc/4 = 1 MHz, so each count is one microsecond. */
static char classify_echo(uint16_t width, char previous)
{
    if (width < MIN_US || width > MAX_US) return '?';
    if (width <= PARK_US) return 'O';    /* 20 cm or closer */
    if (width >= CLEAR_US) return 'F';   /* 25 cm or farther */
    return previous;
}

static char measure_slot(uint8_t i)
{
    uint8_t trigger = (uint8_t)(1u << i);
    uint8_t echo = (uint8_t)(trigger << 1);
    uint16_t width;

    if (PORTC & echo) return '?';       /* Stuck high before triggering */
    T1CON = 0;
    TMR1H = 0;
    TMR1L = 0;
    echo_ticks = 8;                     /* Shared deadline for both edges */
    PORTA = trigger;
    __delay_us(12);
    PORTA = 0;
    while (!(PORTC & echo)) {
        if (!echo_ticks) return '?';
    }
    T1CONbits.TMR1ON = 1;
    while (PORTC & echo) {
        if (!echo_ticks) break;
    }
    T1CONbits.TMR1ON = 0;
    if (!echo_ticks) return '?';
    width = ((uint16_t)TMR1H << 8) | TMR1L;
    return classify_echo(width, slots[i]);
}

static void setup(void)
{
    INTCON = 0;
    PORTA = 0;
    PORTB = 0;
    PORTC = 0;
    PORTD = 0;
    ADCON1 = 0x06;              /* Digital PORTA and PORTE */
    TRISA = 0x10;
    TRISB = 0xC0;
    TRISC = 0xFE;               /* RC0 output; USART controls RC6/RC7 */
    TRISD = 0;
    TRISE = 0x07;               /* Parallel slave port disabled */

    T1CON = 0;
    PR2 = 249;
    TMR2 = 0;
    PIR1bits.TMR2IF = 0;
    T2CON = 0x06;               /* Timer2: prescale 16, 4 ms per IRQ */
    SPBRG = 25;
    TXSTA = 0x24;               /* Asynchronous TX, high baud rate */
    RCSTA = 0x90;               /* Enable serial port and receiver */
    PIE1 = 0x22;                /* Timer2 and UART RX interrupts */
    lcd_init();
    INTCONbits.PEIE = 1;
    INTCONbits.GIE = 1;
}

void main(void)
{
    uint8_t i = 0;
    setup();
    refresh();
    for (;;) {
        if (!scan_ticks) {
            char state;
            scan_ticks = 20;    /* Trigger one sensor every ~80 ms */
            state = measure_slot(i);
            if (state != slots[i]) {
                slots[i] = state;
                refresh();
            }
            if (++i == SLOT_COUNT) i = 0;
        }
        if (query_pending) {
            /* One-byte flag; new requests during transmission stay pending. */
            query_pending = 0;
            send_status();
        }
    }
}
