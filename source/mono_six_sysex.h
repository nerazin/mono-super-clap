/* The unit's SysEx dumps: a piece of its memory as it stands, packed, behind a header and before a checksum.
 *
 *    f0 00 20 3c 03 00 ID   version revision number   packed memory   checksum (2)   length (2)   f7
 *
 * The packing has two stages (the OS's 0x243848 and 0x243760; undone by 0x1000720). First runs: a byte repeated 2 to 127
 * times is (0x80 | count), byte; a single byte of 0x80 or more is 0x81, byte; a single byte below 0x80 is itself. Then
 * seven bytes become eight of 7 bits: the seven top bits first (the first byte's at bit 6), then the seven low parts; a
 * last group of fewer has as many low parts, and one of none is still its byte of top bits.
 * The checksum is the sum of the number and the packed bytes, 14 bits, high seven first; the length is the packed count
 * + 5 the same way (0x24574a checks both). No table and no code of the firmware is in here: only the layout.
 * C99, no allocation. */
#ifndef MONO_SIX_SYSEX_H
#define MONO_SIX_SYSEX_H
#include <stdint.h>
#include <string.h>

enum { MX_GLOBAL = 0x50, MX_GLOBAL_ASK, MX_KIT, MX_KIT_ASK, MX_LOAD_PATTERN = 0x57, MX_LOAD_KIT, MX_SAVE_KIT,
       MX_PATTERN = 0x67, MX_PATTERN_ASK, MX_SONG, MX_SONG_ASK };
enum { MX_KIT_SIZE = 0x2ba, MX_KIT_VERSION = 2, MX_PATTERN_SIZE = 0x1978, MX_PATTERN_VERSION = 6, MX_REVISION = 1 };
#define MX_PACKED(len) (((len) * 2 + 6) / 7 * 8 + 1)   /* the most a packing of len bytes takes */
#define MX_MESSAGE(len) (MX_PACKED(len) + 15)          /* and its whole message */
static const uint8_t mx_head[6] = {0xf0, 0x00, 0x20, 0x3c, 0x03, 0x00};

/* len bytes packed into dst (MX_PACKED(len) bytes at most); the count. `runs` is scratch of 2 x len bytes. */
static int mx_pack(const uint8_t *src, int len, uint8_t *dst, uint8_t *runs) {
   int n = 0, out = 0;
   for (int i = 0; i < len;) {
      const uint8_t c = src[i];
      int run = 1;
      while (run < 127 && i + run < len && src[i + run] == c) ++run;
      if (run > 1) runs[n++] = (uint8_t)(0x80 | run);
      else if (c & 0x80) runs[n++] = 0x81;
      runs[n++] = c;
      i += run;
   }
   for (int i = 0; i <= n; i += 7) {   /* i == n: the byte of top bits that ends a whole number of sevens */
      uint8_t top = 0;
      for (int k = 0; k < 7 && i + k < n; ++k) {
         if (runs[i + k] & 0x80) top |= (uint8_t)(0x40 >> k);
         dst[out + 1 + k] = runs[i + k] & 0x7f;
      }
      dst[out] = top;
      out += 1 + (n - i < 7 ? n - i : 7);
   }
   return out;
}

/* n packed bytes back into dst; the count, or -1 when it is more than cap. A run's count of 0 writes nothing, a count
 * with no byte after it neither, as 0x1000720 has it. */
static int mx_unpack(const uint8_t *src, int n, uint8_t *dst, int cap) {
   int out = 0, count = -1;   /* count: a run's, its byte still to come */
   for (int i = 0; i < n; i += 8)
      for (int k = 0; k < 7 && i + 1 + k < n; ++k) {
         const uint8_t b = (uint8_t)((src[i + 1 + k] & 0x7f) | (src[i] << (k + 1) & 0x80));
         if (count >= 0) {
            if (count > cap - out) return -1;
            memset(dst + out, b, (size_t)count);
            out += count;
            count = -1;
         } else if (b & 0x80) count = b & 0x7f;
         else {
            if (out >= cap) return -1;
            dst[out++] = b;
         }
      }
   return out;
}

