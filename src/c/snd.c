#include "snd.h"

// Pitches stay at A4 (69) and up: a watch speaker barely moves air below
// about 400 Hz. GAME_MUTE=1 pebble build never touches the speaker, for the
// emulator, which has none.

uint8_t g_volume = 2;
bool g_vibes = true;

// speaker_play_tracks() can play several voices at once: see Keitje/src/c/snd.c.

#define SI SpeakerWaveformSine
#define SQ SpeakerWaveformSquare
#define TR SpeakerWaveformTriangle
#define SW SpeakerWaveformSawtooth
#define A(name, ...) static const SpeakerNote name[] = {__VA_ARGS__}

// {midi note, waveform, ms, velocity 0-127 (0 = rest), 0}
A(MENU, {84, SQ, 30, 60, 0});
A(TICK, {91, TR, 22, 70, 0});
A(POUR, {79, SI, 60, 60, 0}, {77, SI, 60, 60, 0}, {80, SI, 60, 60, 0}, {76, SI, 70, 60, 0}, {79, SI, 60, 55, 0}, {75, SI, 80, 55, 0}, {78, SI, 70, 50, 0}, {74, SI, 90, 45, 0});
A(PLOP, {81, TR, 25, 80, 0}, {86, TR, 35, 80, 0});
A(SPLAT, {76, SW, 30, 90, 0}, {71, SW, 40, 90, 0}, {69, SW, 60, 70, 0}, {0, SI, 60, 0, 0}, {79, TR, 60, 70, 0}, {74, TR, 120, 60, 0});
A(FLIP1, {76, TR, 28, 80, 0}, {79, TR, 28, 80, 0}, {82, TR, 28, 80, 0}, {85, TR, 28, 75, 0}, {88, TR, 40, 65, 0});
A(FLIP2, {76, TR, 28, 85, 0}, {80, TR, 28, 85, 0}, {84, TR, 28, 85, 0}, {88, TR, 28, 80, 0}, {92, TR, 50, 75, 0}, {90, SI, 60, 50, 0}, {93, SI, 60, 45, 0}, {90, SI, 60, 40, 0}, {93, SI, 60, 35, 0});
A(FLIP3, {76, SQ, 26, 80, 0}, {80, SQ, 26, 80, 0}, {84, SQ, 26, 80, 0}, {88, SQ, 26, 80, 0}, {92, SQ, 26, 75, 0}, {96, SQ, 60, 75, 0}, {93, SI, 60, 55, 0}, {97, SI, 60, 55, 0}, {93, SI, 60, 50, 0}, {97, SI, 60, 50, 0}, {93, SI, 60, 45, 0}, {97, SI, 60, 40, 0}, {93, SI, 60, 35, 0});
A(LAND, {74, SQ, 18, 90, 0}, {69, SW, 36, 95, 0}, {72, TR, 40, 60, 0});
A(GOLD, {84, SQ, 60, 75, 0}, {88, SQ, 60, 75, 0}, {91, SQ, 60, 80, 0}, {96, SQ, 160, 80, 0});
A(READY, {91, SI, 70, 95, 0}, {96, SI, 180, 95, 0}, {96, SI, 100, 35, 0});
A(WRONG, {74, TR, 80, 70, 0}, {70, TR, 130, 70, 0});
A(BURN, {88, SQ, 70, 60, 0}, {0, SI, 50, 0, 0}, {88, SQ, 70, 60, 0});
A(SLIDE, {84, TR, 35, 80, 0}, {88, TR, 35, 80, 0}, {91, TR, 35, 75, 0}, {95, TR, 60, 70, 0});
A(BELL, {100, SI, 90, 100, 0}, {100, SI, 200, 60, 0}, {100, SI, 200, 25, 0});
A(SYRUP, {78, SI, 70, 60, 0}, {81, SI, 60, 60, 0}, {77, SI, 80, 60, 0}, {80, SI, 60, 50, 0});
A(SPRINKLE, {100, SI, 18, 60, 0}, {0, SI, 14, 0, 0}, {96, SI, 18, 60, 0}, {0, SI, 14, 0, 0}, {103, SI, 18, 60, 0}, {0, SI, 14, 0, 0}, {98, SI, 18, 50, 0}, {0, SI, 14, 0, 0}, {101, SI, 18, 40, 0});
A(CHOMP, {74, SW, 18, 95, 0}, {70, SQ, 16, 80, 0}, {0, SI, 30, 0, 0}, {72, SW, 18, 70, 0}, {69, SQ, 14, 60, 0});
A(YUM, {76, TR, 90, 90, 0}, {79, TR, 90, 90, 0}, {84, TR, 190, 100, 0}, {84, TR, 90, 40, 0});
A(FANFARE, {79, SQ, 80, 80, 0}, {84, SQ, 80, 80, 0}, {88, SQ, 80, 80, 0}, {91, SQ, 150, 85, 0}, {88, SQ, 80, 80, 0}, {91, SQ, 300, 90, 0}, {91, SQ, 120, 30, 0});
A(STAR, {88, SQ, 45, 75, 0}, {95, SQ, 110, 75, 0});
A(HELLO, {81, TR, 60, 85, 0}, {88, TR, 80, 85, 0}, {0, SI, 40, 0, 0}, {86, TR, 60, 80, 0}, {91, TR, 110, 80, 0});
A(SAD, {81, TR, 160, 80, 0}, {79, TR, 160, 75, 0}, {76, TR, 160, 70, 0}, {72, TR, 360, 65, 0});
A(UNLOCK, {76, SQ, 70, 75, 0}, {83, SQ, 70, 75, 0}, {79, SQ, 70, 75, 0}, {86, SQ, 70, 80, 0}, {83, SQ, 70, 80, 0}, {91, SQ, 90, 85, 0}, {95, SQ, 90, 85, 0}, {100, SQ, 360, 85, 0});
A(TITLE, {79, TR, 110, 80, 0}, {84, TR, 110, 80, 0}, {88, TR, 110, 80, 0}, {84, TR, 110, 75, 0}, {89, TR, 220, 85, 0}, {86, TR, 110, 80, 0}, {83, TR, 110, 75, 0},
  {79, TR, 110, 80, 0}, {83, TR, 110, 80, 0}, {86, TR, 110, 80, 0}, {83, TR, 110, 75, 0}, {88, TR, 220, 85, 0}, {84, TR, 330, 80, 0});

