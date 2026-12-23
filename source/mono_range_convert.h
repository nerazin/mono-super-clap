/* mono_range_convert.h - match values on a menu change in Mono Super.
 * Included by mono_track_super.h. Main thread only. State loads already
 * contain the right knob positions for their saved range.
 * SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_RANGE_CONVERT_H
#define MONO_RANGE_CONVERT_H

/* Use the same physical units as Precise Values. Ratios, clock divisions
 * and LFO amounts have their own readouts outside the unit formatter. */
enum { XR_ECHO = MU_FB_CH_EXT + 1, XR_SPEED, XR_INTERVAL, XR_LIST, XR_DYN1, XR_DYN2 };

static int xr_kind(int m, int id) {
   if (id == P_DTIM) return XR_ECHO;
   if (list_field(id) == L_SPD) return XR_SPEED;
   if (is_ens_pitch(m, id)) return XR_INTERVAL;
   if (is_listed(m, id)) return XR_LIST;
   if (is_dyn_ratio(m, id)) return id ? XR_DYN2 : XR_DYN1;
   return mu_kind(m, id);
}

static double xr_measure(bool wide, int kind, int32_t w, int32_t by) {
   switch (kind) {
   case XR_ECHO: return wide ? xr_echo(xr_round(w)) : 3 * (xr_round(w) + 1);
   case XR_SPEED: return wide ? xr_speed(w) : w >> 10;
   case XR_INTERVAL: return log2((wide ? xr_interval : ms_interval)[1][xr_index(w)] / 2097152.0);
   case XR_LIST: return log2(mf_listed(w, wide) / 1048576.0);
   case XR_DYN1: case XR_DYN2:
      return (wide ? 2 : 1) * dyn_ratio(kind == XR_DYN2, w == XR_TOP ? XR_ONE + 1 : w);
   case MU_FB_CH: return wide ? mh_bipolar_feedback(w) : -w - MH_FB_OFFSET;
   case MU_DPTH: return wide ? xr_depth(w) : w;
   case MU_DSND: return wide && w > XR_MID ? xr_signed(w, XR_MID-1) : w-XR_MID;
   case MU_DTIME: case MU_INTL: case MU_VEN: return mu_scaled(wide, kind, w, by);
   case MU_CLEN: {   /* measure the hold even when CONS currently ignores it */
      const int32_t q = ms_sat(ms_mpy(w, w));
      return ms_sat(ms_mpy(wide ? 5690 : 0x562, ms_sat(ms_mpy(q, q))));
   }
   case MU_FEN:   /* relative to the same 1FRQ in the two ranges */
      return mu_scaled(wide, kind, w, wide ? XR_MID/2 : XR_MID);
   default: return mu_scaled(wide, kind, w, XR_MID);
   }
}

typedef struct {
   int from, to;
   int32_t tick;
   int8_t lock[XR_DYN2+1][128];
   int8_t ven[128][128];   /* 1VEN by 1VOL and envelope position */
} XrChange;

/* Silence, hold, freeze and bypass can have infinite readouts. Match
 * exactly if available, otherwise prefer the nearest finite end. */
static double xr_error(double goal, double y) {
   if (isinf(goal)) return goal < 0 ? y : -y;
   return fabs(y - goal);
}

