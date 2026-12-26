/* Mono Super. Included by mono_track.h. SPDX-License-Identifier: GPL-3.0-only
 *
 * The synths and effects have different views of the same track memory.
 * Keep the running algorithm in its native representation. At a change,
 * write back only the locations it owned and seed the fields that the
 * incoming machine reads before writing. A stateless machine can thus
 * sit between two uses of a word without losing it. Offsets are relative
 * to the track's note word. These are transient DSP states, never presets.
 */
#ifndef MONO_MACHINE_STATE_H
#define MONO_MACHINE_STATE_H

static void mt_pair(int32_t *hi, int32_t *lo, mc_acc v) {
   *hi = mc_hi(v);
   *lo = dp_sx(mc_lo(v));
}

static void mt_y_pair(int32_t *p, mc_acc v) {
   mt_pair(p, p + 1, v);
}

static void mt_store_fm(const MonoFm *f, int32_t *y) {
   const int par = f->machine == MF_PAR, dyn = f->machine == MF_DYN;
   const int car = par ? 0x1c : dyn ? 0x18 : 0x16;
   for (int i = 0; i < (par ? 3 : 1); ++i) {
      mt_y_pair(y + 0x10 + 4*i, f->op[i].phase);
      mt_y_pair(y + 0x12 + 4*i, f->op[i].inc);
   }
   mt_y_pair(y + car, f->car.phase);
   mt_y_pair(y + car + 2, f->car.inc);
   if (par) {
      for (int i = 0; i < 3; ++i) {
         y[0x20+i] = f->diff[i];
         y[0x2c+i] = f->lp[i];
         y[0x2f+i] = f->fb[i];
         y[0x32+i] = f->env[i];
      }
   } else {
      mt_y_pair(y + 0x14, f->fbo.phase);
      if (dyn) y[0x16] = y[0x17] = 0;
      y[car+4] = f->diff[0];
      y[car+5] = f->diff[1];
      mt_y_pair(y + car + 6, f->fbo.fb);
      y[car+8] = f->fb[0];
      y[car+18] = f->lp[0];
      y[car+19] = f->lp[1];
      if (dyn) {
         y[0x2c] = f->env[1];
         y[0x2d] = f->env[0];
         y[0x2e] = f->env[2];
      } else y[0x2a] = f->env[0];
   }
   const MfDecim *d = &f->dec;
   const int32_t dec[] = {d->xe, d->xo, d->v0, d->v1, d->ya, d->yb, d->yc, d->yd, f->mod};
   memcpy(y + (par ? 0x23 : car+9), dec, sizeof dec);
}

static void mt_store_swave(const MonoSwave *s, int32_t *x, int32_t *y) {
   if (s->machine == MS_ENS) {
      y[0x1a] = 0x58 + s->slot;
      for (int i = 0; i < 4; ++i) {
         y[0x1b+i] = 0x80 + s->amp[i];
         y[0x1f+i] = 0xc0 + s->list[i];
         mt_pair(x+0x23+i, y+0x23+i, s->edge[i]);
         mt_pair(x+0x2a+i, y+0x2a+i, s->freq[i]);
      }
      x[0x27] = s->dc;
      y[0x28] = s->dc_in;
      x[0x29] = s->integ;
      y[0x29] = x[0x2e] = 0;
      y[0x2e] = s->leak;
      return;
   }
   const int saw = s->machine == MS_SAW;
   for (int i = 0; i < 2; ++i) {
      const int j = (saw ? 0x0c : 0x2d) + 3*i;
      mt_pair(x+j, y+j, s->sub_inc[i]);
      mt_pair(x+j+1, y+j+1, s->sub_phase[i]);
   }
   if (saw) {
      for (int i = 0; i < 5; ++i) {
         mt_pair(x+0x18+i, y+0x18+i, s->edge[i]);
         mt_pair(x+0x22+i, y+0x22+i, s->freq[i]);
      }
      x[0x1d] = s->dc;
      y[0x1e] = s->dc_in;
      x[0x1f] = s->integ;
      y[0x1d] = y[0x1f] = y[0x20] = y[0x21] = 0;
      y[0x2d] = 0x80 + s->amp[0];
      x[0x2e] = s->dc_index;
      y[0x2e] = s->leak;
   } else {
      for (int i = 0; i < 3; ++i) {
         mt_pair(x+0x16+i, y+0x16+i, s->edge[i]);
         y[0x1a+i] = 0x80 + s->amp[i];
         y[0x1d+i] = 0x80 + s->list[i];
      }
      y[0x19] = 0x58 + s->slot;
      y[0x24] = s->dc_in;
      x[0x33] = s->dc_index;
      y[0x34] = s->pw_sweep;
      y[0x26] = s->pulse_width; y[0x2f] = s->sub_level;
      for (int i = 0; i < 6; ++i) mt_pair(x+0x27+i, y+0x27+i, s->interval[i]);
   }
}

