/* Extended Ranges for Mono Super. Values in the host, kits, patterns and
 * modulation arrays stay in their original domain. Scale the last word
 * before use. The editor uses the same conversions. */
#ifndef MONO_RANGES_H
#define MONO_RANGES_H
#include <math.h>
#include <stdint.h>
enum { XR_NORMAL, XR_CHORUS, XR_ALL, XR_TOP = 0x7f0000, XR_MID = 0x400000, XR_ONE = 0x7fffff };

static inline int xr_index(int32_t w) { return w < 0 ? 0 : w >= XR_TOP ? 127 : w >> 16; }
static inline int xr_round(int32_t w) { return xr_index(w + 32768); }
static inline int32_t xr_scale(int32_t w, int32_t max) {
   return (int32_t)(((int64_t)w * max + XR_TOP/2) / XR_TOP);
}
/* A modulation path can stop one LSB below the last position. */
static inline int32_t xr_full(int32_t w) { return w >= XR_TOP - 1 ? XR_ONE : xr_scale(w, XR_ONE); }
static inline int32_t xr_signed(int32_t w, int32_t max) {
   const int32_t d = w - XR_MID;
   return (int32_t)((int64_t)d * max / (d < 0 ? XR_MID : XR_TOP - XR_MID));
}
/* Position 0 is retained as OFF for unassigned LFOs in existing kits. */
static inline int32_t xr_depth(int32_t w) {
   return w < 65536 ? 0 : (int32_t)((int64_t)(w-XR_MID)*127/63);
}
static inline int32_t xr_intl(int32_t w) {
   if (w<=0) return 0;
   /* A complete on/off cycle at positions 1..7 takes roughly
    * 8, 6, 4, 3, 2, 1 or 1/2 whole notes, then the stock rates resume. */
   static const int slow[] = {192,192,256,384,512,768,1536,3072};
   if (w < 8*65536) return 64*slow[xr_index(w)];
   return w;
}
/* Slow divisions and exact dotted periods between the integer speeds. */
static inline int32_t xr_speed(int32_t w) {
   const int k = xr_index(w);
   static const int q[] = {0, 8, 16, 32, 43, 64, 85, 128, 171, 192, 256, 341, 384, 512, 683, 768};
   if (k < 16) return q[k];
   if (k == 21) return 1365;
   if (k == 43) return 2731;
   if (k == 85) return 5461;
   return w >> 10;
}
static inline int32_t xr_tune(int32_t w) { return XR_MID + xr_signed(w, 25153584); } /* 2048 pitch units */
static inline int32_t xr_dfb(int32_t w) {   /* raw 64 off, 96 unity, 127 original maximum */
   if (w < XR_MID) return xr_signed(w, 0x3f5c29);
   return w <= 96*65536 ? (w - XR_MID)*2 : XR_MID + (int32_t)((int64_t)(w - 96*65536) * 63 / 31);
}
static inline int xr_time(int k) {   /* 1..96 unaltered, then 4, 8 and 32 ticks per position */
   return k < 96 ? k + 1 : k < 104 ? 100 + (k-96)*4 : k < 120 ? 136 + (k-104)*8 : 288 + (k-120)*32;
}
/* DTIM in thirds of a 1/256 note. Keep the dotted divisions and make
 * space for exact triplets at each octave up to four thirds. */
static inline int xr_echo(int k) {
   switch (k) {
   case 4: return 16;
   case 10: return 32;
   case 20: return 64;
   case 42: return 128;
   case 84: return 256;
   case 108: return 512;
   case 122: return 1024;
   default: return 3*xr_time(k);
   }
}
static inline double xr_reverb_ms(int k) {
   return 50 * pow(400.0, (k >= 126 ? 126 : k) / 126.0);
}
static inline int32_t xr_hold(int32_t w) {
   if (w < 96*65536) return w;
   if (w < 120*65536) return 96*65536 + (w-96*65536)*4;
   static const int ticks[] = {192,224,256,320,384,512,768,1024,1024};
   const int i = xr_index(w) - 120;
   return ticks[i]*65536 + (ticks[i+1]-ticks[i])*(w & 65535);
}
static inline int32_t xr_signed_phase(const int32_t *sine, int k) {
   return k < 0 ? -sine[(-k) & 4095] : k >= 4096 ? -sine[k & 4095] : sine[k];
}
static inline int32_t xr_chorus_del(int32_t w) { return xr_scale(w, 18510749); } /* 16 + 2189 frames */
static inline int32_t xr_flanger_del(int32_t w) { return xr_scale(w, 16288531); }
static inline int32_t xr_chorus_rate(int32_t w) { return (int32_t)((int64_t)xr_full(w)*xr_full(w) / (1LL << 23) * 19123 >> 23); }
static inline int xr_gate(int32_t w) { return w >= XR_TOP-256 ? XR_ONE : (int)((int64_t)w*w*22050 / ((int64_t)126*65536*126*65536)); }
static int32_t xr_srr[128];
static inline int xr_eq_pos(int32_t w) { return 389 + xr_scale(w,1327); }
static inline int32_t xr_br(int32_t w) { return xr_scale(w, 9786709); }
static inline int32_t xr_pulse_rate(int32_t w) { return xr_signed(w, 97392); }
static inline double xr_ms(double a, double b, int k) { return a*pow(b/a,k/127.0); }
static int32_t xr_interval[2][128], xr_detune[2][128];
static inline int xr_ens_index(int k) { return k < 24 ? 0 : k >= 104 ? 127 : ((k-24)*127+39)/79; }
static inline int32_t xr_dd_time(int32_t w, int32_t tick) {
   int k = xr_round(w);
   if (!k) return XR_ONE;
   const int steps = k < 96 ? k+1 : xr_time(k);
   int32_t inc = (int32_t)((int64_t)tick*XR_ONE*16/((int64_t)3969000*steps));
   return inc < 1 ? 1 : inc;
}
static int32_t xr_fast[128], xr_slow[128], xr_makeup[128], xr_decay[129], xr_multi[128], xr_fall[129], xr_hp[128], xr_roll[128], xr_mod[128], xr_sync[128], xr_form[2][128];
static inline double xr_gain_db(int k) { return k < 64 ? (k-64)*0.375 : (k-64)*48.0/63; }
static inline int32_t xr_gain(int k) { return xr_makeup[k]; }
static inline int32_t xr_hp_coef(int k) {
   if (!k) return 0;
   const double f = 15.5 * pow(18000.0/15.5,(k-1)/126.0);
   return (int32_t)llround(8388608.0 * (1 - cos(f*6.283185307179586/44100)/(1 + sin(f*6.283185307179586/44100))));
}
#endif
