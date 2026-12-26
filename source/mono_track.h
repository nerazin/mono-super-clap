/* mono_track.h - one whole Monomachine track, fixed-point core.
 *
 * A native C port of Monomachine OS 1.32B, written from its DSP56300 kernel
 * and its main-CPU code and checked sample for sample against that code in an
 * emulator. The signal flow is the kernel's, per 16-sample block:
 *
 *   pitch (glide, TUNE, master tune, word 30) -> machine -> EQ -> filter + DIST
 *   -> AMP (envelope, VOL, PAN) -> SRR -> ENS's chorus -> delay -> LEVEL -> out
 *
 * An FX machine (THRU, REVERB, CHORUS, DYNAMIX, RINGMOD, PHASER, FLANGER) takes
 * the track's input, `in`, as its INP A+B routing reads it; RINGMOD's EXT
 * carrier is `ext`.
 *
 * The filter envelope and the key tracking move the filter's two positions.
 * The machines, EQ, filter, AMP, SRR, chorus and delay are the cores in
 * cores/, each verified on its own; this file joins them and adds what only a
 * whole track has. mt_block runs the DSP side from the 52-word parameter block
 * the main CPU sends. The main CPU's side (knob slew, LFOs, notes) is mt_host.
 *
 * C99 and libm. SPDX-License-Identifier: GPL-3.0-only */
#ifndef MONO_TRACK_H
#define MONO_TRACK_H

#include <math.h>
#include <stdint.h>
#include <string.h>
#include <stddef.h>
#include "mono_ranges.h"
#include "cores/mono_core.h"
#include "cores/mono_delay.h"
#include "cores/mono_srr_chorus.h"
#include "cores/mono_fm.h"
#include "cores/mono_swave.h"
#include "cores/mono_gnd.h"
#include "cores/mono_phaser.h"
#include "cores/mono_flanger.h"
#include "cores/mono_dynamix.h"
#include "cores/mono_reverb.h"
#include "cores/mono_ringmod.h"
#include "cores/mono_chorus.h"
#include "cores/mono_vo6.h"
#include "cores/mono_dpro.h"   /* Mono Extra: SID and the DigiPRO machines (with cores/mono_sid.h) */

#define MT_FRAMES 16

enum { MT_SIN, MT_NOIS, MT_SAW, MT_PULS, MT_ENS, MT_STAT, MT_PAR, MT_DYN,
       MT_THRU, MT_REVERB, MT_CHORUS, MT_DYNAMIX, MT_RINGMOD, MT_PHASER, MT_FLANGER, MT_VO6,
       MT_SID, MT_WAVE, MT_BBOX, MT_DDRW, MT_DENS,
       MT_GND,   /* GND GND, the unit's machine 0: its audio routine (P:$100162) writes zeros, its init and trig are bare */
       MT_MACHINES };
#define MT_KNOBS_INIT(m) ((m) == MT_VO6 || (m) == MT_DDRW)   /* a synth machine whose init routine reads its knobs */
#define MT_FX(m) ((m) >= MT_THRU && (m) <= MT_FLANGER)   /* an FX machine: it processes the track's input */

/* The block words a track uses (Monomachine main CPU -> DSP). */
enum {
   W_ATK = 0, W_HOLD, W_DEC, W_REL, W_DIST, W_VOL, W_PAN, W_PORT,
   W_BASE = 8, W_WDTH, W_HPQ, W_LPQ, W_FATK, W_FDEC, W_BOFS, W_WOFS,
   W_EQF = 16, W_EQG, W_SRR, W_DTIM, W_DSND, W_DFB, W_DBAS, W_DWID,
   W_MATK = 24, W_MDEC, W_MSUS, W_MREL,   /* MULTI ENV, read on a kernel's first track (mono_six.h) */
   W_MPORT = 28,                          /* its PORT: the speed of the transpose's glide */
   W_PMOD = 30, W_LEVEL = 31, W_FTRIG = 32, W_MCMD = 33, W_TRN = 34, W_RECIP = 35, W_ROUTE = 37, W_MTUNE = 38,
   W_NOTE = 40, W_PITCH = 41, W_TICK = 42, W_SYN = 44, MT_WORDS = 52
};
#define MT_LP_KEY (1 << 9)    /* word 37: the low-pass follows the pitch */
#define MT_HP_KEY (1 << 11)   /* word 37: the high-pass follows the pitch */
#define MT_INP_AB 0xd0        /* word 37: the input is ADC A and B, through the aux buffer (bits 4, 6, 7) */

/* What each machine's audio routine leaves for the filter: the level word
 * X:$50b (the headroom in front of the clipper) and whether it is mono (X:$50f
 * set: the right EQ and filter are skipped and AMP takes the left for both). */
