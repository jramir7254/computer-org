#ifndef BUZZER_H
#define BUZZER_H

/* ---- Basic buzzer ---- */
void buzzer_init();
void buzzer_set_period(unsigned short cycles); /* 2,000,000 / cycles = Hz; 0 = silent */

extern char buzzer_state;

/* ---- Sound effects and "talking" sounds ---- */

/* One step of a sound: slide from start to end period over some ticks.
   The last two fields are optional: phrases written as {start, end, ticks}
   get 0 for both (a clean tone at full volume), so old phrases still work. */
typedef struct
{
    unsigned short start; /* period at the start of the step (0 = silence) */
    unsigned short end;   /* period at the end (same as start = steady note) */
    unsigned char ticks;  /* how long, in watchdog ticks (~4 ms each); 0 = end of phrase */
    unsigned short noise; /* random bits mixed into every wave: 0 = clean tone,
                             0x01FF = hiss, 0x0FFF = rough rumble */
    unsigned char fade;   /* 1 = get quieter across the step */
} Sound;

void say(const Sound *phrase); /* start playing a phrase (0 = stop) */
void speech_tick();            /* call once per tick from the WDT handler */
char is_talking();             /* 1 while a phrase is playing */

/* Ready-made sounds (defined in buzzer.c) */
extern const Sound hello[];
extern const Sound uh_oh[];
extern const Sound huh[];
extern const Sound gunshot[];
extern const Sound laser[];
extern const Sound round_jingle[];
extern const Sound gunshot_hit[];
extern const Sound click_sound[];
extern const Sound reload_sound[];
extern const Sound hurt_sound[];
extern const Sound game_over_sound[];

#endif // included