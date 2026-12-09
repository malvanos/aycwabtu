/*
    Standalone extraction of the DVB Common Scrambling Algorithm (CSA)
    as used by the AYCWABTU BISS/CSA brute-forcer.

    Extracted from the project's bundled libdvbcsa reference
    implementation (GPL, (c) 2006-2011 Alexandre Becoulet, Erik Tews)
    into a dependency-free folder for study, compilation and testing.

    CSA encrypts a TS packet payload in two passes:
      - a 56-round block cipher over 8-byte blocks, chained in reverse
        CBC (C_i = E(P_i ^ C_{i+1}), last block unchained)
      - a nibble-based stream cipher (registers A/B, 10 nibbles each)
        seeded with the first 8 (block-decrypted) payload bytes as IV,
        XORed over payload bytes 8..len-1
    The control word (CW) is 8 bytes; in valid control words byte 3 is
    the sum of bytes 0..2 and byte 7 the sum of bytes 4..6 (mod 256),
    which reduces the effective key space from 2^64 to 2^48.
*/

#ifndef CSA_STANDALONE_H
#define CSA_STANDALONE_H

#include <stdint.h>
#include <string.h>

#define CSA_DATA_SIZE      8
#define CSA_KEYSBUFF_SIZE 56

typedef uint8_t csa_cw_t[8];            /* control word */
typedef uint8_t csa_block_t[CSA_DATA_SIZE];
typedef uint8_t csa_keys_t[CSA_KEYSBUFF_SIZE];

struct csa_key_s
{
  csa_cw_t   cw;    /* control word                          */
  csa_cw_t   cws;   /* nibble-swapped CW (stream cipher key) */
  csa_keys_t sch;   /* expanded block-cipher key schedule    */
};

typedef struct csa_key_s csa_key_t;

/* --- block cipher (csa_block.c) ------------------------------------ */

void csa_key_schedule_block(const csa_cw_t cw, uint8_t *kk);
/* the fixed 64-bit bit permutation applied between schedule levels */
uint64_t csa_key_permute_block(uint64_t k);
void csa_block_encrypt(const csa_keys_t key, const csa_block_t in, csa_block_t out);
void csa_block_decrypt(const csa_keys_t key, const csa_block_t in, csa_block_t out);

/* --- stream cipher (csa_stream.c) ---------------------------------- */

/* stream XORed over data[0..len-1]; cw must be the nibble-swapped
   control word (key->cws); iv is the 8-byte block-cipher output that
   seeds the stream (the first 8 payload bytes). */
void csa_stream_xor(const csa_cw_t cw, const csa_block_t iv,
                    uint8_t *data, unsigned int len);

/* --- whole-packet operations (csa_packet.c) ------------------------- */

void csa_key_set(const csa_cw_t cw, csa_key_t *key);
void csa_decrypt(const csa_key_t *key, uint8_t *data, unsigned int len);
void csa_encrypt(const csa_key_t *key, uint8_t *data, unsigned int len);

/* --- inline helpers ------------------------------------------------- */

static inline uint64_t csa_load_le64(const uint8_t *p)
{
  return (uint64_t)(((uint64_t)p[7] << 56) | ((uint64_t)p[6] << 48) |
                    ((uint64_t)p[5] << 40) | ((uint64_t)p[4] << 32) |
                    ((uint64_t)p[3] << 24) | ((uint64_t)p[2] << 16) |
                    ((uint64_t)p[1] << 8)  |  (uint64_t)p[0]);
}

static inline void csa_store_le64(uint8_t *p, uint64_t w)
{
  p[7] = (uint8_t)(w >> 56); p[6] = (uint8_t)(w >> 48);
  p[5] = (uint8_t)(w >> 40); p[4] = (uint8_t)(w >> 32);
  p[3] = (uint8_t)(w >> 24); p[2] = (uint8_t)(w >> 16);
  p[1] = (uint8_t)(w >> 8);  p[0] = (uint8_t)(w);
}

static inline uint32_t csa_load_le32(const uint8_t *p)
{
  return ((uint32_t)p[3] << 24) | ((uint32_t)p[2] << 16) |
         ((uint32_t)p[1] << 8)  |  (uint32_t)p[0];
}

static inline void csa_xor_64(uint8_t *b, const uint8_t *a)
{
  unsigned int i;
  for (i = 0; i < 8; i++)
    b[i] ^= a[i];
}

#endif
