/* mono_range_convert.h - initialize and recall the two range settings in Mono Super.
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

static void xr_locks(XrChange *c, int m, const _Atomic int8_t *row, int8_t *out, double base, double next, int vol, bool hp_key) {
   for (int id = 0; id < UI_LOCKS; ++id) {
      const int x = atomic_load_explicit(&row[id], memory_order_relaxed);
      out[id] = (int8_t)x;
      if (x < 0) continue;
      if (id == 2) vol = x;
      const int kind = xr_kind(m, id);
      if (kind == MU_BASE && hp_key) continue;
      int y = xr_byte(c, kind, x, vol);
      if (id == MU_ID_DBAS) { base = x; next = y; }
      if (kind == MU_DWID) y = (int)lrint(xr_width(x, base, next));
      out[id] = (int8_t)y;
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

/* Seed the second range only once. Nothing from a running lock, host
 * modulation or a pin preview belongs in the kit. A host may already
 * have sent an automation value to an otherwise unused lane. */
static void xr_seed_value(_Atomic uint64_t *at, const _Atomic bool *written, double x) {
   uint64_t old = atomic_load(at);
   if (!written || !atomic_load(written)) atomic_compare_exchange_strong(at, &old, to_bits(x));
}

/* A 0.27 project already has bipolar FB. On its first switch off, also
 * upgrade its original slot in place for the next switch to full Extended. */
static void xr_seed(Super *u, SuOther *other, int slot) {
   const int from = atomic_load(&u->extended);
   const bool upgrade = other == NULL;
   SuControls *dst = &u->controls[slot];
   XrChange c = {.from = from, .to = slot ? XR_ALL : XR_NORMAL, .tick = tick_of(atomic_load(&u->track[0]->ui.bpm))};
   memset(c.lock, -1, sizeof c.lock);
   memset(c.ven, -1, sizeof c.ven);
   const bool all = from != XR_CHORUS || upgrade, wide = slot != 0;
   const int current = atomic_load(&u->track[0]->ui.cur);
   for (int id = 0; id < SU_PARAMS; ++id) {
      double y = su_value(u, id);
      const int j = su_joy(id);
      if (all && j >= 0 && j < SU_JOY_MIRR && j%3 == 2 && su_value(u, id-2)) y = xr_amount(wide, y);
      if (all && id >= SU_MENV && id < SU_MENV+4 && id != SU_MENV+2)
         y = xr_byte(&c, id == SU_MENV ? MU_ATK : MU_MFALL, (int)lrint(y), 0);
      xr_seed_value(&dst->value[id], upgrade ? NULL : &dst->written[id], y);
   }
   for (int k = 0; k < UI_PATTERNS; ++k) {
      for (int j = 0; j < SU_SCENE; ++j) {
         const int id = su_scene_param(j);
         int y = atomic_load(&u->controls[!!from].scene[k][j]);
         if (all && (id == SU_SWING || su_arp(id) == A_SPD || su_arp(id) == A_LEN))
            y = xr_scene_value(id, y, wide);
         int8_t old = atomic_load(&dst->scene[k][j]);
         if (upgrade || !atomic_load(&dst->scene_written[k][j]))
            atomic_compare_exchange_strong(&dst->scene[k][j], &old, (int8_t)y);
         if (k == current) xr_seed_value(&dst->value[id], upgrade ? NULL : &dst->written[id], y + (su_signed(id) ? 64 : 0));
      }
   }
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      MtKnobs *v = &s->knobs[slot];
      const int m = s->machine, machine = (int)lrint(su_at(u, slot, SU_PER*t + SU_MACHINE));
      const double old_base = value(s, MU_ID_DBAS), old_vol = value(s, 2);
      atomic_store(&v->machine, machine);
      for (int id = 0; id < NPARAM; ++id) {
         double x = value(s, id);
         if (s->ui.pin >= 0 && !s->ui.pin_steps) {
            const int j = id-P_LFO-8*s->ui.pin;
            if (j == 0 || j == 1) x = s->ui.pin_kit[j];
         }
         if (id < P_AMP && m != machine) x = current_default(v, id);
         else if (id <= P_LEVEL) {
            const int kind = xr_kind(m, id);
            if (kind == MU_DWID) x = xr_width(x, old_base, knob_at(v, MU_ID_DBAS));
            else if (kind != MU_BASE || !value(s, P_HPKEY))
               x = xr_match(&c, kind, x, stepped(id) || id == P_DTIM, kind == MU_VEN ? knob_word(old_vol) : c.tick);
         } else if (all && is_assign(id) && (id-P_ASSIGN)%3 == 2 && value(s, id-2)) x = xr_amount(wide, x);
         else if (all && !wide && (id == P_HPKEY || id == P_LPKEY) && atomic_load(&u->tracking[t][id == P_LPKEY]) < 50) x = 0;
         xr_seed_value(&v->value[id], upgrade ? NULL : &v->written[id], x);
      }
      for (int k = 0; k < UI_PATTERNS; ++k) {
         MtPattern *q = &s->ui.pat[k];
         const int speed = pat_speed(q), kit = atomic_load(&u->pat_kit[k]);
         if (!upgrade) other->speed[t][k] = (uint8_t)(speed > 3 ? (wide ? 0 : 2) : speed);
         int synth = m, vol = (int)lrint(old_vol);
         bool hp_key = value(s, P_HPKEY) >= 0.5;
         double base = old_base, next = knob_at(v, MU_ID_DBAS);
         if (k != current && kit < SU_KITS && u->kit_has[kit]) {
            const uint8_t *b = u->kit[kit];
            synth = MT_GND;
            for (int j = 0; j < MT_MACHINES; ++j) if (su_unit_machine[j] == b[XK_MACHINE+t]) synth = j;
            base = next = b[XK_PAGES + XK_PER*t + MU_ID_DBAS];
            vol = (int)fmin(127, b[XK_PAGES + XK_PER*t + 2]);
            hp_key = (b[XK_HP_KEY] >> t) & 1;
         }
         for (int step = 0; step < UI_STEPS; ++step) {
            int8_t temp[UI_LOCKS];
            int8_t *row = upgrade ? temp : other->lock[t][k][step];
            xr_locks(&c, synth, q->lock[step], row, base, next, vol, hp_key);
            if (upgrade) {
               for (int id = 0; id < UI_LOCKS; ++id)
                  if (row[id] >= 0) atomic_store(&q->lock[step][id], row[id]);
            } else if (s->ui.pin >= 0 && k == s->ui.pin_pat && (s->ui.pin_steps >> step & 1))
               for (int j = 0; j < 2; ++j) row[P_LFO + 8*s->ui.pin + j] = s->ui.pin_lock[step][j];
         }
      }
   }
}