static const int32_t mt_headroom[MT_MACHINES] = {0x200000, 0x200000, 0x0a05bc, 0x19999a, 0x280000, 0x200000, 0x200000, 0x200000,
   0x200000, 0x200000, 0x200000, 0x200000, 0x200000, 0x200000, 0x200000, 0x19999a,
   0x200000, DP_WAVE_LEVEL, 0x200000, 0x200000, DP_DENS_LEVEL, 0x200000};   /* SID, BBOX, DDRW and GND leave the kernel's own $20 */
static const uint8_t mt_stereo[MT_MACHINES] = {0, 1, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0};

/* The next track's VO-6 init sees Y0 from the bus mix. PHASER's
 * allpass stores include seven low words from the last delay pass. */
typedef struct {
   int32_t vowel, y40, wet[7], dry[8];
} MtCarry;

typedef struct {
   int machine;
   MtCarry carry;
   MonoFm fm;
   MonoSwave sw;
   MonoGnd gnd;
   MonoPhaser phaser;
   MonoFlanger flanger;
   MonoDynamix dynamix;
   MonoReverb reverb;
   MonoRingmod ringmod;
   MonoChorus chorus;
   MonoVo6 vo6;
   MonoSid sid;
   MonoWave wave;
   MonoBbox bbox;
   MonoDdrw ddrw;
   MonoDens dens;               /* its chorus is ENS's, in sw */
   struct {
      int32_t x[0x58], y[0x58];   /* overlapping machine states on this track */
      int32_t pole;
      unsigned ram_at;            /* first DC coefficient needs a live sample from this DSP */
   } history;
   int32_t pitch;               /* the pitch index of the last block, X:(r6-$27): the next track's SID or WAVE can follow it */
   int32_t neighbour;           /* X:(r6-1), the track before's pitch index in this block; 0 on a kernel's first track and on a track alone */
   int init;                    /* an FX machine's init routine is still to run (it reads the SYN words) */
   int none;                    /* Mono Extra: no machine yet, as the kernel after power-on (its number 0 writes zeros) */
   int32_t in[2][MT_FRAMES];    /* an FX machine's input for the next block, and RINGMOD's EXT */
   int32_t ext[2][MT_FRAMES];
   MfPitch glide, trn;   /* the note's glide, and the transpose's (words 34 and 28) */
   int32_t fenv, fstage;        /* filter envelope: X:$5db, Y:$5db */
   MonoCore filter;
   MfAmp amp;
   MonoSrrChorus srr;
   MonoDelay delay;
   int32_t level;               /* LEVEL's gain at the end of the last block (Y:$5ff) */
   int32_t mono[MT_FRAMES];     /* the last block's (L + R) / 2, the kernel's 6xMONO buffer */
   int32_t yad[3];              /* Y:$ad..$af as another track's RINGMOD or FLANGER left them (zeros on a track alone) */
   int32_t fade;                /* Y:$4ff, the kernel's MULTI ENV: full on a track alone */
   const uint8_t *const *waves; /* the user's DigiPRO waveforms for DDRW and DENS (dp_bank_at), or NULL; kept across mt_reset */
   int wide;
   int16_t tracking[2];
} MonoTrack;

#include "mono_machine_state.h"

static int32_t mt_fdecay[129];  /* the filter envelope's fall per block (Y:$141a00) */

static void mt_range_tables(void) {
   for (int i = 0; i < 128; ++i) {
      for (int j = 0; j < 2; ++j) {
         const double hz = xr_ms(j ? 300 : 100,j ? 4000 : 1200,i);
         xr_form[j][i] = (int32_t)llround((1024 - 139 + 128*(log2(hz/220)-13.0/12.0))*8388608.0/0x614);
      }
      const double r = exp2(i/1524.0);
      xr_detune[0][i] = (int32_t)lround(4194304*r);
      xr_detune[1][i] = (int32_t)lround(4194304/r);
      if (i < 24 || i >= 104) {
         const int semi = i < 24 ? i/2 - 24 : (i-104)/2 + 13;
         xr_interval[0][i] = (int32_t)lround(2097152*exp2(-semi/12.0));
         xr_interval[1][i] = (int32_t)lround(2097152*exp2(semi/12.0));
      } else for (int j = 0; j < 2; ++j) xr_interval[j][i] = ms_interval[j][xr_ens_index(i)];
   }
   for (int k = 0; k < 128; ++k) {
      const double f = xr_ms(2,37694,k), c0 = 1-cos(f*6.283185307179586/88200), m = sqrt(2.0)-1;
      mf_dark[k] = (int32_t)lround((sqrt(c0*c0+2*c0*m)-c0)*8388608/m);
      xr_hp[k] = xr_hp_coef(k);
      xr_fast[k] = (int32_t)lround((1 - exp(-log(10.0)/(44.1*xr_ms(0.05,200,k)))) * 8388608);
      xr_slow[k] = (int32_t)lround((1 - exp(-log(10.0)/(44.1*xr_ms(2.5,2000,k)))) * 8388608);
      xr_makeup[k] = (int32_t)lround(32768 * pow(10,xr_gain_db(k)/20));
      xr_roll[k] = (int32_t)lround(8388608.0*16/(44.1*xr_ms(2000,2,k)));
      xr_mod[k] = (int32_t)lround(xr_ms(8,8000,k)*16777216/(44100*12));
      xr_sync[k] = k ? (int32_t)lround(pow(500.0,(k-1)/126.0)*4294967296.0/44100) : 0;
      xr_srr[k] = (int32_t)lround(44100.0*65536/xr_ms(44100,250,k));
      for (int j = 0; j < MR_LINES; ++j)
         mr_long[k][j] = (int32_t)lround(sqrt(0.5)*pow(10,-3.0*mr_delay[j]/(44.1*xr_reverb_ms(k)))*8388608);
      /* Retain the original upper half, including the infinite decay. */
      xr_decay[k] = xr_multi[k] = mf_decay[k];
      xr_fall[k] = mt_fdecay[k];
      if (k < 32) {
         const double x = k/32.0, c = -mf_decay[32]/8388608.0;
         xr_decay[k] = -(int32_t)lround(8388608*pow(c,pow(log(0.001)*16/(44.1*1.5*log(c)),1-x)));
         xr_multi[k] = -(int32_t)lround(8388608*pow(c,pow(log(0.001)*8/(44.1*1.5*log(c)),1-x)));
         xr_fall[k] = (int32_t)lround(mt_fdecay[32]*pow(0.25*8388608/mt_fdecay[32],1-x));
      }
   }
   xr_decay[128] = mf_decay[128];
   xr_fall[128] = mt_fdecay[128];
}

