/* Convert older Monomachine pattern dumps in memory, as in Mono Extra.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_PATTERN_UPGRADE_H
#define MONO_PATTERN_UPGRADE_H
#include <stdbool.h>
#include "mono_six_sysex.h"

/* ---- a pattern of an older version, in its 0x1978 bytes ----------------------------------------------------------
 * Besides XP_'s: +0xc0 the MIDI tracks' chord masks, +0x552 how many chord notes they have (a word), +0x14d8 those
 * notes, 400 at most, laid out as the tracks' own at +0x17f8. */
enum { XU_MIDI_CHORD = 0xc0, XU_MIDI_COUNT = 0x552, XU_MIDI_LIST = 0x14d8, XU_MIDI_MAX = 400 };

static int xu_w(const uint8_t *b, int at) { return at + 1 < MX_PATTERN_SIZE ? b[at] << 8 | b[at + 1] : 0xffff; }   /* past the pattern: no note */
static void xu_put(uint8_t *b, int at, int v) { b[at] = (uint8_t)(v >> 8); b[at + 1] = (uint8_t)v; }
static bool xu_bit(const uint8_t *b, int mask, int t, int step) { return mx_mask(b + mask + 8 * t) >> step & 1; }
static void xu_swap(uint8_t *b, int list, int i, int j) {
   const int was = xu_w(b, list + 2 * i);
   xu_put(b, list + 2 * i, xu_w(b, list + 2 * j));
   xu_put(b, list + 2 * j, was);
}
/* The run of a list's entries for a step of a track, from entry *i on: false when the list ends before one is found.
 * *i is its first, the result's *end the one after its last. */
static bool xu_run(const uint8_t *b, int list, int n, int me, int *i, int *end) {
   while (*i < n && (xu_w(b, list + 2 * *i) & 0x1ff) != me) ++*i;
   if (n <= *i) return false;
   int j = *i + 1;
   while (j < n && (xu_w(b, list + 2 * j) & 0x1ff) == me) ++j;
   *end = j;
   return true;
}
/* Version 3 (0x22d04e): the MIDI tracks' count is cut to the entries that are in order (0x22c884), and the tracks'
 * chord notes are written anew (0x22cdfa): a step of a track keeps its notes only if it has a trig and the list has
 * them where its step comes; else the step's chord bit goes. The unit copies its scratch list back whole, so what
 * lies behind the count there is whatever the scratch held; here it is 0xffff, no note. */
static void xu_three(uint8_t *b) {
   int n = 0, at = 0, trk = 0, note = -1;
   for (; n < XU_MIDI_MAX; ++n) {
      const int e = xu_w(b, XU_MIDI_LIST + 2 * n), t = e >> 6 & 7, s = e & 0x3f;
      int under = note;
      if (t > 5 || s < at || (s == at && t < trk)) break;
      if (s > at || t > trk) { under = -1; trk = t; at = s; }
      note = e >> 9;
      if (note <= under) break;
   }
   int w = xu_w(b, XU_MIDI_COUNT);
   if (n < w) w = n;
   xu_put(b, XU_MIDI_COUNT, w > XU_MIDI_MAX ? 0 : w);

   uint16_t l[UINT8_MAX + 1], s[XP_CHORD_MAX];   /* the count is a byte: entries up to 255 are looked at */
   const int length = (int8_t)b[XP_LENGTH], count = b[XP_CHORDS];
   int pos = 0, out = 0;
   for (int i = 0; i < UINT8_MAX + 1; ++i) l[i] = (uint16_t)xu_w(b, XP_CHORD_LIST + 2 * i);
   memset(s, 0xff, sizeof s);
   for (int step = 0; step < length && step < 64; ++step) {
      while (step > (l[pos] & 63)) {
         if (count <= ++pos) break;
         if ((l[pos] >> 6 & 7) > 5 || length <= (l[pos] & 63)) { pos = XP_CHORD_MAX; break; }
      }
      for (int t = 0; t < 6; ++t) {
         if (!xu_bit(b, XP_CHORD, t, step)) continue;
         int q = 0;
         bool keep = count > pos && step >= (l[pos] & 63);
         if (keep) {
            int e = l[pos], st = e & 63;
            while (keep && (e >> 6 & 7) != t) {   /* on to the track's first entry at this step */
               e = l[pos + ++q];
               st = e & 63;
               if (count <= pos + q) break;
               if (st != step) keep = false;
            }
            keep = keep && st == step && count > pos + q && (xu_bit(b, XP_AMP, t, step) || xu_bit(b, XP_FILT, t, step) || xu_bit(b, XP_LFO, t, step));
         }
         if (!keep) { b[XP_CHORD + 8 * t + 7 - step / 8] &= (uint8_t)~(1u << step % 8); continue; }
         for (int i = pos + q; (l[i] & 63) == step;) {
            if ((l[i] >> 6 & 7) == t && out < XP_CHORD_MAX) s[out++] = l[i];
            if (count <= ++i) break;
         }
      }
   }
   for (int step = 96; step < length; ++step)   /* a length no pattern has: the unit's masks take such a step for the one 64 before it */
      for (int t = 0; t < 6; ++t) b[XP_CHORD + 8 * t + 7 - (step - 64) / 8] &= (uint8_t)~(1u << (step - 64) % 8);
   for (int i = 0; i < XP_CHORD_MAX; ++i) xu_put(b, XP_CHORD_LIST + 2 * i, s[i]);
   if (count > out) b[XP_CHORDS] = (uint8_t)out;
}
/* Versions 2 to 4 (0x22c3c8): a step's chord notes stood the other way round. A track's: the step's own note changes
 * place with the last of its notes, the others are turned round. A MIDI track's are all turned round. An arpeggiator
 * at PLAY TRUE or UP gets its bit 3. A count past its list is taken as the list's size. */
