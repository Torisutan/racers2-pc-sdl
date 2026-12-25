// IDX File System.cpp — GAMEDATA.GTC LZ decompressor core (PC reconstruction).
// PS2 oracle: cPS2IDXInterface::Decompress(unsigned char*,unsigned char*) @ 0x002D5910
//   (owner "IDX File System.cpp"). PC target: FUN_004e7bb0 @ 0x004e7bb0 (523 bytes),
//   __cdecl free function Decompress(src, dst, flag) -> end-dst pointer.
// On-disk format oracle: docs/reference/UNGTC-master/ungtc.cpp (logic reference only; no text lifted).
// See docs/evidence/IDX File System.cpp/Decompress.md for the full RE.
//
// Stream model: a single interleaved read cursor `src` yields 32-bit command words (consumed
// LSB-first) AND the literal/offset data bytes. A 16-bit counter `n` tracks bits left in the
// current word; when it reaches 0 the next 4 bytes are read as a fresh word. The stream is
// self-terminating: a multi-byte backref whose 7-bit inline size == 1 ends decoding.

// Refill the 32-bit command word from the stream (little-endian) and reset the bit counter.
// Built as a Horner shl-8/add chain over bytes 3..0 to match the OG codegen.
#include "FileData.h"

#define REFILL()                          \
    do {                                  \
        cmd = (unsigned int)src[3];       \
        cmd = (cmd << 8) + src[2];        \
        cmd = (cmd << 8) + src[1];        \
        cmd = (cmd << 8) + src[0];        \
        src += 4;                         \
        n = 0x20;                         \
    } while (0)

// Consume one command bit; refill when the current word is exhausted.
#define CONSUME()               \
    do {                        \
        --n;                    \
        cmd >>= 1;              \
        if (n == 0) REFILL();   \
    } while (0)

// The optional 16-byte header a flagged stream starts with: +0xc holds the length of the extra data that
// follows it, and decoding starts after both. Unused by the GTC path (flag is always 0 there). Names [inferred].
const int COMPRESSED_HEADER_SIZE = 16;

extern "C" unsigned char *Decompress(unsigned char *src, unsigned char *dst, int flag)
{
    unsigned int    cmd;
    unsigned short  n;
    unsigned char  *ref;
    unsigned short  size;

    if (flag)
        src += cFileReader(src + 0x0c, 4).Int() + COMPRESSED_HEADER_SIZE;

    REFILL();

    for (;;) {
        if ((cmd & 1) == 0) {
            // literal byte
            *dst++ = *src++;
        } else {
            CONSUME();                    // eat the backref-flag bit
            if (cmd & 1) {
                // ---- multi-byte backref ----
                size = *src++;
                size = (unsigned short)(size + (*src++ << 8));
                ref = dst + (size >> 3) - 0x2000;
                size &= 7;
                if (size == 0) {
                    size = *src++;
                    if (size & 0x80)
                        ref -= 0x2000;                      // window another -8192
                    size &= 0x7f;
                    if (size == 1)
                        return dst;                         // end-of-stream sentinel
                    if (size == 0) {
                        size = *src++;
                        size = (unsigned short)(size + (*src++ << 8));
                    } else {
                        size += 2;
                    }
                } else {
                    size += 2;
                }
                while (size--)
                    *dst++ = *ref++;
            } else {
                // ---- single-byte backref (min length 2) ----
                ref = dst + *src++ - 0x100;
                *dst++ = *ref++;
                *dst++ = *ref++;
                CONSUME();
                if (cmd & 1) {
                    *dst++ = *ref++;
                    *dst++ = *ref++;
                }
                CONSUME();
                if (cmd & 1)
                    *dst++ = *ref++;
            }
        }
        CONSUME();                        // shared tail: eat one bit, loop
    }
}
