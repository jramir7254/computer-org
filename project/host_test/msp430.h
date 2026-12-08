/* Fake <msp430.h> for the PC drawing test (host_test.c). NOT for the real chip.
   The registers the game and lcdutils.c use become plain variables or constants. */
#ifndef HOST_FAKE_MSP430_H
#define HOST_FAKE_MSP430_H
#include <stdint.h>

#define BIT0 0x01
#define BIT1 0x02
#define BIT2 0x04
#define BIT3 0x08
#define BIT4 0x10
#define BIT5 0x20
#define BIT6 0x40
#define BIT7 0x80

/* Ports (variables in host_test.c). P1IN / P2IN are the buttons the test presses. */
extern volatile uint8_t P1IN, P1OUT, P1DIR, P1REN, P1SEL, P1SEL2;
extern volatile uint8_t P2IN, P2OUT, P2DIR, P2REN, P2SEL, P2SEL2;

/* Going to sleep = the test checks the frame just drawn, runs the watchdog
   handler until it wakes the game up again, and picks the next buttons.
   host_wake() = the handler asking to wake main up. */
void host_sleep(void);
void host_wake(void);
#define GIE 0x0008
#define CPUOFF 0x0010
#define LPM0_bits CPUOFF
#define __bis_SR_register(bits) host_sleep()
#define __bic_SR_register_on_exit(bits) host_wake()
#define __interrupt_vec(vector)
#define WDT_VECTOR 0
#define TIMER0_A0_VECTOR 0
#define __delay_cycles(cycles) ((void)0)

/* Timer A (buzzer.c): plain variables; nothing makes a sound on a PC */
extern volatile uint16_t TAR, TACTL, CCR0, CCR1, CCTL0;
#define TACLR 0x0004
#define CCIE 0x0010
#define CCIFG 0x0001

/* USCI_B0 as an SPI master (lcdutils.c): the transmit buffer is always free and
   never busy, and every byte written to UCB0TXBUF goes to the emulated screen. */
extern volatile uint8_t UCB0CTL0, UCB0CTL1, UCB0BR0, UCB0BR1;
#define UCSWRST 0x01
#define UCSYNC 0x01
#define UCMST 0x08
#define UCMSB 0x20
#define UCCKPH 0x80
#define UCSSEL_2 0x80
#define UCB0TXIFG 0x08
#define IFG2 UCB0TXIFG
#define UCBUSY 0x01
#define UCB0STAT 0
volatile uint8_t *host_spi_slot(void);
#define UCB0TXBUF (*host_spi_slot())

#endif