static void mt_store_vo6(const MonoVo6 *v, int32_t *x, int32_t *y) {
   mt_pair(x+0x0c, y+0x0c, v->phase);
   y[0x0d] = 0x58 + v->osc.slot;
   mt_pair(x+0x10, y+0x10, v->lev_b);
   mt_pair(x+0x12, y+0x12, v->lev_a);
   for (int c = 0; c < 2; ++c) {
      int32_t *p = c ? y : x;
      for (int k = 0; k < 4; ++k)
         for (int i = 0; i < 2; ++i) {
            p[0x14 + 2*k + i] = v->res[c][k][i];
            p[0x29 + 2*k + i] = v->ramp[c][k][i];
         }
   }
   x[0x1d] = v->nf_x[1];
   y[0x1c] = v->nf_y[0]; y[0x1d] = v->nf_y[1];
   y[0x1e] = dp_sx(v->noise[1]);
   y[0x1f] = v->c_level; y[0x20] = v->c_hold; y[0x21] = v->c_dec;
   y[0x0f] = 0x100;
   y[0x23] = v->v_level; y[0x24] = v->v_atk; y[0x25] = v->v_count;
   y[0x26] = v->g_last; x[0x26] = v->e_last;
   y[0x28] = v->flag;
   y[0x31] = v->f[2];
   memcpy(x+0x34, v->of_x, sizeof v->of_x);
   memcpy(y+0x34, v->of_y, sizeof v->of_y);
}

static void mt_store_ringmod(const MonoRingmod *q, int32_t *x, int32_t *y) {
   mt_pair(x+0x10, y+0x10, q->inc);
   mt_pair(x+0x12, y+0x12, q->freq);
   x[0x11] = 0x80 + q->half;
   x[0x13] = q->dc_index;
   y[0x0c] = q->square; y[0x0d] = q->shaped;
   y[0x0f] = dp_sx(mc_lo(q->phase));
   y[0x13] = q->shape_coef;
   y[0x57] = q->dc_in;
   memset(y + 0x24, 0, 0x10 * sizeof *y);
   for (int pass = 0; pass < 2; ++pass)
      for (int k = 0; k < 4; ++k)
         for (int c = 0; c < 2; ++c) {
            const int j = (pass ? 0x14 : 0x34) + 4*k + 2*(1-c);
            const int32_t *p = q->ap[pass][c][k];
            for (int i = 0; i < 2; ++i) {
               x[j+i] = p[(k & 1 ? 0 : 2) + i];
               y[j+i] = p[(k & 1 ? 2 : 0) + i];
            }
         }
   for (int i = 0; i < 7; ++i)
      for (int c = 0; c < 2; ++c) x[0x24 + 2*i+c] = q->delay7[c][i];
   memset(x + 0x32, 0, 2 * sizeof *x);
}

/* The reverb, two modulated delays and ensemble use the same external
 * storage on a track. The first 16k words belong to this track alone. */
