/* mono_six_host.h - the main CPU's part that lies between a Monomachine's
 * tracks: where a note goes.
 *
 * A port of OS 1.32B's note handler (0x24c3fa) as far as it is about the six
 * tracks together:
 *   - the channels: a track's own (base..base+5), MULTI TRIG's, AUTO TRACK's;
 *   - MULTI TRIG in its modes ALL TRK and SPLIT KEY (0x244864, 0x2447c8,
 *     0x2446b4, 0x24702c), with MULTI ENV's commands for the DSPs' word 33;
 *   - TRIG POS, a track's notes passed on to others (table 0x2bffb2, built by
 *     the setter 0x243232), for notes from outside and from the sequencer;
 *   - the count of each held note (0x29c0bc): a note sounds until its last
 *     note-off, and a note-on for one still held lets it go first.
 * What a track does with a note (its list of held notes, legato, the trigs)
 * is the track's own and not here: m6_note gives the note-ons and releases as
 * the handler hands them to 0x246060 and 0x24b6f6.
 * In POLY the poly track's notes pass through to its voice allocator.
 * Not here yet: the arpeggiators, recording, the MIDI tracks, transpose
 * and scale, the mutes' own keys, MULTI MAP and the SEQ modes of MULTI TRIG.
 * C99. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_SIX_HOST_H
#define MONO_SIX_HOST_H

#include <stdint.h>
#include <string.h>

enum { M6_TRACKS = 6, M6_OUT = 128 };
enum { M6_SRC_MIDI = 0, M6_SRC_SEQ = 1, M6_SRC_POS = 3, M6_SRC_AUTO = 8 };   /* the handler's second argument */
enum { M6_ALL_TRK, M6_SPLIT_KEY };

typedef struct { uint8_t on, track, key, vel, src; } M6Msg;   /* on: 0x246060(track, key, vel), else 0x24b6f6(track, key) */

typedef struct {
   /* settings: channels 0-15, -1 none */
   int base, multi_ch, auto_ch;
   int auto_first;          /* the plug-in's: AUTO TRACK before a track's own channel (the unit asks the other way round) */
   int mode, split_key, split_track;
   int shown;               /* the track selected (0x224800) */
   int poly, poly_track;    /* POLY (0x2bff12, 0x2bff16): the poly track's notes go to its own voices, the others' nowhere */
   int mute[M6_TRACKS];     /* 0x2bfeaa: 0 open, 1 muted, 2 muted with a note still held */
   /* TRIG POS */
   int8_t pos[M6_TRACKS];             /* the kit's bytes (0x7002d5): the track a track's notes go on to, -1 none */
   uint8_t pos_on[M6_TRACKS];         /* 0x2bff9a */
   int8_t to[M6_TRACKS][12];          /* 0x2bffb2: 1 where the chain reaches, -1 elsewhere; 6-11 are the MIDI tracks */
   /* 0x29cdeb: a note passed on to a track and not let go, at 0x7f x track + note: the OS steps 0x7f a track, so a track's
      note 127 is the next one's note 0. Right behind them (0x29d0e5) it counts the notes passed on to each track, so track
      6's note 127 is also track 1's count: once a note was passed on to track 1, note 127 is not passed on to track 6. */
   uint8_t sent[(M6_TRACKS - 1) * 0x7f + 127 + M6_TRACKS];
   /* notes */
   int held[M6_TRACKS][128];          /* 0x29c0bc */
   int keys[M6_TRACKS];               /* 0x2c02aa: keys down from outside */
   int multi_held;                    /* 0x2c0166 */
   int8_t auto_key[128], auto_ch_of[128];   /* 0x2bf896, 0x2c1b60: where an AUTO TRACK note-on went, for its note-off */
   int env;                           /* MULTI ENV's command for the next frame (0x10009ac, 0x1000a0c): 1 attack, 2 release */
   uint8_t *seq_held[M6_TRACKS];      /* the notes each track's sequencer holds (0x2ab51c) and how many (0x26d008): the tracks' own */
   int *seq_n[M6_TRACKS];
} MonoSixHost;

static void m6_host_reset(MonoSixHost *c) {
   memset(c, 0, sizeof *c);
   c->multi_ch = c->auto_ch = -1;
   c->split_key = 60;
   c->split_track = 3;
   memset(c->pos, -1, sizeof c->pos);
   memset(c->to, -1, sizeof c->to);
   memset(c->auto_key, -1, sizeof c->auto_key);
}

/* TRIG POS's setter (0x243232). A track that points at itself points nowhere.
 * Every track that passes notes on gets its row again: the chain from its own
 * byte through the others', up to six links, without itself. A row is built
 * only when some track is given a target, so one taken away leaves the chains
 * through it as they were until then. */
static void m6_trig_pos(MonoSixHost *c, int t, int target) {
   if (target == t) target = -1;
   c->pos[t] = (int8_t)target;
   if (target == -1) { c->pos_on[t] = 0; return; }
   c->pos_on[t] = 1;
   for (int k = 0; k < M6_TRACKS; ++k) {
      if (!c->pos_on[k]) continue;
      memset(c->to[k], -1, sizeof c->to[k]);
      int i = c->pos[k];
      if (i == -1) continue;
      for (int n = 0; n < 6; ++n) {
         c->to[k][i] = 1;
         i = c->pos[i];
         if (i > 5 || i == -1) break;
      }
      c->to[k][k] = -1;
   }
}