static void mt_tables(void) {
   mc_tables(); md_tables(); sr_tables(); mf_tables(); ms_tables(); mg_tables();
   mp_tables(); mfl_tables(); mx_tables(); mr_tables(); mq_tables(); mh_tables(); mv_tables(); dp_tables();
   for (int k = 0; k < 127; ++k) {   /* 1/64 x e^(-c k), to six decimals */
      const int64_t micro = (int64_t)floor(15625.0 * exp(-0.05647235686528125 * k) + 0.5);
      mt_fdecay[k] = (int32_t)((micro * 8388608 + 500000) / 1000000);
   }
   mt_fdecay[127] = 0;
   mt_fdecay[128] = 0x4000;
   mc_extended_tables();
   mt_range_tables();
}

/* The init routines of SID, WAVE, BBOX and DENS (DDRW's waits for its knobs). They set only some of their words: the
 * other words survive a change of machine. */
static void mt_dpro_init(MonoTrack *t) {
   switch (t->machine) {
   case MT_SID: sid_init(&t->sid); break;
   case MT_WAVE: dw_init(&t->wave); break;
   case MT_BBOX: db_init(&t->bbox); break;
   case MT_DENS: de_init(&t->dens); ms_init(&t->sw, MS_ENS); break;   /* the chorus's words as ENS's init sets them */
   default: break;
   }
}

/* A machine just assigned, its note at `word`. */
static void mt_reset(MonoTrack *t, int machine, int32_t word) {
   const uint8_t *const *waves = t->waves;
   memset(t, 0, sizeof *t);
   t->waves = waves;
   t->machine = machine;
   mono_core_reset(&t->filter);
   md_reset(&t->delay);
   sr_reset(&t->srr);
   mf_pitch_reset(&t->glide, word);
   mf_pitch_reset(&t->trn, 0);
   if (machine == MT_RINGMOD) t->history.pole = mt_initial_pole(t, 0);
   if (MT_FX(machine) || MT_KNOBS_INIT(machine)) t->init = 1;   /* VO-6's and DDRW's inits read their knobs too */
   else if (machine >= MT_SID) mt_dpro_init(t);
   else if (machine >= MT_STAT) mf_init(&t->fm, machine - MT_STAT);
   else if (machine >= MT_SAW) ms_init(&t->sw, machine - MT_SAW);
   else mg_init(&t->gnd, machine);
   t->amp.stage = 3;   /* idle, as after a note's release */
   t->fade = MC_ONE;
}

/* Mono Extra: the kernel's track at power-on. Its RAM is zeros: no machine yet
 * (number 0, which writes zeros), the pitch glide at 0, the AMP's stage 0, an
 * attack begun. The kit's machine comes with mt_assign, at the first trig. */
static void mt_power_on(MonoTrack *t, int machine) {
   mt_reset(t, machine, 0);
   t->none = 1;
   t->amp.stage = 0;
}

/* Another machine on a running track (P:$e5-$f6, on a block whose trig word has
 * bit 7 and whose word 36 names another machine): the machine's own init, and
 * the glide put at the note. The filter, AMP, SRR, the delay and LEVEL go on. */