typedef struct { const SpeakerNote *n; uint8_t count, level; } Def;
#define D(a, level) {a, ARRAY_LENGTH(a), level}
// level: a sound with a lower level never cuts off one with a higher level
static const Def DEFS[S_COUNT] = {
  [S_MENU] = D(MENU, 1), [S_TICK] = D(TICK, 1), [S_POUR] = D(POUR, 1), [S_PLOP] = D(PLOP, 1), [S_SPLAT] = D(SPLAT, 3), [S_FLIP1] = D(FLIP1, 2),
  [S_FLIP2] = D(FLIP2, 2), [S_FLIP3] = D(FLIP3, 2), [S_LAND] = D(LAND, 2), [S_GOLD] = D(GOLD, 3), [S_READY] = D(READY, 2), [S_WRONG] = D(WRONG, 1),
  [S_BURN] = D(BURN, 1), [S_SLIDE] = D(SLIDE, 2), [S_BELL] = D(BELL, 2), [S_SYRUP] = D(SYRUP, 0), [S_SPRINKLE] = D(SPRINKLE, 1), [S_CHOMP] = D(CHOMP, 2),
  [S_YUM] = D(YUM, 3), [S_FANFARE] = D(FANFARE, 3), [S_STAR] = D(STAR, 2), [S_HELLO] = D(HELLO, 2), [S_SAD] = D(SAD, 3), [S_UNLOCK] = D(UNLOCK, 4), [S_TITLE] = D(TITLE, 1),
};

static uint32_t now_ms(void) {
  time_t s;
  uint16_t ms;
  time_ms(&s, &ms);
  return (uint32_t)s * 1000 + ms;
}

static uint32_t s_until;
static uint8_t s_level;

static bool enabled(void) {
#ifdef GAME_MUTE
  return false;
#else
  return g_volume && !quiet_time_is_active() && !speaker_is_muted();
#endif
}

void sfx(Sfx s) {
  static const uint8_t V[4] = {0, 28, 56, 80};
  const Def *d = &DEFS[s];
  uint32_t now = now_ms();
  if (!enabled()) return;
  if ((int32_t)(s_until - now) > 0 && d->level < s_level) return;
  uint32_t len = 0;
  for (int i = 0; i < d->count; i++) len += d->n[i].duration_ms;
  s_until = now + len;
  s_level = d->level;
  speaker_play_notes(d->n, d->count, V[g_volume & 3]);
}

// Butter in a hot pan: a loop of noise with pops, in short pieces of changing
// loudness. Ready to flip: a little rising song on top, so the ear knows too.
#define NOISE PBL_IF_ROUND_ELSE(8, 1600)   // the Round 2 has no speaker
static int8_t s_noise[NOISE];
static uint32_t s_sizzle_until;

void snd_sizzle(int hot) {
  static const uint8_t V[4] = {0, 16, 32, 46};
  uint32_t now = now_ms();
  if (!enabled()) return;
  if (!hot) {
    if ((int32_t)(s_sizzle_until - now) > 0 && (int32_t)(s_until - now) <= 0) speaker_stop();
    s_sizzle_until = now;
    return;
  }
  if ((int32_t)(s_until - now) > 0) { s_sizzle_until = s_until; return; }
  if ((int32_t)(s_sizzle_until - now) > 30) return;
  if (!s_noise[0]) {
    int pop = 0;
    for (int i = 0; i < NOISE; i++) {
      if (rand() % 130 == 0) pop = 90;
      s_noise[i] = rand() % (51 + pop * 2) - 25 - pop;
      pop = pop * 7 / 8;
    }
    s_noise[0] = 1;
  }
  static SpeakerNote bed[8], song[4];
  static SpeakerSample smp = {.data = s_noise, .num_bytes = NOISE, .format = SpeakerPcmFormat_8kHz_8bit, .base_midi_note = 72, .loop = true};
  static SpeakerTrack t[2];
  int len = 0;
  for (int i = 0; i < 8; i++) {
    int ms = 60 + rand() % 70;
    bed[i] = (SpeakerNote){70 + rand() % 6, SI, ms, (hot > 1 ? 80 : 50) + rand() % 40, 0};
    len += ms;
  }
  static const uint8_t UP[4] = {88, 91, 93, 96};
  for (int i = 0; i < 4; i++) song[i] = (SpeakerNote){UP[i], SI, 90, 70, 0};
  t[0] = (SpeakerTrack){bed, 8, &smp};
  t[1] = (SpeakerTrack){song, 4, NULL};
  speaker_play_tracks(t, hot > 1 ? 2 : 1, V[g_volume & 3]);
  s_level = 0;
  s_sizzle_until = now + len;
}

void snd_stop(void) {
  s_until = now_ms();
#ifndef GAME_MUTE
  speaker_stop();
#endif
}

void buzz(int ms) {
  if (!g_vibes || quiet_time_is_active()) return;
  static uint32_t seg[1];
  seg[0] = ms;
  vibes_enqueue_custom_pattern((VibePattern){.durations = seg, .num_segments = 1});
}