/* A dump's whole message into out (MX_MESSAGE(len) bytes at most); its length. `runs` as mx_pack's. */
static int mx_dump(int id, int version, int number, const uint8_t *mem, int len, uint8_t *out, uint8_t *runs) {
   memcpy(out, mx_head, 6);
   out[6] = (uint8_t)id;
   out[7] = (uint8_t)version;
   out[8] = MX_REVISION;
   out[9] = (uint8_t)(number & 0x7f);
   const int n = mx_pack(mem, len, out + 10, runs);
   unsigned sum = out[9];
   for (int i = 0; i < n; ++i) sum += out[10 + i];
   out[10 + n] = (uint8_t)(sum >> 7 & 0x7f);
   out[11 + n] = (uint8_t)(sum & 0x7f);
   out[12 + n] = (uint8_t)((n + 5) >> 7 & 0x7f);
   out[13 + n] = (uint8_t)((n + 5) & 0x7f);
   out[14 + n] = 0xf7;
   return n + 15;
}

/* A message of n bytes, f0 to f7: its ID, or -1 if it is not the unit's. */
static int mx_id(const uint8_t *msg, int n) {
   return n >= 8 && !memcmp(msg, mx_head, 6) && msg[n - 1] == 0xf7 ? msg[6] : -1;
}
/* A dump's memory out of its message: the count unpacked into mem (cap at most), or -1 when the message is short, its
 * checksum or its length is wrong, or it holds more than cap. *version and *number are its. */
static int mx_open(const uint8_t *msg, int n, int *version, int *number, uint8_t *mem, int cap) {
   const int packed = n - 15;
   if (mx_id(msg, n) < 0 || packed < 0) return -1;
   unsigned sum = 0;
   for (int i = 9; i < 10 + packed; ++i) sum += msg[i];
   if ((sum & 0x3fff) != (unsigned)(msg[10 + packed] << 7 | msg[11 + packed])) return -1;
   if (((packed + 5) & 0x3fff) != (msg[12 + packed] << 7 | msg[13 + packed])) return -1;
   *version = msg[7];
   *number = msg[9];
   return mx_unpack(msg + 10, packed, mem, cap);
}

/* ---- a kit's memory, 0x2ba bytes (the OS's kit at 0x700028; init 0x24333a, load 0x2495ac) ----------------------------
 * +0x000 the name, 11 bytes (0xff first: none yet)      +0x1c1 six machines, the unit's numbers
 * +0x00b six track levels                                +0x1c7 six routing bytes: word 37's low eight bits
 * +0x011 six tracks x nine pages x eight: SYN AMP FILT   +0x1ce a word, two bits a track: the bus an FX track reads
 *        EFX LFO1 LFO2 LFO3, the track's MIDI page, and  +0x1d0 MIRR R/L, +0x1d1 MIRR U/D, a bit a track
 *        MULTI ENV's ATK DEC SUS REL with its PORT       +0x1d2 KIT ASSIGN: PAGE, +0x21a DEST, +0x262 ADD, each six
 * +0x2aa LP KEY, +0x2ab HP KEY, +0x2ac PORTAMENTO               tracks x six sources (JOY R L U D, VEL, KEY) x two rows
 *        ALWAYS, a bit a track                           +0x2ad six TRIG POS: a track, or 0xff
 * +0x2b3 LEGATO AMP, +0x2b4 FILT, +0x2b5 LFO, a bit a    +0x2b6 MULTI MODE, +0x2b7 TIMING, +0x2b8 the split's KEY,
 *        track                                            +0x2b9 its TRACK                                          */
enum { XK_NAME = 0, XK_LEVEL = 0x0b, XK_PAGES = 0x11, XK_PER = 72, XK_MACHINE = 0x1c1, XK_ROUTE = 0x1c7, XK_BUS_SEL = 0x1ce,
       XK_MIRR = 0x1d0, XK_ROW_PAGE = 0x1d2, XK_ROW_DEST = 0x21a, XK_ROW_ADD = 0x262, XK_LP_KEY = 0x2aa, XK_HP_KEY, XK_PORTA,
       XK_TRIG_POS, XK_LEGATO = 0x2b3, XK_MODE = 0x2b6, XK_TIMING, XK_SPLIT_KEY, XK_SPLIT_TRACK };

#endif