static void mt_assign(MonoTrack *t, int machine, int32_t word) {
   /* At power-on the DSP's machine number is already GND GND. */
   if ((t->none ? MT_GND : t->machine) == machine) return;
   mt_store_machine(t);
   t->history.ram_at = 0;
   if (machine == MT_SAW || machine == MT_PULS || machine == MT_RINGMOD) {
      const int j = machine == MT_SAW ? 0x2e : machine == MT_PULS ? 0x33 : 0x13;
      t->history.pole = mt_initial_pole(t, t->history.x[j]);
   }
   t->machine = machine;
   t->none = 0;
   t->glide.now = mc_w(word) + (t->glide.now & 0xffffff);   /* X:(r6-$20) alone: the low word stays */
   t->init = MT_FX(machine) || MT_KNOBS_INIT(machine);
   if (machine >= MT_SID) {
      mt_load_machine(t);
      mt_dpro_init(t);
      if (machine == MT_DENS) memcpy(t->sw.delay, t->reverb.ram, sizeof t->sw.delay);
      return;
   }
   if (t->init) return;
   if (machine >= MT_STAT) mf_init(&t->fm, machine - MT_STAT);
   else if (machine >= MT_SAW) ms_init(&t->sw, machine - MT_SAW);
   else mg_init(&t->gnd, machine);
   mt_load_machine(t);
}

/* An FX machine's init routine, with the SYN words of its first block. */
static void mt_machine_init(MonoTrack *t, const int32_t *syn) {
   if (!t->init) return;
   t->init = 0;
   switch (t->machine) {
   case MT_REVERB: mr_assign(&t->reverb); break;
   case MT_CHORUS: mh_reset(&t->chorus, syn[0]); break;
   case MT_DYNAMIX: mx_reset(&t->dynamix); break;
   case MT_RINGMOD: mq_reset(&t->ringmod); break;
   case MT_PHASER: mp_reset(&t->phaser); break;
   case MT_FLANGER: mfl_reset(&t->flanger, syn[0]); break;
   default: break;   /* THRU has no state */
   }
   mt_load_fx(t);
}

/* An FX machine's audio routine: its SYN knobs as its core takes them. */
static void mt_fx(MonoTrack *t, const int32_t *syn, int32_t pitch, int32_t x[2][MT_FRAMES]) {
   const int32_t (*in)[MT_FRAMES] = (const int32_t (*)[MT_FRAMES])t->in;
   const int32_t six[7] = {syn[0], syn[1], syn[2], syn[3], syn[4], syn[5], syn[7]};   /* the 7th knob unused */
   mt_machine_init(t, syn);
   t->ringmod.wide = t->reverb.wide = t->dynamix.wide = t->chorus.wide = t->wide;
   t->phaser.wide = t->flanger.wide = t->wide;
   switch (t->machine) {
   case MT_REVERB: mr_block(&t->reverb, six, in, x); break;
   case MT_CHORUS: mh_block(&t->chorus, syn, in, x); break;
   case MT_DYNAMIX: mx_block(&t->dynamix, syn, in, x); break;
   case MT_PHASER:
      mp_block(&t->phaser, six, in, x);
      for (int c = 0; c < 2; ++c)
         memcpy(t->history.y + 0x1e + 8*c, t->carry.wet, sizeof t->carry.wet);
      break;
   case MT_FLANGER: mfl_block(&t->flanger, six, in, x); break;
   case MT_RINGMOD: {
      const int32_t ctl[MQ_CONTROLS] = {syn[0], syn[1], syn[3], syn[7]};
      mq_block(&t->ringmod, ctl, pitch, in, (const int32_t (*)[MT_FRAMES])t->ext, x);
      break;
   }
   default: {   /* THRU (P:$14764c): the input x INP^2 x 4 */
      const int32_t gain = mc_sat(mc_mpy(syn[7], syn[7]));
      for (int c = 0; c < 2; ++c)
         for (int i = 0; i < MT_FRAMES; ++i) x[c][i] = mc_sat(mc_shl(mc_mpy(in[c][i], gain), 2));
   }
   }
}

/* Only the private render block is scaled. No value used as an index is
 * allowed to escape its native table. */
static void mt_extended_words(int m, int32_t *w) {
   int32_t *s = w + W_SYN;
   if (!MT_FX(m) && m != MT_BBOX && m != MT_GND) s[7] = xr_tune(s[7]);
   if (MT_FX(m) && m != MT_THRU && m != MT_RINGMOD) s[3] = xr_full(s[3]);
   if (m == MT_CHORUS) {
      s[0] = xr_chorus_del(s[0]);
      s[5] = xr_full(s[5]);
   }
   if (m == MT_PHASER || m == MT_FLANGER) s[5] = xr_signed(s[5],XR_ONE);
   if (m == MT_FLANGER) s[0] = xr_flanger_del(s[0]);
   if (m == MT_RINGMOD || m == MT_NOIS) s[0] = xr_full(s[0]);
   if (m == MT_NOIS || m == MT_WAVE) s[1] = xr_full(s[1]);
   if (m == MT_ENS || m == MT_DENS) {
      s[5] = xr_full(s[5]);
      s[6] = 2*xr_full(s[6]);
   }
   if (m == MT_VO6) s[3] = xr_scale(s[3],8388608);
   w[W_DFB] = xr_dfb(w[W_DFB]);
   if (w[W_DSND] > XR_MID) w[W_DSND] = XR_MID + xr_signed(w[W_DSND],XR_MID-1);
   w[W_VOL] = xr_full(w[W_VOL]);
   w[W_LEVEL] = xr_full(w[W_LEVEL]);
}

