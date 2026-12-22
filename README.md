# Pancake Flip

Bake pancakes with a red panda, on the Pebble Time 2 (emery) and the round
Pebble Round 2 (gabbro). For children from about 4 years old, and for grown-up
chefs too. Pour, bake, flip with your wrist, decorate and serve. Everything is
shown in pictures: no reading needed.

![Pancake Flip](store/banner-720x320.png)

## Controls

| | Buttons | Wrist | Screen |
|---|---|---|---|
| **Pour** | hold SELECT, let go when it's enough | | hold |
| **Flip** | UP (hold longer = higher) | a short flick up, harder = higher | swipe up |
| **Catch** | happens by itself | tilt to slide the pan | |
| **Onto the plate** | SELECT | | tap the plate on the right |
| **Other pan** | DOWN | | tap the pan |
| **Decorate** | UP/DOWN to choose, SELECT to place | tilt moves the spot | tap on the right to choose, tap the pancake to place |
| **Syrup** | hold SELECT | tilt to make it run | hold |
| **Done** | choose the bell, SELECT | | |

BACK pauses; BACK again goes to the title screen. With one empty pan, DOWN
switches to another kind of pan (once you have unlocked one).

## Gameplay

- **JUST BAKE**: nothing can go wrong. The pancake never burns and there is no
  clock. The little pan in the row bakes another one on top.
- **ORDERS**: a guest shows in a bubble how brown, how many flips, how many
  pancakes and which toppings. The green bar is their patience; when it runs out
  they leave and you lose one of three hearts. You get one back after every day.
  From day 5 on there are two pans on the stove.
- The star on the bar at the bottom is the colour you want. Bubbles, steam and a
  glow around the pancake show that it's time to flip.
- Perfect orders in a row count up to five times the points. Stars unlock new
  guests, toppings and pans, up to the golden pan at 100 stars.
- **Options:** sound, vibration, WRIST (OFF, EASY, NORMAL, HARD) and the pan. If
  the watch misses your flicks, choose EASY; if it flips by itself, HARD or OFF.

The game was tried on a Pebble Time 2. The Pebble Round 2 version has only been
tested in the emulator; that watch has no speaker, so it is silent there.

## Building

```sh
pebble build
python3 tools/release.py               # build/PancakeFlip-release.pbw, for the store
GAME_MUTE=1 pebble build               # for the emulator, which has no speaker
GAME_TEST=1 GAME_MUTE=1 pebble build   # plays by itself (5 = from day 5, 100 = Just Bake)
GAME_PERF=1 pebble build               # logs the drawing time per frame
tools/test/run.sh                      # tests the wrist flick and the rules on the computer
python3 tools/gen_art.py               # makes all pictures again
```

Always build a release without those flags.

- `src/c/flip.c`: recognises the wrist flick; the thresholds are at the top
- `src/c/rules.c`: baking, orders, points, stars and syrup, without any watch code
- `src/c/stove.c`, `plate.c`: the stove, and the table with the guest
- `src/c/cake.c`, `chef.c`: what pancakes, chef and guests look like

More pictures and the store text are in [store/](store/). Dutch version of this
page: [README.nl.md](README.nl.md).

## License

MIT, see [LICENSE](LICENSE).