static int m6_note(MonoSixHost *c, int ch, int key, int vel, int src, M6Msg *out, int n);

/* Every note a track's sequencer still holds gets its note-off. */
static int m6_seq_off(MonoSixHost *c, int t, M6Msg *out, int n) {
   while (c->seq_n[t] && *c->seq_n[t]) n = m6_note(c, c->base + t, c->seq_held[t][--*c->seq_n[t]], 0, M6_SRC_SEQ, out, n);
   return n;
}

static int m6_put(M6Msg *out, int n, int on, int t, int key, int vel, int src) {
   if (n < M6_OUT) out[n] = (M6Msg){(uint8_t)on, (uint8_t)t, (uint8_t)key, (uint8_t)vel, (uint8_t)src};
   return n + 1;
}

/* A note for track t. From outside (MIDI, AUTO TRACK, MULTI TRIG) it is passed
 * on by TRIG POS at once; from the sequencer only to tracks that are not
 * muted, whose own sequencer's notes end first; one passed on (src
 * M6_SRC_POS) goes no further. A note-on from outside also ends the notes the
 * track's sequencer holds. */
static int m6_track(MonoSixHost *c, int t, int key, int vel, int src, M6Msg *out, int n) {
   const int outside = (src & 7) == 0;
   if (c->poly) return t == c->poly_track ? m6_put(out, n, vel != 0, t, key, vel, src) : n;   /* its allocator takes it from there */
   if (c->pos_on[t] && (outside || src == M6_SRC_SEQ))
      for (int i = 0; i < M6_TRACKS; ++i) {
         if (c->to[t][i] == -1) continue;
         if (src == M6_SRC_SEQ && c->mute[i]) continue;
         uint8_t *sent = &c->sent[0x7f * i + key];
         if (vel) {
            if (*sent) continue;
            if (src == M6_SRC_SEQ) n = m6_seq_off(c, i, out, n);
            n = m6_note(c, c->base + i, key, vel, M6_SRC_POS, out, n);
            ++c->sent[(M6_TRACKS - 1) * 0x7f + 127 + i];
            *sent = 1;
         } else {
            n = m6_note(c, c->base + i, key, 0, M6_SRC_POS, out, n);
            *sent = 0;
         }
      }
   int *held = &c->held[t][key];
   if (vel) {
      if (outside) n = m6_seq_off(c, t, out, n);
      if (++*held != 1) n = m6_put(out, n, 0, t, key, 0, src);   /* still held: let go first */
      if (outside) ++c->keys[t];
      return m6_put(out, n, 1, t, key, vel, src);
   }
   if (outside && --c->keys[t] < 0) c->keys[t] = 0;
   if (--*held == 0) n = m6_put(out, n, 0, t, key, 0, src);
   if (*held < 0) *held = 0;
   return n;
}

/* MULTI TRIG's tracks: all six, or SPLIT KEY's side of the keyboard. A muted
 * track gets no note-on; a note-off passes one that is muted with a note held.
 * shortcut: the OS then turns that state 2 into 1 once the track's own list is empty (0x2c010e); port it with the mutes. */
static int m6_multi(MonoSixHost *c, int key, int vel, M6Msg *out, int n) {
   int from = 0, to = M6_TRACKS;
   if (c->mode == M6_SPLIT_KEY) { if (key < c->split_key) to = c->split_track; else from = c->split_track; }
   for (int t = from; t < to; ++t)
      if (vel ? c->mute[t] == 0 : c->mute[t] != 1) n = m6_note(c, c->base + t, key, vel, M6_SRC_AUTO, out, n);
   if (c->mode != M6_ALL_TRK) return n;
   if (vel) { c->env = 1; ++c->multi_held; }
   else if (--c->multi_held == 0) c->env = 2;
   return n;
}

/* The note handler: a note-on (vel > 0) or note-off on MIDI channel ch from
 * src. out takes up to M6_OUT messages in the order the OS makes them; n is
 * how many are there already. Returns the new count. */
static int m6_note(MonoSixHost *c, int ch, int key, int vel, int src, M6Msg *out, int n) {
   const int own = ch >= c->base && ch < c->base + M6_TRACKS;
   if (src == M6_SRC_MIDI) {
      if (ch == c->multi_ch) return c->mode <= M6_SPLIT_KEY ? m6_multi(c, key, vel, out, n) : n;
      if (ch == c->auto_ch && (c->auto_first || !own)) {   /* to the track selected, the note-off where the note-on went */
         if (!vel) {
            if (c->auto_key[key] < 0) return n;
            c->auto_key[key] = -1;
            return m6_note(c, c->auto_ch_of[key], key, 0, M6_SRC_AUTO, out, n);
         }
         c->auto_key[key] = (int8_t)key;
         c->auto_ch_of[key] = (int8_t)(c->base + c->shown);
         return m6_note(c, c->base + c->shown, key, vel, M6_SRC_AUTO, out, n);
      }
   }
   return own ? m6_track(c, ch - c->base, key, vel, src, out, n) : n;
}

#endif