/* ---- filter envelope and key tracking (P:$4ff-$56c) -------------------------- */

static void mt_filter_env(MonoTrack *t, const int32_t *w) {
   if (w[W_FTRIG] == 1) { t->fstage = 0; t->fenv = 0; }
   if (t->fstage == 0) {
      const mc_acc b = mc_w(t->fenv) + mc_w(t->wide && w[W_FATK]<65536 ? 8388608 : mf_attack[(w[W_FATK] >> 16) & 127]);
      if (b > mc_w(MC_ONE) + 0xffffff) t->fstage = 1;
      t->fenv = mc_sat(b);
      return;
   }
   /* the hold is always zero long here: straight on to the decay, in the same block */
   t->fstage = 2;
   const int k = mc_hi(mc_rnd((mc_w(w[W_FDEC]) + mc_w(0x7fff)) >> 16));
   const int32_t v = t->fenv - (t->wide ? xr_fall : mt_fdecay)[k < 0 ? 0 : k > 128 ? 128 : k];
   t->fenv = v < 0 ? 0 : v;
}

/* The signed square of (offset word - 1/2), x 4: the envelope depth of BOFS and WOFS. */
static int32_t mt_depth(int32_t ofs) {
   const mc_acc a = mc_w(ofs) + mc_w(-0x400000);
   const int32_t v = mc_sat(a), m = mc_sat(a < 0 ? -a : a);
   return mc_sat(mc_shl(mc_mpy(m, v), 2));
}

static void mt_positions_scaled(const int32_t *w, int32_t env, int32_t pitch, const int16_t *tracking, int32_t *hp, int32_t *lp) {
   const mc_acc base = mc_rnd(mc_mpy(w[W_BASE], 0x800) - mc_w(0x80));
   mc_acc a = mc_mpy(mc_sat(mc_mpy(env, mt_depth(w[W_BOFS]))), 0x700) + base;
   if (a >= mc_w(0x700)) a = mc_w(0x700);
   *hp = mc_hi(a);
   const mc_acc key = mc_mpy(pitch, 0x080000);   /* pitch / 16: 128 positions per octave, so 1:1 */
   if (w[W_ROUTE] & MT_HP_KEY) *hp = mc_hi(a + (tracking ? key*tracking[0]/100 : key));
   if (w[W_ROUTE] & MT_LP_KEY) a += tracking ? key*tracking[1]/100 : key;
   a += mc_mpy(w[W_WDTH], 0x800);
   mc_acc b = a + mc_mpy(mc_sat(mc_mpy(env, mt_depth(w[W_WOFS]))), 0x700);
   if (b < 0) b = 0;
   *lp = mc_hi(b);
}

static void mt_positions(const int32_t *w, int32_t env, int32_t pitch, int32_t *hp, int32_t *lp) {
   mt_positions_scaled(w, env, pitch, NULL, hp, lp);
}

/* What an FX machine's block leaves in Y:$6d..$6f and Y:$ad..$af, for AMP's low
 * words; NULL where it leaves them alone. */
static void mt_fx_low(const MonoTrack *t, const int32_t **l, const int32_t **r) {
   *l = *r = NULL;
   switch (t->machine) {
   case MT_REVERB: *l = t->reverb.y6d; break;
   case MT_CHORUS: *l = t->chorus.y6d; break;
   case MT_DYNAMIX: *l = t->dynamix.y6d; break;
   case MT_RINGMOD: *l = t->ringmod.y6d; *r = t->ringmod.yad; break;
   case MT_FLANGER: *r = t->flanger.yad; break;
   default: break;
   }
}

/* ---- EQ, filter, DIST: as mono_core_block, at the given positions -------------
 * low[c]: what Y:$6d.. / Y:$ad.. hold when AMP reads them as the low half of
 * the filter's 48-bit output, which moves AMP's product by up to an LSB. The
 * first three are the last block's delay pass and zeros, or what the machine
 * left there (l6d, lad). */
