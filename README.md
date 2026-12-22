# Keitje

A little creature that hatches from a pebble (*keitje* is Dutch for "little
pebble"), for the Pebble Time 2 (emery) and the round Pebble Round 2 (gabbro). For
children from about 4 years old, with enough to discover for grown-ups. Everything
works with pictures: no reading needed.

Keitje never dies and never gets angry. Stay away for a while, and Keitje is a bit
hungry and happy to see you.

![Keitje](store/banner-720x320.png)

## Controls

Tap the egg until it hatches. In the room you can pet Keitje (hearts) and tickle
(tap). A thought bubble shows what Keitje needs; tap it and you are there.

| | Screen | Buttons |
|---|---|---|
| **Eating** | drag a snack to Keitje's mouth | UP/DOWN to choose, SELECT to throw |
| **Singing** | tap the stones in the same order | UP/DOWN to choose, SELECT to sing |
| **Dancing** | tap left or right when the ball falls into the ring | UP = left, DOWN = right, or shake your arm |
| **Skipping rope** | tap | any button, or jump yourself |
| **Bath** | rub off the mud | SELECT scrubs, the others squeak the duck |
| **Moon** | lights out and sleep, or wake up | |
| **Hat** | try on hats | UP/DOWN |
| **Star** | how is Keitje doing? Tap a bar to do something about it | UP/DOWN, SELECT |

BACK always goes to the room, and from there out of the app.

## Gameplay

- **Own taste:** every Keitje has three favourite snacks and two it doesn't like.
  Pepper, lemon and ice cream do something special.
- **Songs:** Jingle Bells, Hot Cross Buns, Au clair de la lune and Mary Had a
  Little Lamb, then an endless round with one more note each time.
- **Dancing adapts:** 80% right and it gets harder, under 40% and it gets easier.
- **Growing:** 12 stars make Keitje bigger. With 45 stars, and at least 20 hours
  old, it becomes what you did most: a dog (eating), rabbit (singing), cat (dancing)
  or bear (sports).
- **Eight hats**, from 4 to 90 stars. The Christmas hat is free in December.
- **Steps:** every 1000 steps today give a star (at most 10 a day). They are only
  read on the watch and go nowhere else.
- **Settings** (hold SELECT in the room): sound, vibration, bedtime and a new egg.
  In English, Dutch, French, German and Spanish.

The game was tried on a Pebble Time 2. The Pebble Round 2 version has only been
tested in the emulator; that watch has no speaker, so it is silent there.

## Building

```sh
pebble build
python3 tools/release.py                   # build/Keitje-release.pbw, for the store
KEITJE_MUTE=1 pebble build                 # for the emulator, which has no speaker
KEITJE_TEST=1 KEITJE_MUTE=1 pebble build   # grown up, all hats; SELECT in the hat room changes the form
KEITJE_PERF=1 pebble build                 # logs the drawing time per frame
KEITJE_TOUCH=1 pebble build                # shows where the watch sees your finger
```

Always build a release without those flags.

Keitje is drawn in code. The rooms, snacks, hats and icons started as AI-generated
images; `tools/gen_art.py` turned those into the pictures in `resources/images`. The
large originals are not in this repository.

More pictures and the store text are in [store/](store/). Dutch version of this
page: [README.nl.md](README.nl.md).

## License

MIT, see [LICENSE](LICENSE).