static void xu_lists(uint8_t *b) {
   int n = b[XP_CHORDS], w = xu_w(b, XU_MIDI_COUNT), i = 0, end;
   bool more = true;
   if (n > XP_CHORD_MAX) n = XP_CHORD_MAX;
   if (w > XU_MIDI_MAX) w = XU_MIDI_MAX;
   for (int step = 0; step < 64 && more; ++step)
      for (int t = 0; t < 6 && more; ++t) {
         if (!xu_bit(b, XP_CHORD, t, step)) continue;
         if (!(more = xu_run(b, XP_CHORD_LIST, n, t << 6 | step, &i, &end))) break;
         uint8_t *own = &b[XP_PITCH + 64 * t + step];
         const int was = *own, last = end - 1;
         *own = (uint8_t)(xu_w(b, XP_CHORD_LIST + 2 * last) >> 9);
         xu_put(b, XP_CHORD_LIST + 2 * last, (was << 9 | t << 6 | step) & 0xffff);
         for (int lo = i, hi = last - 1; lo < hi; ++lo, --hi) xu_swap(b, XP_CHORD_LIST, lo, hi);
         if ((b[XP_ARP_PLAY + t] & 7) < 2) b[XP_ARP_PLAY + t] |= 8;
      }
   i = 0;
   for (int step = 0; step < 64; ++step)
      for (int t = 0; t < 6; ++t) {
         if (!xu_bit(b, XU_MIDI_CHORD, t, step)) continue;
         if (!xu_run(b, XU_MIDI_LIST, w, t << 6 | step, &i, &end)) return;
         const int last = end - 1, play = b[XP_MIDI_ARP + t] & 7;
         for (int lo = i, hi = last; lo < hi; ++lo, --hi) xu_swap(b, XU_MIDI_LIST, lo, hi);
         if (play == 1) {   /* and its first note goes behind the others */
            for (int k = i; k < last; ++k) xu_swap(b, XU_MIDI_LIST, k, k + 1);
            b[XP_MIDI_ARP + t] = 8;
         } else if (play == 0) b[XP_MIDI_ARP + t] |= 8;
      }
}
/* A pattern received as an older version (2 to 5) made the newest, in place. */
static void mx_pattern_upgrade(uint8_t *b, int version) {
   if (version == 2) {   /* 0x22c384: the two counts stood a byte further on, each a byte */
      xu_put(b, XU_MIDI_COUNT, (int8_t)b[XP_CHORDS] & 0xffff);
      b[XP_CHORDS] = b[XP_CHORDS + 1];
   }
   if (version == 3) xu_three(b);
   if (version <= 4) xu_lists(b);
   if (version <= 5)   /* 0x22c80c: a KEY of the third SCALE counted the other way, the tracks' and the MIDI tracks' */
      for (int t = 0; t < 6; ++t) {
         if (b[XP_TR_SCALE + t] == 2) b[XP_TR_KEY + t] = (uint8_t)(12 - b[XP_TR_KEY + t]);
         if (b[0x440 + t] == 2) b[0x446 + t] = (uint8_t)(12 - b[0x446 + t]);
      }
}

#endif
