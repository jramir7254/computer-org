#include <msp430.h>
#include "clocksTimer.h"

/* Clock speeds after configureClocks():
 *   MCLK  (CPU)                 = DCO     = 16 MHz
 *   SMCLK (LCD SPI, Timer A, WDT) = DCO / 2 =  8 MHz
 * The LCD's SPI runs at SMCLK / 1, so SMCLK sets how fast the screen draws. */
void configureClocks()
{
    WDTCTL = WDTPW + WDTHOLD; // Disable Watchdog Timer
    BCSCTL1 = CALBC1_16MHZ;   // Set DCO to 16 Mhz
    DCOCTL = CALDCO_16MHZ;

    BCSCTL2 = DIVS_1; // MCLK = DCO / 1, SMCLK = DCO / 2 = 8 MHz (both from DCO)
}

// enable watchdog timer periodic interrupt
// period = 32768 SMCLK cycles: 8 MHz / 32768 = ~244 ticks per second
void enableWDTInterrupts()
{
    WDTCTL = WDTPW |    // passwd req'd.  Otherwise device resets
             WDTTMSEL | // watchdog interval mode
             WDTCNTCL | // clear watchdog count
             0;         // WDTIS bits = 00: divide SMCLK by 32768
    IE1 |= WDTIE;       // Enable watchdog interval timer interrupt
}

void timerAUpmode()
{
    TA0CCR0 = 0;
    TA0CCR1 = 0;
    TA0CCTL1 = OUTMOD_3; /* Toggle p1.6 when timer=count1 */

    // Timer A control:
    //  Timer clock source 2: system clock (SMCLK = 8 MHz)
    //  Mode Control 1: continuously 0...CCR0
    TACTL = TASSEL_2 + MC_1;
}