static void mt_store_machine(MonoTrack *t) {
   int32_t *x = t->history.x, *y = t->history.y;
   const int m = t->machine;
   if (t->none || t->init) return;
   const int base = 0x114000 + t->delay.slot * 0x4000;
   switch (m) {
   case MT_SIN:
      mt_pair(x+0x10, y+0x10, t->gnd.phase);
      mt_pair(x+0x12, y+0x12, t->gnd.step);
      break;
   case MT_NOIS:
      y[0x10] = dp_sx(t->gnd.noise[0]);
      for (int k = 0; k < 3; ++k) {
         x[0x14-k] = t->gnd.in[2*k];   y[0x14-k] = t->gnd.in[2*k+1];
         x[0x17-k] = t->gnd.pink[2*k]; y[0x17-k] = t->gnd.pink[2*k+1];
      }
      x[0x18] = t->gnd.red[0]; y[0x18] = t->gnd.red[1];
      break;
   case MT_STAT: case MT_PAR: case MT_DYN: mt_store_fm(&t->fm, y); break;
   case MT_SAW: case MT_PULS: case MT_ENS: mt_store_swave(&t->sw, x, y); break;
   case MT_VO6: mt_store_vo6(&t->vo6, x, y); break;
   case MT_SID: memcpy(y, t->sid.y, sizeof t->sid.y); break;
   case MT_WAVE: memcpy(y, t->wave.y, sizeof t->wave.y); break;
   case MT_BBOX: memcpy(y, t->bbox.y, sizeof t->bbox.y); break;
   case MT_DDRW:
      memcpy(x, t->ddrw.x, sizeof t->ddrw.x);
      memcpy(y, t->ddrw.y, sizeof t->ddrw.y);
      break;
   case MT_DENS:
      memcpy(x, t->dens.x, sizeof t->dens.x);
      memcpy(y, t->dens.y, sizeof t->dens.y);
      break;
   case MT_PHASER: {
      const MonoPhaser *p = &t->phaser;
      x[0x11] = p->lfo_sin; x[0x12] = p->lfo_cos;
      mt_pair(x+0x18, y+0x18, p->center);
      mt_pair(x+0x19, y+0x19, p->depth);
      y[0x13] = p->feedback;
      y[0x1a] = p->span; y[0x1b] = p->width;
      y[0x1c] = p->rot_cos; y[0x1d] = p->rot_sin;
      for (int c = 0; c < 2; ++c) {
         memcpy(x + 0x1e + 8*c, p->ap[c], sizeof p->ap[c]);
         x[0x25+8*c] = y[0x25+8*c] = 0;
      }
      break;
   }
   case MT_CHORUS: {
      const MonoChorus *h = &t->chorus;
      x[0x11] = h->lfo_sin; x[0x12] = h->lfo_cos;
      /* Extended Ranges has longer rings. Fold the last 2,048 samples
       * of each one back into the hardware layout at a change. */
      for (int c = 0; c < 2; ++c)
         for (int j = h->pos; j < h->pos + 2048; ++j)
            t->reverb.ram[c*2048 + (j & 2047)] = h->ring[c][(j - 2048) & MH_MASK];
      y[0x10] = base + (h->pos & 2047);
      y[0x1b] = MS_ADDR;
      mt_pair(x+0x1d, y+0x1d, h->delay);
      y[0x1e] = h->lp[0]; y[0x1f] = h->lp[1];
      y[0x20] = h->gate;
      y[0x21] = h->blocks;
      mt_pair(x+0x22, y+0x22, h->depth);
      y[0x23] = h->span; y[0x24] = h->width; y[0x25] = h->rot_cos; y[0x26] = h->rot_sin;
      break;
   }
   case MT_FLANGER: {
      const MonoFlanger *f = &t->flanger;
      x[0x11] = f->lfo_sin; x[0x12] = f->lfo_cos;
      memcpy(t->reverb.ram, f->ring, sizeof f->ring);
      y[0x10] = base + f->pos;
      mt_pair(x+0x1d, y+0x1d, f->delay);
      y[0x13] = 0; y[0x20] = f->gate;
      y[0x21] = f->blocks;
      mt_pair(x+0x22, y+0x22, f->depth);
      y[0x23] = f->span; y[0x24] = f->width; y[0x25] = f->rot_cos; y[0x26] = f->rot_sin;
      break;
   }
   case MT_DYNAMIX:
      x[0x11] = t->dynamix.target;
      mt_pair(x+0x15, y+0x15, t->dynamix.power);
      y[0x10] = 0x20c5;
      y[0x12] = y[0x13] = 0;
      break;
   case MT_RINGMOD: mt_store_ringmod(&t->ringmod, x, y); break;
   case MT_REVERB: {
      const MonoReverb *v = &t->reverb;
      for (int i = 0; i < 2; ++i) {
         mt_y_pair(y+0x14+2*i, v->lp[i]);
         mt_y_pair(y+0x18+2*i, v->hp[i]);
         y[0x1c+i] = v->hp_in[i];
      }
      y[0x12] = 0x14562c + 6*v->decay_row;
      y[0x13] = 0x1457ac + 6*v->damp_row;
      y[0x25] = v->hold_time;
      y[0x1e] = v->env; y[0x1f] = v->peak; y[0x20] = v->hold; y[0x21] = v->gain;
      for (int i = 0; i < MR_LINES; ++i) mt_pair(y+0x26+i, y+0x2c+i, v->damp[i]);
      for (int i = 0; i < MR_DIFFUSERS; ++i) x[0x3f+i] = v->diff_last[i];
      y[0x34] = base + 0x1000 + v->rd[1];
      y[0x35] = base + 0x2000 + v->rd[2];
      break;
   }
   default: break;
   }
   if (m == MT_ENS || m == MT_DENS) {
      memcpy(t->reverb.ram, t->sw.delay, sizeof t->sw.delay);
      x[0x30] = t->sw.lfo[0]; y[0x34] = t->sw.count;
   }
}

