#include <msp430.h>
#include "clocksTimer.h"
#include "buzzer.h"

char buzzer_state = 0;

/* ---------------- Basic buzzer ---------------- */

void buzzer_init()
{
    /* Send Timer A output TA0.1 to P2.6 (datasheet table 21):
       P2SEL2.6, P2SEL2.7 and P2SEL.7 must be 0, P2SEL.6 must be 1 */
    timerAUpmode();
    P2SEL2 &= ~(BIT6 | BIT7);
    P2SEL &= ~BIT7;
    P2SEL |= BIT6;
    P2DIR |= BIT6; /* P2.6 output (|= so other Port 2 pins are left alone) */
}

/* Set one wave: `cycles` long, switching at cycles >> shift.
   shift 1 = even square wave (loudest); 2, 3, 4 = more lopsided (quieter). */
static void set_wave(unsigned short cycles, unsigned char shift)
{
    if (cycles && TAR >= cycles)
        TACTL |= TACLR; /* already past the new end? restart the count, or the timer
                           would run all the way to 65535 first (a ~33 ms gap) */
    CCR0 = cycles;
    CCR1 = cycles >> shift;
}

void buzzer_set_period(unsigned short cycles) /* buzzer clock = 2 MHz */
{
    CCTL0 &= ~CCIE; /* plain tone: noise off */
    set_wave(cycles, 1);
}

/* ---------------- Noise ---------------- */
/* A gunshot is noise, not a note. To make noise with a buzzer, give every
   single wave a random length. Timer A interrupts at the end of each wave
   and picks the next length: the base period with random low bits. */

static volatile unsigned short noise_base; /* period to scramble */
static volatile unsigned short noise_mask; /* which bits get scrambled */
static volatile unsigned char noise_shift = 1;
static unsigned short lfsr = 0xACE1; /* any nonzero seed */

void __interrupt_vec(TIMER0_A0_VECTOR) noise_isr() /* runs when TAR reaches CCR0 */
{
    lfsr = (lfsr >> 1) ^ (-(lfsr & 1) & 0xB400); /* next random number (Galois LFSR) */
    unsigned short p = noise_base ^ (lfsr & noise_mask);
    if (p < 100)
        p = 100; /* 0 would stop the timer; tiny periods are too high to hear */
    set_wave(p, noise_shift);
}

/* ---------------- Sounds ---------------- */
/* Bigger period = lower pitch.  2,000,000 / period = Hz.  Keep periods <= 65535.
   One tick is ~4.1 ms (244 ticks per second). */

const Sound hello[] = {
    {4000, 3600, 25}, /* "heh": short, slight rise (500 -> 555 Hz) */
    {0, 0, 4},        /* gap */
    {3300, 4400, 55}, /* "lo": falls (600 -> 450 Hz) */
    {0, 0, 0},        /* end */
};

const Sound uh_oh[] = {
    {3333, 3333, 35}, /* "uh": steady ~600 Hz */
    {0, 0, 8},        /* gap */
    {4000, 5000, 60}, /* "oh": slides down 500 -> 400 Hz */
    {0, 0, 0},
};

const Sound huh[] = {
    {5000, 3000, 50}, /* rises 400 -> 667 Hz, like a question */
    {0, 0, 0},
};

const Sound gunshot[] = {
    /* start   end    ticks  noise   fade */
    {800, 800, 2, 0x01FF, 0},     /* CRACK: ~8 ms of bright hiss (2-4 kHz)       */
    {1500, 6000, 12, 0x07FF, 0},  /* BANG: noisy drop, ~1.3 kHz -> ~330 Hz, 50 ms */
    {6000, 16000, 28, 0x0FFF, 1}, /* tail: low rumble that fades, ~115 ms        */
    {0, 0, 0},
};

const Sound round_jingle[] = {
    /* between rounds: a rising minor arpeggio, last note fades */
    /* start   end   ticks  noise  fade */
    {4545, 4545, 30}, /* A4 */
    {0, 0, 6},
    {3822, 3822, 30}, /* C5 */
    {0, 0, 6},
    {3034, 3034, 30}, /* E5 */
    {0, 0, 6},
    {2273, 2273, 90, 0, 1}, /* A5, held and fading */
    {0, 0, 0},
};

const Sound gunshot_hit[] = {
    /* the gunshot, then a dull thud: you hit something */
    /* start   end    ticks  noise   fade */
    {800, 800, 2, 0x01FF, 0},      /* crack */
    {1500, 6000, 12, 0x07FF, 0},   /* bang  */
    {6000, 12000, 14, 0x0FFF, 1},  /* shorter tail */
    {14000, 20000, 10, 0x0FFF, 1}, /* thud: low, fading */
    {0, 0, 0},
};

const Sound click_sound[] = {
    /* empty gun: dry click */
    {500, 500, 1, 0x00FF, 0},
    {0, 0, 0},
};

const Sound reload_sound[] = {
    /* "cha-chunk" */
    {2800, 3200, 6, 0x01FF, 0},
    {0, 0, 8},
    {4000, 5000, 8, 0x03FF, 0},
    {0, 0, 0},
};

const Sound hurt_sound[] = {
    /* you got bitten: a low growl */
    {9000, 13000, 30, 0x07FF, 1},
    {0, 0, 0},
};

const Sound game_over_sound[] = {
    /* the round music, falling instead of rising */
    {2273, 2273, 30}, /* A5 */
    {0, 0, 6},
    {3034, 3034, 30}, /* E5 */
    {0, 0, 6},
    {3822, 3822, 30}, /* C5 */
    {0, 0, 6},
    {4545, 4545, 120, 0, 1}, /* A4, long and fading */
    {0, 0, 0},
};

const Sound laser[] = {
    /* clean tone, no noise: a sci-fi "pew" for comparison */
    {700, 5000, 30}, /* fast drop ~2.9 kHz -> 400 Hz */
    {0, 0, 0},
};

/* ---------------- Phrase player ---------------- */

static const Sound *phrase = 0; /* what's playing (0 = nothing) */
static unsigned char step = 0;  /* which step of the phrase */
static unsigned char t = 0;     /* ticks into the current step */

void say(const Sound *p)
{
    phrase = p;
    step = 0;
    t = 0;
    if (!p)
        buzzer_set_period(0); /* say(0) stops the sound */
}

char is_talking()
{
    return phrase != 0;
}

void speech_tick()
{
    if (!phrase)
        return;

    const Sound *s = &phrase[step];
    if (s->ticks == 0)
    { /* reached the end marker */
        buzzer_set_period(0);
        phrase = 0;
        return;
    }

    /* slide from start to end across the step */
    long p = s->start + ((long)s->end - (long)s->start) * t / s->ticks;

    unsigned char shift = 1; /* full volume */
    if (s->fade)
        shift = 1 + (t * 4) / s->ticks; /* 1 -> 4 across the step: quieter and quieter */

    if (s->noise && p)
    { /* noise: the Timer A interrupt picks each wave */
        noise_base = (unsigned short)p;
        noise_mask = s->noise;
        noise_shift = shift;
        if (!(CCTL0 & CCIE))
        { /* noise just starting */
            set_wave((unsigned short)p, shift);
            CCTL0 &= ~CCIFG; /* forget any old "reached CCR0" flag... */
            CCTL0 |= CCIE;   /* ...then turn on the per-wave interrupt */
        }
    }
    else
    { /* clean tone */
        CCTL0 &= ~CCIE;
        set_wave((unsigned short)p, shift);
    }

    if (++t >= s->ticks)
    { /* step done: move to the next one */
        t = 0;
        step++;
    }
}
