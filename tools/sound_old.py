"""The sounds that were replaced after 1.2.6, as they were. To hear one in the game again, put its name into OLD in sound.py and run
sound.py fx; sound.py old writes all of them to build/audio/old for listening."""
import numpy as np

from sound import *  # noqa: F403  (the instruments)

LOUD = {'count': -8, 'go': -4, 'no': -6, 'dive': -4, 'toss': -10, 'toy': -3}


def sfx_count(i):
    return hall(.5 * beep(hz('D5'), .10), .15)[:int(.7 * SR)]


def sfx_go(i):
    return hall(mix((0, .5, beep(hz('A5'), .38)), (0, .5, soft(thump(200, 60, .25), 2)), (.05, .3, clap(1250, 5))), .17)[:int(1.2 * SR)]


def sfx_no(i):                                            # a kickboard, twice, with the flat of the hand
    return mix((0, .8, soft(thump(150, 96, .13, .03, .035), 1.6)), (0, .9, struck(.1, 390, FOAM, 1360, .018, .4)), (.115, .7, soft(thump(138, 86, .18, .03, .05), 1.6)), (.115, .9, struck(.12, 350, FOAM, 1361, .022, .4)))


def sfx_dive(i):                                          # air rushing past, and sand coming after
    t = T(1.5)
    x = noise(1.5, 130, 250, 5000) * np.sin(np.pi * np.clip(t / 1.5, 0, 1)) ** 2 * drift(1.5, 1390, 9, .5)
    return mix((0, .55, x), (.45, .8, grit(1.6, 131, 34000, 700, 8000, np.sin(np.pi * T(1.6) / 1.6) ** 1.5) * drift(1.6, 1391, 6, .5)), (.35, .5, thump(120, 40, .7, .1, .22)))


def sfx_toss(i):                                          # something flies past, turning
    s = .42
    t = T(s)
    return shut(noise(s, 360, 350, 2600) * (.55 + .45 * np.sin(2 * np.pi * 15 * t)), s, .09, .10) + .25 * glide(s, 240, 420, .12) * np.sin(np.pi * t / s) ** 2


def sfx_toy(i):                                           # a dive toy comes up, in a rush of its own air
    return hall(mix((0, .5, bubbles(.32, 1480, 120, 260, 1200, lambda u: u ** .7)), (.26, .7, bubble(300, .14, 1.2)), (.28, .3, noise(.09, 1481, 900, 6000) * env(.09, .003, .02)), (.33, .5, harmonic(hz('A5'), .9, 1482)), (.42, .5, harmonic(hz('D6'), 1.1, 1484)), (.36, .22, bubbles(.5, 1486, 60, 900, 3000, lambda u: 1 - u))), .2)[:int(1.5 * SR)]