static double xr_match(const XrChange *c, int kind, double x, bool whole, int32_t by) {
   const bool from = kind == MU_FB_CH ? c->from != XR_NORMAL : c->from == XR_ALL;
   const bool to = kind == MU_FB_CH ? c->to != XR_NORMAL : c->to == XR_ALL;
   if (from == to || !kind) return x;
   const int32_t w = knob_word(x);
   /* Some controls are ratios of another knob. Keep DEP as a fraction
    * of DEL. DWID is measured from DBAS and handled with its row below. */
   if (kind == MU_DEP_CH || kind == MU_DEP_FL || kind == MU_DWID) return x;
   if (kind == MU_BASE || kind == MU_CVOL) {
      /* The first 256 words are bypass or mute in the extended range. */
      if (to && w < 256) return whole ? 1 : 256.0/65536;
      return !to && w == 256 ? 0 : x;
   }
   if (kind == MU_ENV && w <= XR_MID) return x;  /* level below, time above */
   if (kind == MU_SID_PW && !to)   /* both hardware halves play the same duty */
      return fmax(0, 64 - (whole ? round(128*x/127) : 128*x/127));
   const double goal = xr_measure(from, kind, w, by);
   const double same = xr_measure(to, kind, w, by);
   if (goal == same || isnan(goal)) return x;
   /* Try every whole stop first. Some tables have plateaus, special
    * positions or reversed directions. Prefer the least knob movement. */
   int32_t best = w;
   double error = xr_error(goal, same);
   for (int k = kind == MU_ENV ? 65 : 0; k < 128; ++k) {
      const int32_t at = k << 16;
      const double e = xr_error(goal, xr_measure(to, kind, at, by));
      if (e < error || (e == error && abs(at-w) < abs(best-w))) {
         best = at;
         error = e;
      }
   }
   /* A continuous knob can match to one word. Search both neighbouring
    * intervals so a value on a step boundary is also reachable. */
   if (!whole && isfinite(goal) && error > 0) {
      const int32_t middle = best;
      for (int side = -1; side <= 1; side += 2) {
         int32_t a = middle, b = middle + side * 65536;
         if (b < 0 || b > XR_TOP) continue;
         const double ya = xr_measure(to, kind, a, by), yb = xr_measure(to, kind, b, by);
         if ((ya < goal) == (yb < goal)) continue;
         while (abs(b-a) > 1) {
            const int32_t at = (a+b)/2;
            const double y = xr_measure(to, kind, at, by), e = fabs(y-goal);
            if (e < error) { error = e; best = at; }
            if ((ya < goal) == (y < goal)) a = at;
            else b = at;
         }
      }
   }
   return best == w ? x : best / 65536.0;
}

static int xr_byte(XrChange *c, int kind, int x, int vol) {
   int8_t *saved = kind == MU_VEN ? &c->ven[vol][x] : &c->lock[kind][x];
   if (*saved < 0) *saved = (int8_t)xr_match(c, kind, x, true, kind == MU_VEN ? vol << 16 : c->tick);
   return *saved;
}

/* The delay's low-pass index is the sum of DBAS and DWID. Keep the
 * cutoff even when the new high-pass curve moves DBAS. */
static double xr_width(double width, double before, double after) {
   if (before == after || (width + before >= 127 && width + after >= 127)) return width;
   return clamp(width + before - after, 0, 127);
}

static void xr_locks(XrChange *c, int m, _Atomic int8_t *row, double base, double next, int vol, bool hp_key) {
   for (int id = 0; id < UI_LOCKS; ++id) {
      const int x = atomic_load_explicit(&row[id], memory_order_relaxed);
      if (x < 0) continue;
      if (id == 2) vol = x;
      const int kind = xr_kind(m, id);
      if (kind == MU_BASE && hp_key) continue;
      int y = xr_byte(c, kind, x, vol);
      if (id == MU_ID_DBAS) { base = x; next = y; }
      if (kind == MU_DWID) y = (int)lrint(xr_width(x, base, next));
      if (x != y) {
         int8_t old = (int8_t)x;
         atomic_compare_exchange_strong(&row[id], &old, (int8_t)y);
      }
   }
}

static int xr_scene_value(int k, int x, bool to) {
   if (k == SU_SWING) return to ? 15 + (x+1)/2 : (int)clamp(2*x-30, 0, 30);
   const bool len = su_arp(k) == A_LEN;
   const int hi = len ? 15 : 95;
   if (!to) return (int)fmin(hi, (len ? xr_arp_len(x) : xr_clocks(x))-1);
   int best = 0;
   for (int i = 1; i <= hi; ++i) {
      const int a = len ? xr_arp_len(i) : xr_clocks(i), b = len ? xr_arp_len(best) : xr_clocks(best);
      if (abs(a-1-x) < abs(b-1-x)) best = i;
   }
   return best;
}

static double xr_amount(bool to, double value) {
   return clamp(64 + round((value-64) * (to ? 0.5 : 2)), 0, 127);
}

