#include <trig.h>

/* sin of the first quarter circle, x256. The other 3 quarters are mirrors. */
static const int16_t quarter_sin[65] = {
    0,
    6,
    13,
    19,
    25,
    31,
    38,
    44,
    50,
    56,
    62,
    68,
    74,
    80,
    86,
    92,
    98,
    104,
    109,
    115,
    121,
    126,
    132,
    137,
    142,
    147,
    152,
    157,
    162,
    167,
    172,
    177,
    181,
    185,
    190,
    194,
    198,
    202,
    206,
    209,
    213,
    216,
    220,
    223,
    226,
    229,
    231,
    234,
    237,
    239,
    241,
    243,
    245,
    247,
    248,
    250,
    251,
    252,
    253,
    254,
    255,
    255,
    256,
    256,
    256,
};

int16_t sin_8(uint8_t a)
{
    uint8_t q = a & 63; /* position within the quarter */
    if (a & 64)
        q = 64 - q; /* 2nd and 4th quarters run backwards */
    int16_t v = quarter_sin[q];
    return (a & 128) ? -v : v; /* bottom half of the circle is negative */
}

int16_t cos_8(uint8_t a) { return sin_8(a + 64); } /* cos = sin shifted 90 degrees */
