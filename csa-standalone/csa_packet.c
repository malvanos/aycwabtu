/*
    CSA whole-packet operations, extracted from libdvbcsa
    dvbcsa_algo.c / dvbcsa_key.c
    ((c) 2006-2011 Alexandre Becoulet, Erik Tews), GPL.

    Packet layout (payload of a TS packet, up to 184 bytes):

      +0 ...... +7 | +8 ............... len-1
      [ block part ] [ stream part ]

    decrypt (key K):
      1. stream:  data[i] ^= stream_byte(i-8) for i >= 8,
                  stream seeded with CW nibble-swapped, IV = data[0..7]
      2. block:   P0 = D(C0 ^ C1') ... reverse-CBC with the
                  stream-processed ciphertext as chaining value:

                    block_decrypt(data[0..7])
                    for i = 8, 16, ...:
                        data[i-8 .. i-1] ^= data[i .. i+7]   (chaining)
                        block_decrypt(data[i .. i+7])

    encrypt is the inverse: block pass from the last block downwards
    (C_i = E(P_i ^ C_{i+1})), then the stream pass over bytes 8+.
*/

#include "csa.h"

void csa_key_set(const csa_cw_t cw, csa_key_t *key)
{
  uint64_t a = csa_load_le64(cw);
  csa_store_le64(key->cw, a);
  csa_store_le64(key->cws, ((a & 0xf0f0f0f0f0f0f0f0ULL) >> 4) |
                           ((a & 0x0f0f0f0f0f0f0f0fULL) << 4));

  csa_key_schedule_block(cw, key->sch);
}

void csa_decrypt(const csa_key_t *key, uint8_t *data, unsigned int len)
{
  unsigned int alen = len & (unsigned)~0x7;
  unsigned int i;

  if (len < 8)
    return;

  csa_stream_xor(key->cws, data, data + 8, len - 8);

  csa_block_decrypt(key->sch, data, data);

  for (i = 8; i < alen; i += 8)
    {
      csa_xor_64(data + i - 8, data + i);
      csa_block_decrypt(key->sch, data + i, data + i);
    }
}

void csa_encrypt(const csa_key_t *key, uint8_t *data, unsigned int len)
{
  unsigned int alen = len & (unsigned)~0x7;
  int i;

  if (len < 8)
    return;

  csa_block_encrypt(key->sch, data + alen - 8, data + alen - 8);

  for (i = (int)alen - 16; i >= 0; i -= 8)
    {
      csa_xor_64(data + i, data + i + 8);
      csa_block_encrypt(key->sch, data + i, data + i);
    }

  csa_stream_xor(key->cws, data, data + 8, len - 8);
}