static void mt_filter(MonoTrack *t, const int32_t *w, int32_t hp_target, int32_t lp_target,
                      int32_t io[2][MT_FRAMES], int32_t low[2][MT_FRAMES], const int32_t *l6d, const int32_t *lad) {
   MonoCore *m = &t->filter;
   McBlock k;
   /* Keep the resonator running in bypass so the next move has current state. */
   k.bypass_hp = t->wide && w[W_BASE] < 256 && !(w[W_ROUTE] & MT_HP_KEY);
   if (t->wide) mc_xeq(w[W_EQF], w[W_EQG], k.eq);
   else mc_eq(w[W_EQF], w[W_EQG], k.eq);
   mc_acc a = mc_shl(mc_w(w[W_DIST]), 1);
   const int32_t drive = mc_drive[mc_sat(a) >> 15];
   a -= mc_w(0x800000);
   if (a < 0) a = 0;
   const int32_t over = mc_sat(a);
   const int32_t headroom = t->none ? 0 : mt_headroom[t->machine];   /* X:(r6-$1d), which an assign sets: zero until the first, so the first note's block ramps up from nothing */
   const int32_t post = mc_sat(mc_mpy(0x7deccd, mc_sat(mc_mpy(over, over))) + mc_w(0x021333));
   const int32_t comp = mc_sat(mc_mpy(mc_comp[over >> 15], headroom));
   k.clip_gain = mc_sat(mc_mpy(mc_div(mc_w(0x080000), headroom), post));

   mc_resonator(&m->lp, lp_target, w[W_LPQ], -22938, drive, &k.lp);
   mc_resonator(&m->hp, hp_target, w[W_HPQ], -9830, -1, &k.hp);

   const int32_t sixteenth = 0x080000;
   const int32_t f = mc_pole[lp_target > 0x6a3 ? 0x6a3 : lp_target];
   const mc_acc g = mc_mpy(comp, f);
   mc_ramp(k.smooth_f, 16, m->smooth_f, f - m->smooth_f, sixteenth);
   mc_ramp(k.smooth_g, 16, m->smooth_g, mc_sat(g - mc_w(m->smooth_g)), sixteenth);
   m->smooth_f = f;
   m->smooth_g = mc_sat(g);

   const int32_t tp = mc_pole[(hp_target > 0x63f ? 0x63f : hp_target < 0 ? 0 : hp_target) + 128];
   a = (2 * mc_w(MC_ONE) - mc_w(tp)) >> 1;
   mc_ramp(k.dc_c, 16, m->dc_c, mc_sat(a - mc_w(m->dc_c)), sixteenth);
   mc_ramp(k.dc_t, 16, m->dc_t, tp - m->dc_t, sixteenth);
   m->dc_c = mc_sat(a);
   m->dc_t = tp;

   const int32_t *y = l6d ? l6d : t->delay.y62 + 11;     /* Y:$6d..$6f: the machine's, or the last block's delay pass (Y:$62..) */
   /* A rate of 1/4 or more cannot fall far enough in one block for
    * the delay write to reach X:$a1, even at the last interpolation. */
   const int slow = !t->wide && t->delay.rate < md_w(1) / 4;
   int32_t u[12];
   mc_channel(&m->ch[0], &k, io[0], u, slow ? t->delay.eq : NULL, 0);
   low[0][0] = y[0]; low[0][1] = y[1]; low[0][2] = y[2]; low[0][3] = comp;
   memcpy(&low[0][4], u, sizeof u);
   if (t->none || mt_stereo[t->machine]) {   /* the mono flag is an assign's too */
      mc_channel(&m->ch[1], &k, io[1], u, t->delay.right, 1);
      for (int k = 0; k < 3; ++k) low[1][k] = lad ? lad[k] : t->yad[k];
      low[1][3] = k.clip_gain;
      memcpy(&low[1][4], u, sizeof u);
   } else {
      mc_mono_right(&m->ch[1], &k, t->delay.right);
      memcpy(io[1], io[0], sizeof io[0]);
      memcpy(low[1], low[0], sizeof low[0]);
      /* The kernel skips the right channel's stages (P:$5aa, $5e9, $6c3, $78f, $834) but still saves "its" state, from
       * the registers the left pass left: the right channel's EQ, interpolator, resonators and decimator take the
       * left one's state. It matters when a stereo machine follows on the track. The right smoother and DC states advance independently. */
      McChannel *l = &m->ch[0], *r = &m->ch[1];
      memcpy(r->eq_in, l->eq_in, sizeof l->eq_in); memcpy(r->eq_ap, l->eq_ap, sizeof l->eq_ap);
      memcpy(r->up, l->up, sizeof l->up); memcpy(r->hp_in, l->hp_in, sizeof l->hp_in);
      memcpy(r->down, l->down, sizeof l->down);
      /* Reading the mono flag into X0 overwrites two pending stores. */
      r->eq_ap[1] = r->hp_in[0] = 1;
      r->lp_a = l->lp_a; r->lp_b = l->lp_b; r->hp_a = l->hp_a; r->hp_b = l->hp_b;
   }
}

/* ---- one block ----------------------------------------------------------------- */

/* w: the 52 block words. out: the track after LEVEL, the words the kernel
 * stores at Y:$0.. (each limited to 24 bits). */