/* A change may leave a sample in a slot normally used as a table
 * index. Never use an inherited word as an unchecked C subscript. */
static int32_t mt_initial_pole(MonoTrack *t, int32_t index) {
   /* A few of the adjoining curves can be selected on the first
    * block. They are the same generated tables the filter uses. */
   const unsigned at = (0x1435c6u + (uint32_t)index) & 0xffffffu;
   if (at >= 0x114000 && at < 0x138000) {
      /* Wait for the track's turn. A track earlier in this same
       * block may be about to write the sample we need. */
      t->history.ram_at = at;
      return 0;
   }
   if (at - 0x143546u < MC_FREQS) return mc_pole[at - 0x143546];
   if (at - 0x142818u < MC_RAD_LOW + 1600) return mc_rad_table[at - 0x142818];
   if (at - 0x142158u < MC_FREQS) return mc_sin[at - 0x142158];
   if (at - 0x141a98u < MC_FREQS) return mc_cos[at - 0x141a98];
   if (at - 0x143c06u < 256) return mc_drive[at - 0x143c06];
   if (at - 0x143f95u < MC_EQ_FREQS) return mc_eq_width[at - 0x143f95];
   if (at - 0x144446u < 128) return mc_eq_cut[at - 0x144446];
   if (at - 0x1444c6u < 128) return mc_eq_dry[at - 0x1444c6];
   if (at - 0x144546u < 128) return mc_eq_ap[at - 0x144546];
   if (at - 0x1445c6u < 256) return dp_sx(mx_log[at - 0x1445c6]);
   if (at - 0x1447c6u < 256) return mc_comp[at - 0x1447c6];
   if (at - 0x144ac7u < 128) return mr_coef[at - 0x144ac7];
   if (at - 0x14562cu < 64 * MR_LINES) {
      const unsigned i = at - 0x14562cu;
      return mr_dec[i / MR_LINES][i % MR_LINES];
   }
   if (at - 0x1457b2u < 64 * MR_LINES) {
      const unsigned i = at - 0x1457b2u;
      return mr_damp[i / MR_LINES][i % MR_LINES];
   }
   if (at - 0x1001d1u < 4 * MV_GAINS) {
      const unsigned i = at - 0x1001d1u;
      return mv_gain[i / MV_GAINS][i % MV_GAINS];
   }
   if (at - DP_ROM < DP_ROM_WORDS) return dp_rom_at(at);
   if (at - DP_BANK < 64 * 2048) return dp_bank_at(t->waves, at);
   if (at - 0x140000u < 2048) return ms_exp[at - 0x140000];
   if (at - 0x14a000u < 8192) return ms_sine[at - 0x14a000];
   /* A stale index can even select an instruction or unrelated RAM.
    * There is no firmware image here. Treat unmapped reads as zero. */
   return 0;
}

static void mt_load_machine(MonoTrack *t) {
   const int32_t *x = t->history.x, *y = t->history.y;
   const int m = t->machine;
   switch (m) {
   case MT_SIN:
      t->gnd.step = mg_long(x[0x12], y[0x12]);
      break;
   case MT_NOIS:
      for (int k = 0; k < 3; ++k) {
         t->gnd.in[2*k] = x[0x14-k];   t->gnd.in[2*k+1] = y[0x14-k];
         t->gnd.pink[2*k] = x[0x17-k]; t->gnd.pink[2*k+1] = y[0x17-k];
      }
      t->gnd.red[0] = x[0x18]; t->gnd.red[1] = y[0x18];
      break;
   case MT_SAW: case MT_PULS: {
      MonoSwave *s = &t->sw;
      for (int i = 0; i < 2; ++i) {
         const int j = (m == MT_SAW ? 0x0c : 0x2d) + 3*i;
         s->sub_inc[i] = ms_long(x[j], y[j]);
         s->sub_phase[i] = ms_long(MS_ADDR, y[j+1]);
      }
      if (m == MT_SAW) s->leak = y[0x2e];
      else s->dc_in = y[0x24];
      s->dc_index = -1;
      break;
   }
   case MT_ENS: memcpy(t->sw.delay, t->reverb.ram, sizeof t->sw.delay); break;
   case MT_STAT: t->fm.lp[1] = y[0x29]; break;
   case MT_PAR: t->fm.fb[2] = y[0x31]; break;
   case MT_DYN: t->fm.lp[1] = y[0x2b]; break;
   case MT_SID: memcpy(t->sid.y, y, sizeof t->sid.y); break;
   case MT_WAVE: memcpy(t->wave.y, y, sizeof t->wave.y); break;
   case MT_BBOX: memcpy(t->bbox.y, y, sizeof t->bbox.y); break;
   case MT_DDRW:
      memcpy(t->ddrw.x, x, sizeof t->ddrw.x);
      memcpy(t->ddrw.y, y, sizeof t->ddrw.y);
      break;
   case MT_DENS:
      memcpy(t->dens.x, x, sizeof t->dens.x);
      memcpy(t->dens.y, y, sizeof t->dens.y);
      break;
   default: break;
   }
}