static void xr_change(Super *u, int from, int to) {
   XrChange c = {.from = from, .to = to, .tick = tick_of(atomic_load(&u->track[0]->ui.bpm))};
   memset(c.lock, -1, sizeof c.lock);
   memset(c.ven, -1, sizeof c.ven);
   const bool all = (from == XR_ALL) != (to == XR_ALL), wide = to == XR_ALL;
   const int current = atomic_load(&u->track[0]->ui.cur);
   double before[SU_TRACKS][P_LEVEL+1], after[SU_TRACKS][P_LEVEL+1];
   /* Compute all six tracks first. Leave kit memory and received SysEx
    * intact. An inactive pattern may name a different machine in its kit. */
   for (int t = 0; t < SU_TRACKS; ++t) {
      const Plugin *s = u->track[t];
      for (int id = 0; id <= P_LEVEL; ++id) {
         const int kind = xr_kind(s->machine, id);
         const double x = before[t][id] = value(s, id);
         if (kind == MU_BASE && value(s, P_HPKEY)) after[t][id] = x;
         else if (kind == MU_DWID) after[t][id] = xr_width(x, before[t][MU_ID_DBAS], after[t][MU_ID_DBAS]);
         else after[t][id] = xr_match(&c, kind, x, stepped(id) || id == P_DTIM,
                                     kind == MU_VEN ? knob_word(before[t][2]) : c.tick);
      }
   }
   for (int i = 1; i <= UI_PATTERNS; ++i) {   /* playing pattern last */
      const int k = (current + i) % UI_PATTERNS, kit = atomic_load(&u->pat_kit[k]);
      if (k == current) atomic_store(&u->changing_ranges, true);
      for (int t = 0; t < SU_TRACKS; ++t) {
         Plugin *s = u->track[t];
         MtPattern *q = &s->ui.pat[k];
         int m = s->machine, vol = (int)lrint(before[t][2]);
         bool hp_key = value(s, P_HPKEY) >= 0.5;
         double base = before[t][MU_ID_DBAS], next = after[t][MU_ID_DBAS];
         if (k != current && kit < SU_KITS && u->kit_has[kit]) {
            const uint8_t *b = u->kit[kit];
            m = MT_GND;
            for (int j = 0; j < MT_MACHINES; ++j) if (su_unit_machine[j] == b[XK_MACHINE+t]) m = j;
            base = next = b[XK_PAGES + XK_PER*t + MU_ID_DBAS];
            vol = (int)fmin(127, b[XK_PAGES + XK_PER*t + 2]);
            hp_key = (b[XK_HP_KEY] >> t) & 1;
         }
         if (all && pat_speed(q) > 3) atomic_store(&q->speed, wide ? 0 : 2);
         for (int step = 0; step < UI_STEPS; ++step) xr_locks(&c, m, q->lock[step], base, next, vol, hp_key);
      }
      if (!all) continue;
      for (int j = SU_SCENE_V10-1; j < SU_SCENE; ++j) {
         const int id = su_scene_param(j);
         if (id != SU_SWING && su_arp(id) != A_SPD && su_arp(id) != A_LEN) continue;
         const int x = atomic_load(&u->scene[k][j]), y = xr_scene_value(id, x, wide);
         if (x != y) atomic_store(&u->scene[k][j], (int8_t)y);
         if (k == current) atomic_store(&u->value[id], to_bits(y));
      }
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      xr_locks(&c, s->machine, s->ui.active, before[t][MU_ID_DBAS], after[t][MU_ID_DBAS],
               (int)lrint(before[t][2]), value(s, P_HPKEY) >= 0.5);
      for (int id = 0; id <= P_LEVEL; ++id) {
         if (before[t][id] == after[t][id]) continue;
         /* A host event that arrived during the scan takes precedence. */
         uint64_t old = to_bits(before[t][id]);
         atomic_compare_exchange_strong(&s->value[id], &old, to_bits(after[t][id]));
      }
      if (!all) continue;
      for (int id = P_ASSIGN; id < P_BANK; id += 3)
         if (value(s, id)) set_value(s, id+2, xr_amount(wide, value(s, id+2)));
      for (int j = 0; j < SU_JOY_MIRR; j += 3) {
         const int id = SU_JOY + SU_JOY_PER*t + j;
         if (su_value(u, id)) atomic_store(&u->value[id+2], to_bits(xr_amount(wide, su_value(u, id+2))));
      }
      for (int j = 0; j < 2; ++j) {
         const int id = j ? P_LPKEY : P_HPKEY;
         if (!value(s, id)) continue;
         if (wide) atomic_store(&u->tracking[t][j], 100);
         else if (atomic_load(&u->tracking[t][j]) < 50) set_value(s, id, 0);
      }
   }
   if (all) for (int i = 0; i < 4; ++i) if (i != 2) {
      const int id = SU_MENV+i;
      atomic_store(&u->value[id], to_bits(xr_byte(&c, i ? MU_MFALL : MU_ATK, (int)lrint(su_value(u, id)), 0)));
   }
   atomic_store(&u->extended, (uint8_t)to);
   atomic_store(&u->scene_fresh, true);
   atomic_store(&u->changing_ranges, false);
}
#endif