static void mt_block(MonoTrack *t, const int32_t *w, int32_t out[2][MT_FRAMES]) {
   const int trig = w[W_NOTE] & 0x80, m = t->machine;
   const int32_t *syn = w + W_SYN;
   /* X:$1, the pitch's +-2 semitones: the 8th SYN knob (TUNE), or 64 when the
    * track reads the aux buffer or a bus (P:$11b; an FX machine's 8th knob is INP) */
   const int32_t tune = w[W_ROUTE] & 0x18 ? 0x400000 : syn[7];
   const int32_t pitch = mf_pitch(&t->glide, &t->trn, w[W_PITCH], tune, w[W_PORT], w[W_TICK], w[W_PMOD], w[W_MTUNE], w[W_TRN], w[W_MPORT]);

   t->pitch = pitch;

   t->fm.wide = t->sw.wide = t->vo6.wide = t->sid.wide = t->wave.wide = t->bbox.wide = t->ddrw.wide = t->dens.wide = t->wide;
   t->delay.wide = t->amp.wide = t->wide;
   /* the machine */
   int32_t x[2][MT_FRAMES];
   if (!t->none && m == MT_PAR) t->carry.y40 = dp_sx(mc_lo(t->fm.op[1].phase));
   if (t->none) memset(x, 0, sizeof x);
   else if (MT_FX(m)) mt_fx(t, syn, pitch, x);
   else if (m == MT_VO6) {
      if (t->init) {
         mv_init(&t->vo6, syn);
         mt_load_vo6(t);
         if (t->wide) for (int j = 0; j < 2; ++j) t->vo6.f[j] = xr_form[j][xr_round(syn[j])];
         t->vo6.wide = t->wide;
         t->init = 0;
      }
      mv_block(&t->vo6, syn, ms_freq(pitch), t->amp.level, trig, x[0]);
   }
   else if (m == MT_GND) memset(x, 0, sizeof x);
   else if (m >= MT_SID) switch (m) {   /* the trig routine first (P:$ff), then the audio routine */
   case MT_SID: if (trig) sid_trig(&t->sid, syn); sid_block(&t->sid, syn, ms_freq(pitch), t->neighbour, w[39], x[0]); break;
   case MT_WAVE: if (trig) dw_trig(&t->wave, syn); dw_block(&t->wave, syn, ms_freq(pitch), t->neighbour, w[39], x[0]); break;
   case MT_BBOX: if (trig) db_trig(&t->bbox, syn, w[W_PITCH]); db_block(&t->bbox, syn, w[W_PMOD], x[0]); break;   /* its own pitch: the note at the trig, and word 30 */
   case MT_DDRW: if (t->init) { dd_init(&t->ddrw, syn); t->init = 0; } t->ddrw.user = t->waves; dd_block(&t->ddrw, syn, ms_freq(pitch), w[W_TICK], x[0]); break;
   default: t->dens.user = t->waves; de_block(&t->dens, syn, ms_freq(pitch), t->delay.send_tail, x[0]); break;
   }
   else if (m >= MT_STAT) mf_block(&t->fm, syn, pitch, trig, x[0]);
   else if (m >= MT_SAW) {
      t->sw.initial_pole = t->history.pole;
      ms_block(&t->sw, syn, pitch, trig, x[0]);
   }
   else mg_block(&t->gnd, syn, pitch, x);
   if (!mt_stereo[m] && m >= MT_SAW) memcpy(x[1], x[0], sizeof x[0]);

   /* The mono clipper sees whatever the synth wrote on top of the
    * previous delay pass. All offsets are from X:$ac. */
   if (!t->none) {
      int32_t *r = t->delay.right;
      switch (m) {
      case MT_SAW: case MT_PULS: t->carry.y40 = dp_sx(mc_lo(t->sw.sub_inc[1])); break;
      case MT_REVERB: t->carry.y40 = t->reverb.y40; break;
      case MT_CHORUS: t->carry.y40 = t->chorus.y40; break;
      case MT_DYNAMIX: t->carry.y40 = t->dynamix.y40; break;
      case MT_RINGMOD: t->carry.y40 = t->ringmod.y40; break;
      case MT_FLANGER: t->carry.y40 = t->flanger.y40; break;
      case MT_SID: t->carry.y40 = t->sid.y40; break;
      default: break;
      }
      if (m == MT_SAW || m == MT_ENS) {
         const size_t size = (m == MT_SAW ? 5 : 4) * sizeof *r;
         memcpy(r + (0xc0 - 0xac), t->sw.periods, size);
         memcpy(r + (0xc8 - 0xac), t->sw.previous, size);
      } else if (m == MT_SID) memcpy(r, t->sid.phases, sizeof t->sid.phases);
      else if (m == MT_DDRW) memcpy(r, t->ddrw.samples, sizeof t->ddrw.samples);
      else if (m == MT_DENS) memcpy(r, t->dens.samples, sizeof t->dens.samples);
   }

   /* Only very slow delay writes reach the start of the dry right
    * buffer. DDRW and DENS write just the left channel. Their last
    * half-band state precedes the previous track's dry samples. */
   if (m == MT_DDRW || m == MT_DENS) {
      t->delay.right[0xd7 - 0xac] = m == MT_DDRW ? t->ddrw.y[0x36] : t->dens.y[0x40];
   } else memcpy(t->carry.dry, x[1], sizeof t->carry.dry);
   if (!mt_stereo[m]) memcpy(t->delay.right + (0xd8 - 0xac), t->carry.dry, sizeof t->carry.dry);

   /* filter envelope, key tracking, EQ, filter, DIST */
   mt_filter_env(t, w);
   int32_t hp, lp, low[2][MT_FRAMES];
   const int32_t *l6d = NULL, *lad = NULL;
   if (MT_FX(m) && !t->none) mt_fx_low(t, &l6d, &lad);
   if (m == MT_SID && !t->none) l6d = t->sid.y6d;   /* SID's samples lie over Y:$6d.. */
   if (t->wide) mt_positions_scaled(w, t->fenv, pitch, t->tracking, &hp, &lp);
   else mt_positions(w, t->fenv, pitch, &hp, &lp);
   mt_filter(t, w, hp, lp, x, low, l6d, lad);

   /* AMP */
   int32_t g[2][MT_FRAMES], y[2][MT_FRAMES];
   mf_amp(&t->amp, w[W_NOTE] & 0x7f, w, w[W_RECIP], g);
   for (int c = 0; c < 2; ++c)
      for (int i = 0; i < MT_FRAMES; ++i) y[c][i] = mf_apply(g[c][i], mf_long(x[c][i], (uint32_t)low[c][i]));

   /* SRR, then ENS's chorus (its hook, P:$97c) */
   if (t->wide) sr_extended(&t->srr, w[W_SRR], y);
   else sr_srr(&t->srr, w[W_SRR], y);
   if ((m == MT_ENS || m == MT_DENS) && !t->none) {
      int32_t pan[2];
      if (t->wide) {
         const int pos = 1024 + xr_signed(w[W_PAN], 1024);
         pan[0] = ms_sine[pos];
         pan[1] = ms_sine[pos + 2048];
      } else ms_pan(w[W_PAN], pan);
      /* ENS and DENS put the first chorus tap over the SRR positions
       * at X:$80. A slow delay write can still read part of that tap. */
      ms_chorus(&t->sw, syn, pan, y, t->srr.mem + 0x80);
   }

   /* delay */
   const int32_t dl[MD_CONTROLS] = {w[W_DTIM], w[W_DFB], w[W_DBAS], w[W_DWID], w[W_DSND]};
   int32_t wet[2][MT_FRAMES];
   md_block(&t->delay, dl, (uint32_t)w[W_TICK], (const int32_t (*)[MT_FRAMES])y, wet, t->srr.mem + 0x80);
   t->carry.vowel = wet[1][0];
   for (int j = 0; j < 7; ++j) t->carry.wet[j] = wet[!(j & 1)][8 + j/2];

   /* LEVEL (P:$b1e): LEVEL^2 x MULTI ENV^2, ramped over the block; it scales
    * the echoes too. */
   const int32_t lv = mc_sat(mc_mpy(w[W_LEVEL], w[W_LEVEL])), fade = mc_sat(mc_mpy(t->fade, t->fade));
   const mc_acc to = t->wide && w[W_LEVEL] == XR_ONE ? mc_w(t->fade == MC_ONE ? MC_ONE : fade) : mc_mpy(fade, lv);
   const int32_t old = t->level, delta = mc_sat(to - mc_w(old));
   t->level = mc_sat(to);
   mc_acc ga = mc_w(old), gb = mc_w(old) + mc_mpy(0x080000, delta);
   int32_t gain[MT_FRAMES];
   for (int i = 0; i < 8; ++i) {
      gain[2 * i] = mc_sat(ga);
      gain[2 * i + 1] = mc_sat(gb);
      ga += mc_mpy(0x100000, delta);
      gb += mc_mpy(0x100000, delta);
   }
   for (int i = 0; i < MT_FRAMES; ++i) {
      const int32_t scale = t->wide && gain[i] == MC_ONE ? 8388608 : gain[i];
      const mc_acc l = mc_mpy(y[0][i], scale) + mc_mpy(scale, wet[0][i]);
      const mc_acc r = mc_mpy(y[1][i], scale) + mc_mpy(scale, wet[1][i]);
      out[0][i] = mc_sat(l);
      out[1][i] = mc_sat(r);
      t->mono[i] = mc_sat((l + r) >> 1);   /* P:$b45: halved before the limiter, so it is not the outputs' mean */
   }
}

#include "mono_track_host.h"

#endif