static void mt_load_vo6(MonoTrack *t) {
   MonoVo6 *v = &t->vo6;
   const int32_t *x = t->history.x, *y = t->history.y;
   v->lev_b = ms_long(x[0x10], y[0x10]);
   v->lev_a = ms_long(x[0x12], y[0x12]);
   v->v_level = t->carry.vowel;
   v->g_last = y[0x26]; v->e_last = x[0x26];
   for (int k = 0; k < 4; ++k)
      for (int i = 0; i < 2; ++i) {
         v->ramp[0][k][i] = x[0x29 + 2*k + i];
         v->ramp[1][k][i] = y[0x29 + 2*k + i];
      }
   v->nf_x[1] = x[0x1d];
   memcpy(v->of_x, x+0x34, sizeof v->of_x);
   memcpy(v->of_y, y+0x34, sizeof v->of_y);
}

static void mt_load_fx(MonoTrack *t) {
   const int32_t *x = t->history.x, *y = t->history.y;
   switch (t->machine) {
   case MT_REVERB: {
      MonoReverb *v = &t->reverb;
      for (int i = 0; i < 2; ++i) {
         v->lp[i] = ms_long(y[0x14+2*i], y[0x15+2*i]);
         v->hp[i] = ms_long(y[0x18+2*i], y[0x19+2*i]);
         v->hp_in[i] = y[0x1c+i];
      }
      v->env = y[0x1e]; v->peak = y[0x1f]; v->gain = y[0x21];
      for (int i = 0; i < MR_LINES; ++i) v->damp[i] = (uint32_t)y[0x2c+i] & 0xffffff;
      memcpy(v->diff_last, x+0x3f, sizeof v->diff_last);
      break;
   }
   case MT_CHORUS: {
      MonoChorus *h = &t->chorus;
      for (int c = 0; c < 2; ++c)
         memcpy(h->ring[c] + MH_RING - 2048, t->reverb.ram + c*2048, 2048 * sizeof(int32_t));
      h->span = y[0x23]; h->width = y[0x24]; h->rot_cos = y[0x25]; h->rot_sin = y[0x26];
      h->lp[0] = y[0x1e]; h->lp[1] = y[0x1f];
      break;
   }
   case MT_FLANGER: {
      MonoFlanger *f = &t->flanger;
      memcpy(f->ring, t->reverb.ram, sizeof f->ring);
      f->span = y[0x23]; f->width = y[0x24]; f->rot_cos = y[0x25]; f->rot_sin = y[0x26];
      break;
   }
   case MT_DYNAMIX:
      t->dynamix.power = ms_long(x[0x15], y[0x15]);
      t->dynamix.target = x[0x11];
      break;
   case MT_RINGMOD: {
      MonoRingmod *q = &t->ringmod;
      q->inc = ms_long(x[0x10], y[0x10]);
      q->freq = ms_long(x[0x12], y[0x12]);
      q->phase = ms_long(1, y[0x0f]);
      q->square = y[0x0c]; q->shaped = y[0x0d];
      q->dc_index = -1; q->initial_pole = t->history.pole;
      q->shape_coef = y[0x13];
      q->dc_in = y[0x57];
      break;
   }
   case MT_PHASER: {
      MonoPhaser *p = &t->phaser;
      p->feedback = y[0x13];
      p->span = y[0x1a]; p->width = y[0x1b]; p->rot_cos = y[0x1c]; p->rot_sin = y[0x1d];
      break;
   }
   default: break;
   }
}
#endif