static bool xr_prepare(Super *u) {
   if (u->other) return true;
   SuOther *other = malloc(sizeof *other);
   if (!other) return false;
   other->kit = u->kit_at;
   memcpy(other->image, u->kit_now, MX_KIT_SIZE);
   xr_seed(u, other, !su_slot(u));
   u->other = other;
   return true;
}

/* A lock can outlive its step up to the next AMP trig. Find what the
 * destination pattern holds there, including locks absent in the old one. */
static void xr_recall_locks(Plugin *s) {
   int8_t a[MT_LOCKS];
   memset(a, -1, sizeof a);
   const MtPattern *p = &s->ui.pat[atomic_load(&s->ui.cur)];
   const int length = pat_length(p);
   int step = atomic_load(&s->ui.step);
   const uint64_t played = atomic_load(&s->lock_steps);
   for (int i = 0; step >= 0 && step < length && i < length; ++i) {
      if (i && !(played >> step & 1)) break;   /* no locks from a future step on the first pass */
      for (int id = 0; id < MT_LOCKS; ++id)
         if (a[id] < 0) a[id] = atomic_load(&p->lock[step][id]);
      if ((pat_mask(p, UI_AMP) >> step) & 1) break;
      step = step ? step-1 : length-1;
   }
   for (int id = 0; id < MT_LOCKS; ++id) {
      atomic_store(&s->ui.active[id], a[id]);
      atomic_store(&s->ui.live[id], -1);
   }
   atomic_store(&s->ui.rec_hold, -1);
   atomic_store(&s->relock, true);
}

static void xr_show_mod(Plugin *s) {
   const MtKnobs *k = knobs(s);
   for (int id = 0; id < NPARAM; ++id) atomic_store(&s->ui.mod[id], (float)atomic_load(&k->mod[id]));
}

static bool xr_switch(Super *u, uint8_t mode) {
   if (mode == atomic_load(&u->extended) || !xr_prepare(u)) return false;
   if (atomic_load(&u->extended) == XR_CHORUS) {
      atomic_store(&u->changing_ranges, true);
      xr_seed(u, NULL, 1);
   }
   SuOther *other = u->other;
   uint8_t image[MX_KIT_SIZE], kit = u->kit_at;
   memcpy(image, u->kit_now, sizeof image);
   memcpy(u->kit_now, other->image, sizeof image);
   memcpy(other->image, image, sizeof image);
   u->kit_at = other->kit;
   other->kit = kit;
   /* The editor, live recorder and SysEx all see the same active pattern.
    * Exchange the playing patterns last, without allocating on the audio thread. */
   int cur[SU_TRACKS];
   for (int t = 0; t < SU_TRACKS; ++t) cur[t] = atomic_load(&u->track[t]->ui.cur);
   for (int i = 1; i <= UI_PATTERNS; ++i) {
      if (i == UI_PATTERNS) atomic_store(&u->changing_ranges, true);
      for (int t = 0; t < SU_TRACKS; ++t) {
         Plugin *s = u->track[t];
         const int k = (cur[t] + i) % UI_PATTERNS;
         MtPattern *p = &s->ui.pat[k];
         other->speed[t][k] = atomic_exchange(&p->speed, other->speed[t][k]);
         for (int step = 0; step < UI_STEPS; ++step) {
            int8_t *row = other->lock[t][k][step];
            for (int id = 0; id < UI_LOCKS; ++id) {
               _Atomic int8_t *at = &p->lock[step][id];
               if (atomic_load_explicit(at, memory_order_relaxed) != row[id])
                  row[id] = atomic_exchange_explicit(at, row[id], memory_order_relaxed);
            }
         }
      }
   }
   atomic_store(&u->extended, mode);
   for (int t = 0; t < SU_TRACKS; ++t) {
      Plugin *s = u->track[t];
      su_select_machine(s, (int)lrint(su_value(u, SU_PER*t + SU_MACHINE)));
      xr_show_mod(s);
      xr_recall_locks(s);
   }
   atomic_store(&u->pat_told, 0);
   atomic_store(&u->pat_fresh, true);
   atomic_store(&u->scene_fresh, true);
   atomic_store(&u->joy_fresh, true);
   atomic_store(&u->changing_ranges, false);
   return true;
}
#endif
