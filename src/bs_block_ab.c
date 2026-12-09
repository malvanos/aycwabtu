/*
   aycwabtu_bs_block_ab.c

   this file contains the block implementation in bit sliced form where
   the sbox is implemented as boolean equations. See #define  USEALLBITSLICE

*/

#include <string.h>
#include <stdio.h>

#include "config.h"
#include "bs_rename.h"
#include "bs_block_ab.h"

#ifdef USEALLBITSLICE


/* table 19,27,55 is achieved from table 17, 35, 8,... by applying 7-x to lower 3 bits */
static const uint8 bf_key_perm[64] = { 19, 27, 55, 46, 1, 15, 36, 22, 56, 61, 39, 21, 54, 58, 50, 28, 7, 29, 51, 6, 33, 35, 20, 16, 47, 30, 32, 63, 10, 11, 4, 38, 62, 26, 40, 18, 12, 52, 37, 53, 23, 59, 41, 17, 31, 0, 25, 43, 44, 14, 2, 13, 45, 48, 3, 60, 49, 8, 34, 5, 9, 42, 57, 24, };

/*static const uint8 bf_key_perm[64] = {17, 35, 8, 6, 41, 48, 28, 20, 27, 53, 61, 49, 18, 32, 58, 63, 23, 19, 36, 38, 1, 52, 26, 0, 33, 3, 12, 13, 56, 39, 25, 40, 50, 34, 51, 11, 21, 47, 29, 57, 44, 30, 7, 24, 22, 46, 60, 16, 59, 4, 55, 42, 10, 5, 9, 43, 31, 62, 45, 14, 2, 37, 15, 54}; */

void AYCW_INLINE aycw_block_key_perm(dvbcsa_bs_word_t* in, dvbcsa_bs_word_t* out)
{
#ifndef USEFASTBLOCKKEYPERM
   int i;

   for (i = 0; i<64; i++)
      out[bf_key_perm[i]] = in[i];

#else
   /* csa block key schedule bit permutation */
#define CPY(a,b) (out)[(b)] = (in)[(a)]
   CPY(0, 19);
   CPY(1, 27);
   CPY(2, 55);
   CPY(3, 46);
   CPY(4, 1);
   CPY(5, 15);
   CPY(6, 36);
   CPY(7, 22);
   CPY(8, 56);
   CPY(9, 61);
   CPY(10, 39);
   CPY(11, 21);
   CPY(12, 54);
   CPY(13, 58);
   CPY(14, 50);
   CPY(15, 28);
   CPY(16, 7);
   CPY(17, 29);
   CPY(18, 51);
   CPY(19, 6);
   CPY(20, 33);
   CPY(21, 35);
   CPY(22, 20);
   CPY(23, 16);
   CPY(24, 47);
   CPY(25, 30);
   CPY(26, 32);
   CPY(27, 63);
   CPY(28, 10);
   CPY(29, 11);
   CPY(30, 4);
   CPY(31, 38);
   CPY(32, 62);
   CPY(33, 26);
   CPY(34, 40);
   CPY(35, 18);
   CPY(36, 12);
   CPY(37, 52);
   CPY(38, 37);
   CPY(39, 53);
   CPY(40, 23);
   CPY(41, 59);
   CPY(42, 41);
   CPY(43, 17);
   CPY(44, 31);
   CPY(45, 0);
   CPY(46, 25);
   CPY(47, 43);
   CPY(48, 44);
   CPY(49, 14);
   CPY(50, 2);
   CPY(51, 13);
   CPY(52, 45);
   CPY(53, 48);
   CPY(54, 3);
   CPY(55, 60);
   CPY(56, 49);
   CPY(57, 8);
   CPY(58, 34);
   CPY(59, 5);
   CPY(60, 9);
   CPY(61, 42);
   CPY(62, 57);
   CPY(63, 24);

#endif
}

/**
 Calculates expanded keys - all in bit sliced form
 @parameter keys[in]    input key array BS_BATCH_SIZE x 64
            kk[out]     output expanded key array BS_BATCH_SIZE x 448
*/
void aycw_block_key_schedule(const dvbcsa_bs_word_t* keys, dvbcsa_bs_word_t* kk)
{
   int i,j;

   for (i = 0; i < 64; i++)  
      kk[6 * 64 + i] = keys[i];
   aycw_block_key_perm(&kk[6*64], &kk[5*64]);
   aycw_block_key_perm(&kk[5*64], &kk[4*64]);
   aycw_block_key_perm(&kk[4*64], &kk[3*64]);
   aycw_block_key_perm(&kk[3*64], &kk[2*64]);
   aycw_block_key_perm(&kk[2*64], &kk[1*64]);
   aycw_block_key_perm(&kk[1*64], &kk[0*64]);

   for (i = 6; i>0; i--)      /* i = 6...1  xor 0 skipped */
   {
      for (j = 7; j>=0; j--)
      {
         switch(i)
         {
         case 1:
            kk[1*64 + j*8 + 0] = BS_NOT(kk[1*64 + j*8 + 0]);
            break;
         case 2:
            kk[2*64 + j*8 + 1] = BS_NOT(kk[2*64 + j*8 + 1]);
            break;
         case 3:
            kk[3*64 + j*8 + 0] = BS_NOT(kk[3*64 + j*8 + 0]);
            kk[3*64 + j*8 + 1] = BS_NOT(kk[3*64 + j*8 + 1]);
            break;
         case 4:
            kk[4*64 + j*8 + 2] = BS_NOT(kk[4*64 + j*8 + 2]);
            break;
         case 5:
            kk[5*64 + j*8 + 0] = BS_NOT(kk[5*64 + j*8 + 0]);
            kk[5*64 + j*8 + 2] = BS_NOT(kk[5*64 + j*8 + 2]);
            break;
         case 6:
            kk[6*64 + j*8 + 1] = BS_NOT(kk[6*64 + j*8 + 1]);
            kk[6*64 + j*8 + 2] = BS_NOT(kk[6*64 + j*8 + 2]);
            break;
         }
      }
   }
}

/* apply the sbox algo to the batches w.....w+7 */
void aycw_block_sbox(dvbcsa_bs_word_t *out, dvbcsa_bs_word_t *in)
{
      dvbcsa_bs_word_t b_7 = in[7];
      dvbcsa_bs_word_t b_6 = in[6];
      dvbcsa_bs_word_t b_5 = in[5];
      dvbcsa_bs_word_t b_4 = in[4];
      dvbcsa_bs_word_t b_3 = in[3];
      dvbcsa_bs_word_t b_2 = in[2];
      dvbcsa_bs_word_t b_1 = in[1];
      dvbcsa_bs_word_t b_0 = in[0];

      dvbcsa_bs_word_t all1 = BS_VAL8(ff);

      dvbcsa_bs_word_t t_0 = BS_AND(b_7, b_6);
      dvbcsa_bs_word_t t_1 = BS_AND(b_7, b_5);
      dvbcsa_bs_word_t t_2 = BS_AND(b_7, b_4);
      dvbcsa_bs_word_t t_3 = BS_AND(b_7, b_3);
      dvbcsa_bs_word_t t_4 = BS_AND(b_7, b_2);
      dvbcsa_bs_word_t t_5 = BS_AND(b_7, b_1);
      dvbcsa_bs_word_t t_6 = BS_AND(b_6, b_5);
      dvbcsa_bs_word_t t_7 = BS_AND(b_6, b_4);
      dvbcsa_bs_word_t t_8 = BS_AND(b_6, b_3);
      dvbcsa_bs_word_t t_9 = BS_AND(b_6, b_2);
      dvbcsa_bs_word_t t_10 = BS_AND(b_6, b_1);
      dvbcsa_bs_word_t t_11 = BS_AND(b_5, b_4);
      dvbcsa_bs_word_t t_12 = BS_AND(b_5, b_3);
      dvbcsa_bs_word_t t_13 = BS_AND(b_5, b_2);
      dvbcsa_bs_word_t t_14 = BS_AND(b_5, b_1);
      dvbcsa_bs_word_t t_15 = BS_AND(b_4, b_3);
      dvbcsa_bs_word_t t_16 = BS_AND(b_4, b_2);
      dvbcsa_bs_word_t t_17 = BS_AND(b_4, b_1);
      dvbcsa_bs_word_t t_18 = BS_AND(b_4, b_0);
      dvbcsa_bs_word_t t_19 = BS_AND(b_3, b_2);
      dvbcsa_bs_word_t t_20 = BS_AND(b_3, b_1);
      dvbcsa_bs_word_t t_21 = BS_AND(b_3, b_0);
      dvbcsa_bs_word_t t_22 = BS_AND(b_2, b_1);
      dvbcsa_bs_word_t t_23 = BS_AND(b_2, b_0);
      dvbcsa_bs_word_t t_24 = BS_AND(b_1, b_0);
      dvbcsa_bs_word_t t_25 = BS_AND(t_0, t_11);
      dvbcsa_bs_word_t t_26 = BS_AND(t_0, t_12);
      dvbcsa_bs_word_t t_27 = BS_AND(t_0, t_13);
      dvbcsa_bs_word_t t_28 = BS_AND(t_0, t_14);
      dvbcsa_bs_word_t t_29 = BS_AND(t_0, t_15);
      dvbcsa_bs_word_t t_30 = BS_AND(t_0, t_16);
      dvbcsa_bs_word_t t_31 = BS_AND(t_0, t_17);
      dvbcsa_bs_word_t t_32 = BS_AND(t_0, t_19);
      dvbcsa_bs_word_t t_33 = BS_AND(t_0, t_20);
      dvbcsa_bs_word_t t_34 = BS_AND(t_0, t_22);
      dvbcsa_bs_word_t t_35 = BS_AND(t_1, t_15);
      dvbcsa_bs_word_t t_36 = BS_AND(t_1, t_16);
      dvbcsa_bs_word_t t_37 = BS_AND(t_1, t_17);
      dvbcsa_bs_word_t t_38 = BS_AND(t_1, t_19);
      dvbcsa_bs_word_t t_39 = BS_AND(t_1, t_20);
      dvbcsa_bs_word_t t_40 = BS_AND(t_1, t_22);
      dvbcsa_bs_word_t t_41 = BS_AND(t_2, t_19);
      dvbcsa_bs_word_t t_42 = BS_AND(t_2, t_22);
      dvbcsa_bs_word_t t_43 = BS_AND(t_3, t_22);
      dvbcsa_bs_word_t t_44 = BS_AND(t_6, t_15);
      dvbcsa_bs_word_t t_45 = BS_AND(t_6, t_16);
      dvbcsa_bs_word_t t_46 = BS_AND(t_6, t_19);
      dvbcsa_bs_word_t t_47 = BS_AND(t_6, t_20);
      dvbcsa_bs_word_t t_48 = BS_AND(t_6, t_22);
      dvbcsa_bs_word_t t_49 = BS_AND(t_7, t_19);
      dvbcsa_bs_word_t t_50 = BS_AND(t_7, t_20);
      dvbcsa_bs_word_t t_51 = BS_AND(t_7, t_22);
      dvbcsa_bs_word_t t_52 = BS_AND(t_11, t_19);
      dvbcsa_bs_word_t t_53 = BS_AND(t_11, t_20);
      dvbcsa_bs_word_t t_54 = BS_AND(t_12, t_22);
      dvbcsa_bs_word_t t_55 = BS_AND(t_15, t_22);

      /* Equations were taken from da_diett.pdf chpt. 3.1.2 / A.1 (thanks Markus)
        OPTIMIZEME: check if other boolean representation are faster...
        "After a large number of time measurement experiments the algebraic normal form seems to be the fastest representation" */
#define BOOLMODE 12
#if BOOLMODE==0
      /* da_diett XOR - nested deep */
      out[7] = BS_XOR((b_5), BS_XOR((b_4), BS_XOR((b_3), BS_XOR((b_0), BS_XOR((t_0), BS_XOR((t_4), BS_XOR((t_5), BS_XOR((BS_AND(b_7, b_0)), BS_XOR((t_6), BS_XOR((t_7), BS_XOR((t_8), BS_XOR((t_9), BS_XOR((t_10), BS_XOR((t_11), BS_XOR((t_12), BS_XOR((t_14), BS_XOR((t_15), BS_XOR((t_16), BS_XOR((t_17), BS_XOR((t_21), BS_XOR((t_22), BS_XOR((BS_AND(t_0, b_3)), BS_XOR((BS_AND(t_1, b_3)), BS_XOR((BS_AND(t_1, b_2)), BS_XOR((BS_AND(t_1, b_1)), BS_XOR((BS_AND(t_2, b_3)), BS_XOR((BS_AND(t_2, b_1)), BS_XOR((BS_AND(t_3, b_1)), BS_XOR((BS_AND(t_4, b_1)), BS_XOR((BS_AND(t_4, b_0)), BS_XOR((BS_AND(t_6, b_4)), BS_XOR((BS_AND(t_6, b_0)), BS_XOR((BS_AND(t_7, b_1)), BS_XOR((BS_AND(t_8, b_0)), BS_XOR((BS_AND(t_9, b_1)), BS_XOR((BS_AND(t_12, b_0)), BS_XOR((BS_AND(t_14, b_0)), BS_XOR((BS_AND(t_15, b_1)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_1)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_20, b_0)), BS_XOR((t_26), BS_XOR((BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_30), BS_XOR((t_31), BS_XOR((t_32), BS_XOR((BS_AND(t_0, t_24)), BS_XOR((t_35), BS_XOR((t_36), BS_XOR((BS_AND(t_1, t_18)), BS_XOR((t_38), BS_XOR((BS_AND(t_1, t_21)), BS_XOR((BS_AND(t_1, t_23)), BS_XOR((t_41), BS_XOR((BS_AND(t_2, t_20)), BS_XOR((BS_AND(t_2, t_21)), BS_XOR((t_42), BS_XOR((BS_AND(t_2, t_23)), BS_XOR((t_43), BS_XOR((BS_AND(t_3, t_23)), BS_XOR((BS_AND(t_3, t_24)), BS_XOR((BS_AND(t_4, t_24)), BS_XOR((BS_AND(t_6, t_17)), BS_XOR((t_47), BS_XOR((BS_AND(t_6, t_21)), BS_XOR((BS_AND(t_6, t_24)), BS_XOR((t_49), BS_XOR((BS_AND(t_7, t_21)), BS_XOR((t_51), BS_XOR((BS_AND(t_7, t_23)), BS_XOR((BS_AND(t_8, t_23)), BS_XOR((BS_AND(t_9, t_24)), BS_XOR((t_53), BS_XOR((BS_AND(t_11, t_21)), BS_XOR((BS_AND(t_11, t_24)), BS_XOR((t_54), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_15, t_24)), BS_XOR((BS_AND(t_16, t_24)), BS_XOR((BS_AND(t_19, t_24)), BS_XOR((BS_AND(t_25, b_3)), BS_XOR((BS_AND(t_26, b_1)), BS_XOR((BS_AND(t_27, b_1)), BS_XOR((BS_AND(t_28, b_0)), BS_XOR((BS_AND(t_29, b_2)), BS_XOR((BS_AND(t_30, b_0)), BS_XOR((BS_AND(t_31, b_0)), BS_XOR((BS_AND(t_32, b_0)), BS_XOR((BS_AND(t_33, b_0)), BS_XOR((BS_AND(t_34, b_0)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_38, b_1)), BS_XOR((BS_AND(t_41, b_0)), BS_XOR((BS_AND(BS_AND(t_2, t_20), b_0)), BS_XOR((BS_AND(t_44, b_0)), BS_XOR((BS_AND(t_45, b_0)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_46, b_0)), BS_XOR((BS_AND(t_48, b_0)), BS_XOR((BS_AND(t_49, b_1)), BS_XOR((BS_AND(t_49, b_0)), BS_XOR((BS_AND(t_50, b_0)), BS_XOR((BS_AND(BS_AND(t_8, t_22), b_0)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(t_53, b_0)), BS_XOR((BS_AND(t_54, b_0)), BS_XOR((BS_AND(t_55, b_0)), BS_XOR((BS_AND(t_25, t_19)), BS_XOR((BS_AND(t_25, t_21)), BS_XOR((BS_AND(t_25, t_22)), BS_XOR((BS_AND(t_25, t_23)), BS_XOR((BS_AND(t_25, t_24)), BS_XOR((BS_AND(t_26, t_23)), BS_XOR((BS_AND(t_27, t_24)), BS_XOR((BS_AND(t_29, t_23)), BS_XOR((BS_AND(t_32, t_24)), BS_XOR((BS_AND(t_35, t_22)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_36, t_24)), BS_XOR((BS_AND(t_41, t_24)), BS_XOR((BS_AND(t_44, t_24)), BS_XOR((BS_AND(t_49, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_1)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_0)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), (BS_AND(BS_AND(t_25, t_22), b_0))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[6] = BS_XOR((b_4), BS_XOR((b_1), BS_XOR((b_0), BS_XOR((t_0), BS_XOR((BS_AND(b_7, b_0)), BS_XOR((t_6), BS_XOR((t_9), BS_XOR((t_10), BS_XOR((BS_AND(b_6, b_0)), BS_XOR((t_12), BS_XOR((t_13), BS_XOR((t_15), BS_XOR((t_16), BS_XOR((t_17), BS_XOR((t_22), BS_XOR((t_24), BS_XOR((BS_AND(t_0, b_5)), BS_XOR((BS_AND(t_0, b_4)), BS_XOR((BS_AND(t_0, b_1)), BS_XOR((BS_AND(t_0, b_0)), BS_XOR((BS_AND(t_1, b_4)), BS_XOR((BS_AND(t_1, b_3)), BS_XOR((BS_AND(t_2, b_1)), BS_XOR((BS_AND(t_3, b_1)), BS_XOR((BS_AND(t_3, b_0)), BS_XOR((BS_AND(t_6, b_4)), BS_XOR((BS_AND(t_6, b_0)), BS_XOR((BS_AND(t_7, b_3)), BS_XOR((BS_AND(t_7, b_2)), BS_XOR((BS_AND(t_7, b_1)), BS_XOR((BS_AND(t_7, b_0)), BS_XOR((BS_AND(t_8, b_1)), BS_XOR((BS_AND(t_8, b_0)), BS_XOR((BS_AND(t_11, b_3)), BS_XOR((BS_AND(t_11, b_0)), BS_XOR((BS_AND(t_12, b_2)), BS_XOR((BS_AND(t_12, b_1)), BS_XOR((BS_AND(t_12, b_0)), BS_XOR((BS_AND(t_13, b_1)), BS_XOR((BS_AND(t_13, b_0)), BS_XOR((BS_AND(t_15, b_2)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_17, b_0)), BS_XOR((t_25), BS_XOR((BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_29), BS_XOR((BS_AND(t_0, t_18)), BS_XOR((t_32), BS_XOR((t_33), BS_XOR((BS_AND(t_0, t_21)), BS_XOR((t_34), BS_XOR((BS_AND(t_0, t_24)), BS_XOR((t_36), BS_XOR((t_37), BS_XOR((t_39), BS_XOR((BS_AND(t_1, t_21)), BS_XOR((t_40), BS_XOR((BS_AND(t_1, t_24)), BS_XOR((BS_AND(t_2, t_21)), BS_XOR((t_43), BS_XOR((BS_AND(t_3, t_24)), BS_XOR((t_45), BS_XOR((BS_AND(t_6, t_17)), BS_XOR((t_48), BS_XOR((BS_AND(t_7, t_24)), BS_XOR((BS_AND(t_8, t_23)), BS_XOR((BS_AND(t_8, t_24)), BS_XOR((BS_AND(t_9, t_24)), BS_XOR((t_52), BS_XOR((t_53), BS_XOR((BS_AND(t_11, t_24)), BS_XOR((t_54), BS_XOR((t_55), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_15, t_24)), BS_XOR((BS_AND(t_26, b_2)), BS_XOR((BS_AND(t_26, b_1)), BS_XOR((BS_AND(t_26, b_0)), BS_XOR((BS_AND(t_27, b_1)), BS_XOR((BS_AND(t_27, b_0)), BS_XOR((BS_AND(t_29, b_0)), BS_XOR((BS_AND(t_30, b_0)), BS_XOR((BS_AND(t_31, b_0)), BS_XOR((BS_AND(t_32, b_1)), BS_XOR((BS_AND(t_35, b_2)), BS_XOR((BS_AND(t_35, b_0)), BS_XOR((BS_AND(t_36, b_1)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_38, b_0)), BS_XOR((BS_AND(t_39, b_0)), BS_XOR((BS_AND(t_40, b_0)), BS_XOR((BS_AND(t_42, b_0)), BS_XOR((BS_AND(t_43, b_0)), BS_XOR((BS_AND(t_44, b_2)), BS_XOR((BS_AND(t_44, b_1)), BS_XOR((BS_AND(t_44, b_0)), BS_XOR((BS_AND(t_45, b_1)), BS_XOR((BS_AND(t_45, b_0)), BS_XOR((BS_AND(BS_AND(t_6, t_17), b_0)), BS_XOR((BS_AND(t_46, b_0)), BS_XOR((BS_AND(t_47, b_0)), BS_XOR((BS_AND(t_48, b_0)), BS_XOR((BS_AND(t_49, b_1)), BS_XOR((BS_AND(t_50, b_0)), BS_XOR((BS_AND(BS_AND(t_8, t_22), b_0)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(t_54, b_0)), BS_XOR((BS_AND(t_25, t_19)), BS_XOR((BS_AND(t_25, t_20)), BS_XOR((BS_AND(t_25, t_23)), BS_XOR((BS_AND(t_27, t_24)), BS_XOR((BS_AND(t_29, t_23)), BS_XOR((BS_AND(t_29, t_24)), BS_XOR((BS_AND(t_30, t_24)), BS_XOR((BS_AND(t_32, t_24)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_35, t_24)), BS_XOR((BS_AND(t_38, t_24)), BS_XOR((BS_AND(t_44, t_22)), BS_XOR((BS_AND(t_45, t_24)), BS_XOR((BS_AND(t_52, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_1)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_0)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR((BS_AND(BS_AND(t_26, t_22), b_0)), (BS_AND(BS_AND(t_29, t_22), b_0))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[5] = BS_XOR((all1), BS_XOR((b_6), BS_XOR((b_3), BS_XOR((t_0), BS_XOR((t_1), BS_XOR((t_3), BS_XOR((t_4), BS_XOR((t_6), BS_XOR((t_7), BS_XOR((t_9), BS_XOR((t_10), BS_XOR((BS_AND(b_6, b_0)), BS_XOR((t_13), BS_XOR((t_15), BS_XOR((t_16), BS_XOR((t_19), BS_XOR((t_20), BS_XOR((t_22), BS_XOR((BS_AND(t_0, b_0)), BS_XOR((BS_AND(t_1, b_3)), BS_XOR((BS_AND(t_2, b_0)), BS_XOR((BS_AND(t_3, b_2)), BS_XOR((BS_AND(t_3, b_0)), BS_XOR((BS_AND(t_5, b_0)), BS_XOR((BS_AND(t_6, b_4)), BS_XOR((BS_AND(t_6, b_2)), BS_XOR((BS_AND(t_7, b_1)), BS_XOR((BS_AND(t_7, b_0)), BS_XOR((BS_AND(t_8, b_2)), BS_XOR((BS_AND(t_8, b_1)), BS_XOR((BS_AND(t_9, b_0)), BS_XOR((BS_AND(t_11, b_2)), BS_XOR((BS_AND(t_13, b_1)), BS_XOR((BS_AND(t_14, b_0)), BS_XOR((BS_AND(t_15, b_2)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_17, b_0)), BS_XOR((t_27), BS_XOR((t_28), BS_XOR((BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_29), BS_XOR((t_30), BS_XOR((t_31), BS_XOR((BS_AND(t_0, t_18)), BS_XOR((t_32), BS_XOR((BS_AND(t_0, t_24)), BS_XOR((t_35), BS_XOR((t_37), BS_XOR((BS_AND(t_1, t_18)), BS_XOR((t_38), BS_XOR((t_39), BS_XOR((t_40), BS_XOR((t_41), BS_XOR((BS_AND(t_2, t_21)), BS_XOR((t_42), BS_XOR((BS_AND(t_2, t_23)), BS_XOR((BS_AND(t_2, t_24)), BS_XOR((t_43), BS_XOR((t_44), BS_XOR((t_45), BS_XOR((BS_AND(t_6, t_17)), BS_XOR((BS_AND(t_6, t_18)), BS_XOR((t_46), BS_XOR((t_47), BS_XOR((t_48), BS_XOR((BS_AND(t_6, t_23)), BS_XOR((BS_AND(t_6, t_24)), BS_XOR((t_49), BS_XOR((t_50), BS_XOR((BS_AND(t_7, t_21)), BS_XOR((BS_AND(t_8, t_22)), BS_XOR((BS_AND(t_8, t_24)), BS_XOR((BS_AND(t_11, t_21)), BS_XOR((BS_AND(t_11, t_23)), BS_XOR((BS_AND(t_11, t_24)), BS_XOR((t_54), BS_XOR((BS_AND(t_12, t_24)), BS_XOR((t_55), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_15, t_24)), BS_XOR((BS_AND(t_19, t_24)), BS_XOR((BS_AND(t_25, b_1)), BS_XOR((BS_AND(t_25, b_0)), BS_XOR((BS_AND(t_26, b_2)), BS_XOR((BS_AND(t_29, b_2)), BS_XOR((BS_AND(t_30, b_0)), BS_XOR((BS_AND(t_31, b_0)), BS_XOR((BS_AND(t_32, b_0)), BS_XOR((BS_AND(t_33, b_0)), BS_XOR((BS_AND(t_35, b_2)), BS_XOR((BS_AND(t_35, b_1)), BS_XOR((BS_AND(t_38, b_0)), BS_XOR((BS_AND(t_40, b_0)), BS_XOR((BS_AND(t_41, b_1)), BS_XOR((BS_AND(t_44, b_2)), BS_XOR((BS_AND(t_45, b_1)), BS_XOR((BS_AND(BS_AND(t_6, t_17), b_0)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_46, b_0)), BS_XOR((BS_AND(t_47, b_0)), BS_XOR((BS_AND(t_49, b_0)), BS_XOR((BS_AND(t_50, b_0)), BS_XOR((BS_AND(t_51, b_0)), BS_XOR((BS_AND(t_52, b_1)), BS_XOR((BS_AND(t_53, b_0)), BS_XOR((BS_AND(BS_AND(t_11, t_22), b_0)), BS_XOR((BS_AND(t_54, b_0)), BS_XOR((BS_AND(t_55, b_0)), BS_XOR((BS_AND(t_25, t_19)), BS_XOR((BS_AND(t_25, t_23)), BS_XOR((BS_AND(t_25, t_24)), BS_XOR((BS_AND(t_26, t_23)), BS_XOR((BS_AND(t_27, t_24)), BS_XOR((BS_AND(t_29, t_22)), BS_XOR((BS_AND(t_29, t_24)), BS_XOR((BS_AND(t_30, t_24)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_36, t_24)), BS_XOR((BS_AND(t_38, t_24)), BS_XOR((BS_AND(t_41, t_24)), BS_XOR((BS_AND(t_44, t_22)), BS_XOR((BS_AND(t_44, t_24)), BS_XOR((BS_AND(t_52, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_1)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR((BS_AND(BS_AND(t_29, t_22), b_0)), (BS_AND(BS_AND(t_44, t_22), b_0)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[4] = BS_XOR((all1), BS_XOR((b_7), BS_XOR((b_4), BS_XOR((b_3), BS_XOR((b_1), BS_XOR((b_0), BS_XOR((t_0), BS_XOR((t_1), BS_XOR((t_2), BS_XOR((t_3), BS_XOR((t_5), BS_XOR((t_6), BS_XOR((t_7), BS_XOR((t_8), BS_XOR((t_11), BS_XOR((t_13), BS_XOR((BS_AND(b_5, b_0)), BS_XOR((t_15), BS_XOR((t_17), BS_XOR((t_18), BS_XOR((t_19), BS_XOR((t_20), BS_XOR((t_21), BS_XOR((BS_AND(t_0, b_4)), BS_XOR((BS_AND(t_0, b_3)), BS_XOR((BS_AND(t_0, b_1)), BS_XOR((BS_AND(t_0, b_0)), BS_XOR((BS_AND(t_1, b_2)), BS_XOR((BS_AND(t_1, b_1)), BS_XOR((BS_AND(t_2, b_2)), BS_XOR((BS_AND(t_3, b_0)), BS_XOR((BS_AND(t_6, b_1)), BS_XOR((BS_AND(t_6, b_0)), BS_XOR((BS_AND(t_7, b_2)), BS_XOR((BS_AND(t_7, b_0)), BS_XOR((BS_AND(t_8, b_2)), BS_XOR((BS_AND(t_10, b_0)), BS_XOR((BS_AND(t_11, b_1)), BS_XOR((BS_AND(t_13, b_1)), BS_XOR((BS_AND(t_13, b_0)), BS_XOR((BS_AND(t_15, b_1)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_17, b_0)), BS_XOR((BS_AND(t_19, b_0)), BS_XOR((BS_AND(t_20, b_0)), BS_XOR((t_27), BS_XOR((t_28), BS_XOR((t_29), BS_XOR((t_31), BS_XOR((t_33), BS_XOR((BS_AND(t_0, t_21)), BS_XOR((t_34), BS_XOR((BS_AND(t_0, t_23)), BS_XOR((BS_AND(t_0, t_24)), BS_XOR((t_35), BS_XOR((t_39), BS_XOR((t_40), BS_XOR((BS_AND(t_1, t_24)), BS_XOR((t_43), BS_XOR((BS_AND(t_3, t_23)), BS_XOR((BS_AND(t_3, t_24)), BS_XOR((BS_AND(t_4, t_24)), BS_XOR((t_44), BS_XOR((t_45), BS_XOR((t_48), BS_XOR((BS_AND(t_6, t_23)), BS_XOR((BS_AND(t_6, t_24)), BS_XOR((t_49), BS_XOR((t_50), BS_XOR((BS_AND(t_8, t_22)), BS_XOR((BS_AND(t_9, t_24)), BS_XOR((t_53), BS_XOR((BS_AND(t_11, t_21)), BS_XOR((BS_AND(t_11, t_23)), BS_XOR((t_54), BS_XOR((BS_AND(t_12, t_24)), BS_XOR((t_55), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_15, t_24)), BS_XOR((BS_AND(t_16, t_24)), BS_XOR((BS_AND(t_25, b_1)), BS_XOR((BS_AND(t_26, b_1)), BS_XOR((BS_AND(t_28, b_0)), BS_XOR((BS_AND(t_29, b_2)), BS_XOR((BS_AND(t_29, b_1)), BS_XOR((BS_AND(t_29, b_0)), BS_XOR((BS_AND(t_30, b_0)), BS_XOR((BS_AND(t_32, b_0)), BS_XOR((BS_AND(t_33, b_0)), BS_XOR((BS_AND(t_34, b_0)), BS_XOR((BS_AND(t_35, b_2)), BS_XOR((BS_AND(t_35, b_1)), BS_XOR((BS_AND(t_36, b_1)), BS_XOR((BS_AND(t_36, b_0)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_38, b_1)), BS_XOR((BS_AND(t_39, b_0)), BS_XOR((BS_AND(t_41, b_1)), BS_XOR((BS_AND(BS_AND(t_2, t_20), b_0)), BS_XOR((BS_AND(t_43, b_0)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_47, b_0)), BS_XOR((BS_AND(t_49, b_1)), BS_XOR((BS_AND(t_51, b_0)), BS_XOR((BS_AND(t_52, b_1)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(t_53, b_0)), BS_XOR((BS_AND(t_54, b_0)), BS_XOR((BS_AND(t_55, b_0)), BS_XOR((BS_AND(t_25, t_20)), BS_XOR((BS_AND(t_25, t_22)), BS_XOR((BS_AND(t_25, t_24)), BS_XOR((BS_AND(t_26, t_22)), BS_XOR((BS_AND(t_29, t_22)), BS_XOR((BS_AND(t_29, t_24)), BS_XOR((BS_AND(t_32, t_24)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_38, t_24)), BS_XOR((BS_AND(t_41, t_24)), BS_XOR((BS_AND(t_49, t_24)), BS_XOR((BS_AND(t_52, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_1)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR((BS_AND(BS_AND(t_25, t_22), b_0)), (BS_AND(BS_AND(t_35, t_22), b_0)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[3] = BS_XOR((all1), BS_XOR((b_6), BS_XOR((b_3), BS_XOR((b_2), BS_XOR((t_0), BS_XOR((t_5), BS_XOR((t_6), BS_XOR((t_9), BS_XOR((t_10), BS_XOR((BS_AND(b_6, b_0)), BS_XOR((t_12), BS_XOR((t_16), BS_XOR((t_17), BS_XOR((t_18), BS_XOR((t_21), BS_XOR((t_22), BS_XOR((t_23), BS_XOR((BS_AND(t_0, b_5)), BS_XOR((BS_AND(t_0, b_4)), BS_XOR((BS_AND(t_0, b_3)), BS_XOR((BS_AND(t_0, b_2)), BS_XOR((BS_AND(t_0, b_1)), BS_XOR((BS_AND(t_0, b_0)), BS_XOR((BS_AND(t_1, b_2)), BS_XOR((BS_AND(t_1, b_1)), BS_XOR((BS_AND(t_2, b_3)), BS_XOR((BS_AND(t_2, b_1)), BS_XOR((BS_AND(t_3, b_2)), BS_XOR((BS_AND(t_3, b_1)), BS_XOR((BS_AND(t_3, b_0)), BS_XOR((BS_AND(t_4, b_1)), BS_XOR((BS_AND(t_6, b_0)), BS_XOR((BS_AND(t_7, b_3)), BS_XOR((BS_AND(t_7, b_1)), BS_XOR((BS_AND(t_8, b_2)), BS_XOR((BS_AND(t_8, b_0)), BS_XOR((BS_AND(t_9, b_1)), BS_XOR((BS_AND(t_9, b_0)), BS_XOR((BS_AND(t_10, b_0)), BS_XOR((BS_AND(t_11, b_1)), BS_XOR((BS_AND(t_11, b_0)), BS_XOR((BS_AND(t_12, b_2)), BS_XOR((BS_AND(t_12, b_1)), BS_XOR((BS_AND(t_12, b_0)), BS_XOR((BS_AND(t_13, b_0)), BS_XOR((BS_AND(t_14, b_0)), BS_XOR((BS_AND(t_15, b_1)), BS_XOR((BS_AND(t_16, b_1)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_17, b_0)), BS_XOR((BS_AND(t_19, b_1)), BS_XOR((BS_AND(t_19, b_0)), BS_XOR((BS_AND(t_22, b_0)), BS_XOR((t_25), BS_XOR((t_26), BS_XOR((t_27), BS_XOR((t_28), BS_XOR((t_29), BS_XOR((t_30), BS_XOR((BS_AND(t_0, t_18)), BS_XOR((BS_AND(t_0, t_21)), BS_XOR((t_38), BS_XOR((t_39), BS_XOR((BS_AND(t_1, t_24)), BS_XOR((t_42), BS_XOR((BS_AND(t_2, t_24)), BS_XOR((t_44), BS_XOR((t_45), BS_XOR((t_46), BS_XOR((BS_AND(t_6, t_21)), BS_XOR((BS_AND(t_6, t_23)), BS_XOR((BS_AND(t_6, t_24)), BS_XOR((BS_AND(t_7, t_21)), BS_XOR((t_51), BS_XOR((BS_AND(t_7, t_23)), BS_XOR((BS_AND(t_9, t_24)), BS_XOR((t_52), BS_XOR((t_53), BS_XOR((BS_AND(t_11, t_21)), BS_XOR((BS_AND(t_11, t_23)), BS_XOR((BS_AND(t_11, t_24)), BS_XOR((t_54), BS_XOR((BS_AND(t_12, t_23)), BS_XOR((BS_AND(t_13, t_24)), BS_XOR((t_55), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_16, t_24)), BS_XOR((BS_AND(t_19, t_24)), BS_XOR((BS_AND(t_25, b_2)), BS_XOR((BS_AND(t_25, b_1)), BS_XOR((BS_AND(t_25, b_0)), BS_XOR((BS_AND(t_26, b_1)), BS_XOR((BS_AND(t_27, b_0)), BS_XOR((BS_AND(t_29, b_2)), BS_XOR((BS_AND(t_30, b_1)), BS_XOR((BS_AND(t_30, b_0)), BS_XOR((BS_AND(t_31, b_0)), BS_XOR((BS_AND(t_32, b_1)), BS_XOR((BS_AND(t_34, b_0)), BS_XOR((BS_AND(t_35, b_2)), BS_XOR((BS_AND(t_36, b_1)), BS_XOR((BS_AND(t_36, b_0)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_39, b_0)), BS_XOR((BS_AND(t_41, b_1)), BS_XOR((BS_AND(t_42, b_0)), BS_XOR((BS_AND(t_45, b_1)), BS_XOR((BS_AND(t_45, b_0)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_49, b_0)), BS_XOR((BS_AND(t_51, b_0)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(BS_AND(t_11, t_22), b_0)), BS_XOR((BS_AND(t_55, b_0)), BS_XOR((BS_AND(t_25, t_20)), BS_XOR((BS_AND(t_25, t_21)), BS_XOR((BS_AND(t_26, t_23)), BS_XOR((BS_AND(t_29, t_22)), BS_XOR((BS_AND(t_29, t_23)), BS_XOR((BS_AND(t_29, t_24)), BS_XOR((BS_AND(t_30, t_24)), BS_XOR((BS_AND(t_32, t_24)), BS_XOR((BS_AND(t_35, t_22)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_44, t_22)), BS_XOR((BS_AND(t_44, t_23)), BS_XOR((BS_AND(t_44, t_24)), BS_XOR((BS_AND(t_46, t_24)), BS_XOR((BS_AND(t_49, t_24)), BS_XOR((BS_AND(t_52, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_0)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR((BS_AND(BS_AND(t_26, t_22), b_0)), BS_XOR((BS_AND(BS_AND(t_29, t_22), b_0)), BS_XOR((BS_AND(BS_AND(t_35, t_22), b_0)), (BS_AND(BS_AND(t_44, t_22), b_0)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[2] = BS_XOR((b_6), BS_XOR((b_5), BS_XOR((t_0), BS_XOR((t_1), BS_XOR((t_3), BS_XOR((t_4), BS_XOR((t_5), BS_XOR((BS_AND(b_7, b_0)), BS_XOR((t_6), BS_XOR((t_7), BS_XOR((t_8), BS_XOR((t_9), BS_XOR((BS_AND(b_6, b_0)), BS_XOR((t_13), BS_XOR((BS_AND(b_5, b_0)), BS_XOR((t_16), BS_XOR((t_18), BS_XOR((t_21), BS_XOR((t_24), BS_XOR((BS_AND(t_0, b_5)), BS_XOR((BS_AND(t_0, b_4)), BS_XOR((BS_AND(t_0, b_3)), BS_XOR((BS_AND(t_0, b_1)), BS_XOR((BS_AND(t_0, b_0)), BS_XOR((BS_AND(t_1, b_4)), BS_XOR((BS_AND(t_1, b_0)), BS_XOR((BS_AND(t_3, b_2)), BS_XOR((BS_AND(t_3, b_1)), BS_XOR((BS_AND(t_5, b_0)), BS_XOR((BS_AND(t_6, b_4)), BS_XOR((BS_AND(t_6, b_1)), BS_XOR((BS_AND(t_6, b_0)), BS_XOR((BS_AND(t_7, b_3)), BS_XOR((BS_AND(t_7, b_2)), BS_XOR((BS_AND(t_8, b_2)), BS_XOR((BS_AND(t_8, b_1)), BS_XOR((BS_AND(t_8, b_0)), BS_XOR((BS_AND(t_9, b_1)), BS_XOR((BS_AND(t_9, b_0)), BS_XOR((BS_AND(t_11, b_0)), BS_XOR((BS_AND(t_12, b_2)), BS_XOR((BS_AND(t_12, b_0)), BS_XOR((BS_AND(t_13, b_1)), BS_XOR((BS_AND(t_13, b_0)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_17, b_0)), BS_XOR((BS_AND(t_19, b_0)), BS_XOR((BS_AND(t_20, b_0)), BS_XOR((BS_AND(t_22, b_0)), BS_XOR((t_25), BS_XOR((t_26), BS_XOR((t_27), BS_XOR((t_29), BS_XOR((BS_AND(t_0, t_18)), BS_XOR((t_32), BS_XOR((t_33), BS_XOR((BS_AND(t_0, t_21)), BS_XOR((BS_AND(t_0, t_24)), BS_XOR((t_35), BS_XOR((t_37), BS_XOR((BS_AND(t_1, t_18)), BS_XOR((t_39), BS_XOR((BS_AND(t_1, t_21)), BS_XOR((t_40), BS_XOR((BS_AND(t_1, t_23)), BS_XOR((BS_AND(t_2, t_20)), BS_XOR((BS_AND(t_2, t_24)), BS_XOR((BS_AND(t_3, t_23)), BS_XOR((t_44), BS_XOR((t_45), BS_XOR((t_47), BS_XOR((BS_AND(t_6, t_21)), BS_XOR((t_48), BS_XOR((BS_AND(t_6, t_23)), BS_XOR((t_49), BS_XOR((t_50), BS_XOR((BS_AND(t_7, t_21)), BS_XOR((t_51), BS_XOR((BS_AND(t_7, t_23)), BS_XOR((BS_AND(t_7, t_24)), BS_XOR((BS_AND(t_8, t_24)), BS_XOR((t_52), BS_XOR((t_53), BS_XOR((BS_AND(t_12, t_24)), BS_XOR((BS_AND(t_13, t_24)), BS_XOR((BS_AND(t_15, t_24)), BS_XOR((BS_AND(t_19, t_24)), BS_XOR((BS_AND(t_25, b_1)), BS_XOR((BS_AND(t_26, b_2)), BS_XOR((BS_AND(t_26, b_1)), BS_XOR((BS_AND(t_29, b_2)), BS_XOR((BS_AND(t_32, b_0)), BS_XOR((BS_AND(t_33, b_0)), BS_XOR((BS_AND(t_34, b_0)), BS_XOR((BS_AND(t_35, b_2)), BS_XOR((BS_AND(t_36, b_1)), BS_XOR((BS_AND(t_36, b_0)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_39, b_0)), BS_XOR((BS_AND(t_40, b_0)), BS_XOR((BS_AND(t_41, b_1)), BS_XOR((BS_AND(BS_AND(t_2, t_20), b_0)), BS_XOR((BS_AND(t_43, b_0)), BS_XOR((BS_AND(t_44, b_1)), BS_XOR((BS_AND(t_45, b_1)), BS_XOR((BS_AND(t_45, b_0)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_47, b_0)), BS_XOR((BS_AND(t_48, b_0)), BS_XOR((BS_AND(t_50, b_0)), BS_XOR((BS_AND(t_51, b_0)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(t_54, b_0)), BS_XOR((BS_AND(t_25, t_19)), BS_XOR((BS_AND(t_25, t_20)), BS_XOR((BS_AND(t_25, t_21)), BS_XOR((BS_AND(t_25, t_22)), BS_XOR((BS_AND(t_26, t_22)), BS_XOR((BS_AND(t_26, t_23)), BS_XOR((BS_AND(t_26, t_24)), BS_XOR((BS_AND(t_29, t_22)), BS_XOR((BS_AND(t_29, t_23)), BS_XOR((BS_AND(t_30, t_24)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_41, t_24)), BS_XOR((BS_AND(t_44, t_22)), BS_XOR((BS_AND(t_44, t_24)), BS_XOR((BS_AND(t_45, t_24)), BS_XOR((BS_AND(t_49, t_24)), BS_XOR((BS_AND(t_52, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_19), b_1)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), (BS_AND(BS_AND(t_35, t_22), b_0)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[1] = BS_XOR((all1), BS_XOR((b_7), BS_XOR((b_4), BS_XOR((b_1), BS_XOR((t_4), BS_XOR((t_6), BS_XOR((t_9), BS_XOR((t_11), BS_XOR((t_12), BS_XOR((t_13), BS_XOR((t_15), BS_XOR((t_17), BS_XOR((t_18), BS_XOR((t_23), BS_XOR((t_24), BS_XOR((BS_AND(t_0, b_4)), BS_XOR((BS_AND(t_0, b_1)), BS_XOR((BS_AND(t_1, b_4)), BS_XOR((BS_AND(t_1, b_2)), BS_XOR((BS_AND(t_1, b_1)), BS_XOR((BS_AND(t_1, b_0)), BS_XOR((BS_AND(t_2, b_1)), BS_XOR((BS_AND(t_2, b_0)), BS_XOR((BS_AND(t_3, b_2)), BS_XOR((BS_AND(t_3, b_0)), BS_XOR((BS_AND(t_4, b_1)), BS_XOR((BS_AND(t_4, b_0)), BS_XOR((BS_AND(t_5, b_0)), BS_XOR((BS_AND(t_6, b_4)), BS_XOR((BS_AND(t_7, b_0)), BS_XOR((BS_AND(t_8, b_0)), BS_XOR((BS_AND(t_10, b_0)), BS_XOR((BS_AND(t_11, b_2)), BS_XOR((BS_AND(t_12, b_2)), BS_XOR((BS_AND(t_12, b_0)), BS_XOR((BS_AND(t_13, b_0)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_19, b_0)), BS_XOR((BS_AND(t_22, b_0)), BS_XOR((t_28), BS_XOR((BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_29), BS_XOR((BS_AND(t_0, t_21)), BS_XOR((BS_AND(t_0, t_24)), BS_XOR((t_38), BS_XOR((t_39), BS_XOR((BS_AND(t_1, t_21)), BS_XOR((t_40), BS_XOR((BS_AND(t_1, t_23)), BS_XOR((BS_AND(t_1, t_24)), BS_XOR((BS_AND(t_2, t_21)), BS_XOR((BS_AND(t_2, t_23)), BS_XOR((BS_AND(t_3, t_23)), BS_XOR((BS_AND(t_4, t_24)), BS_XOR((t_45), BS_XOR((t_46), BS_XOR((t_47), BS_XOR((BS_AND(t_6, t_21)), BS_XOR((BS_AND(t_6, t_23)), BS_XOR((BS_AND(t_6, t_24)), BS_XOR((BS_AND(t_7, t_21)), BS_XOR((t_51), BS_XOR((BS_AND(t_7, t_24)), BS_XOR((BS_AND(t_8, t_23)), BS_XOR((BS_AND(t_8, t_24)), BS_XOR((BS_AND(t_9, t_24)), BS_XOR((t_53), BS_XOR((BS_AND(t_11, t_23)), BS_XOR((t_54), BS_XOR((BS_AND(t_12, t_24)), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_16, t_24)), BS_XOR((BS_AND(t_19, t_24)), BS_XOR((BS_AND(t_25, b_3)), BS_XOR((BS_AND(t_25, b_1)), BS_XOR((BS_AND(t_27, b_0)), BS_XOR((BS_AND(t_29, b_2)), BS_XOR((BS_AND(t_29, b_1)), BS_XOR((BS_AND(t_30, b_1)), BS_XOR((BS_AND(t_35, b_1)), BS_XOR((BS_AND(t_36, b_1)), BS_XOR((BS_AND(t_36, b_0)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_41, b_0)), BS_XOR((BS_AND(t_42, b_0)), BS_XOR((BS_AND(t_43, b_0)), BS_XOR((BS_AND(t_44, b_2)), BS_XOR((BS_AND(t_44, b_0)), BS_XOR((BS_AND(t_45, b_1)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_46, b_0)), BS_XOR((BS_AND(t_47, b_0)), BS_XOR((BS_AND(t_49, b_1)), BS_XOR((BS_AND(t_50, b_0)), BS_XOR((BS_AND(t_51, b_0)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(t_53, b_0)), BS_XOR((BS_AND(BS_AND(t_11, t_22), b_0)), BS_XOR((BS_AND(t_55, b_0)), BS_XOR((BS_AND(t_25, t_19)), BS_XOR((BS_AND(t_25, t_20)), BS_XOR((BS_AND(t_25, t_21)), BS_XOR((BS_AND(t_25, t_22)), BS_XOR((BS_AND(t_25, t_24)), BS_XOR((BS_AND(t_26, t_22)), BS_XOR((BS_AND(t_26, t_24)), BS_XOR((BS_AND(t_29, t_23)), BS_XOR((BS_AND(t_30, t_24)), BS_XOR((BS_AND(t_35, t_23)), BS_XOR((BS_AND(t_35, t_24)), BS_XOR((BS_AND(t_36, t_24)), BS_XOR((BS_AND(t_38, t_24)), BS_XOR((BS_AND(t_49, t_24)), BS_XOR((BS_AND(t_52, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR((BS_AND(BS_AND(t_26, t_22), b_0)), (BS_AND(BS_AND(t_44, t_22), b_0)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
      out[0] = BS_XOR((b_7), BS_XOR((b_3), BS_XOR((b_2), BS_XOR((t_0), BS_XOR((t_3), BS_XOR((t_4), BS_XOR((t_7), BS_XOR((BS_AND(b_6, b_0)), BS_XOR((t_11), BS_XOR((t_12), BS_XOR((t_14), BS_XOR((t_15), BS_XOR((t_16), BS_XOR((t_17), BS_XOR((t_18), BS_XOR((t_22), BS_XOR((BS_AND(t_0, b_5)), BS_XOR((BS_AND(t_0, b_3)), BS_XOR((BS_AND(t_0, b_2)), BS_XOR((BS_AND(t_0, b_1)), BS_XOR((BS_AND(t_0, b_0)), BS_XOR((BS_AND(t_1, b_2)), BS_XOR((BS_AND(t_1, b_1)), BS_XOR((BS_AND(t_1, b_0)), BS_XOR((BS_AND(t_2, b_0)), BS_XOR((BS_AND(t_4, b_1)), BS_XOR((BS_AND(t_5, b_0)), BS_XOR((BS_AND(t_6, b_1)), BS_XOR((BS_AND(t_7, b_2)), BS_XOR((BS_AND(t_7, b_1)), BS_XOR((BS_AND(t_9, b_1)), BS_XOR((BS_AND(t_10, b_0)), BS_XOR((BS_AND(t_11, b_3)), BS_XOR((BS_AND(t_11, b_2)), BS_XOR((BS_AND(t_11, b_0)), BS_XOR((BS_AND(t_12, b_0)), BS_XOR((BS_AND(t_15, b_2)), BS_XOR((BS_AND(t_15, b_1)), BS_XOR((BS_AND(t_15, b_0)), BS_XOR((BS_AND(t_16, b_1)), BS_XOR((BS_AND(t_16, b_0)), BS_XOR((BS_AND(t_17, b_0)), BS_XOR((BS_AND(t_19, b_1)), BS_XOR((t_26), BS_XOR((t_28), BS_XOR((BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_34), BS_XOR((t_36), BS_XOR((BS_AND(t_1, t_18)), BS_XOR((t_38), BS_XOR((t_39), BS_XOR((BS_AND(t_1, t_21)), BS_XOR((t_40), BS_XOR((BS_AND(t_2, t_20)), BS_XOR((t_42), BS_XOR((BS_AND(t_2, t_23)), BS_XOR((BS_AND(t_2, t_24)), BS_XOR((BS_AND(t_3, t_23)), BS_XOR((BS_AND(t_4, t_24)), BS_XOR((BS_AND(t_6, t_18)), BS_XOR((t_48), BS_XOR((BS_AND(t_6, t_24)), BS_XOR((t_50), BS_XOR((BS_AND(t_7, t_21)), BS_XOR((BS_AND(t_7, t_23)), BS_XOR((BS_AND(t_8, t_23)), BS_XOR((BS_AND(t_8, t_24)), BS_XOR((BS_AND(t_9, t_24)), BS_XOR((t_52), BS_XOR((BS_AND(t_11, t_21)), BS_XOR((BS_AND(t_11, t_23)), BS_XOR((BS_AND(t_11, t_24)), BS_XOR((BS_AND(t_12, t_24)), BS_XOR((BS_AND(t_15, t_23)), BS_XOR((BS_AND(t_15, t_24)), BS_XOR((BS_AND(t_25, b_2)), BS_XOR((BS_AND(t_25, b_1)), BS_XOR((BS_AND(t_26, b_0)), BS_XOR((BS_AND(t_27, b_1)), BS_XOR((BS_AND(t_27, b_0)), BS_XOR((BS_AND(t_28, b_0)), BS_XOR((BS_AND(t_29, b_0)), BS_XOR((BS_AND(t_30, b_0)), BS_XOR((BS_AND(t_31, b_0)), BS_XOR((BS_AND(t_32, b_0)), BS_XOR((BS_AND(t_33, b_0)), BS_XOR((BS_AND(t_34, b_0)), BS_XOR((BS_AND(t_35, b_1)), BS_XOR((BS_AND(t_35, b_0)), BS_XOR((BS_AND(t_36, b_1)), BS_XOR((BS_AND(t_37, b_0)), BS_XOR((BS_AND(t_38, b_0)), BS_XOR((BS_AND(t_40, b_0)), BS_XOR((BS_AND(t_41, b_0)), BS_XOR((BS_AND(BS_AND(t_2, t_20), b_0)), BS_XOR((BS_AND(t_42, b_0)), BS_XOR((BS_AND(t_43, b_0)), BS_XOR((BS_AND(t_44, b_0)), BS_XOR((BS_AND(BS_AND(t_6, t_17), b_0)), BS_XOR((BS_AND(t_46, b_1)), BS_XOR((BS_AND(t_46, b_0)), BS_XOR((BS_AND(t_47, b_0)), BS_XOR((BS_AND(t_49, b_1)), BS_XOR((BS_AND(t_49, b_0)), BS_XOR((BS_AND(t_50, b_0)), BS_XOR((BS_AND(t_52, b_0)), BS_XOR((BS_AND(t_53, b_0)), BS_XOR((BS_AND(t_54, b_0)), BS_XOR((BS_AND(t_55, b_0)), BS_XOR((BS_AND(t_25, t_20)), BS_XOR((BS_AND(t_25, t_21)), BS_XOR((BS_AND(t_25, t_23)), BS_XOR((BS_AND(t_25, t_24)), BS_XOR((BS_AND(t_26, t_22)), BS_XOR((BS_AND(t_29, t_22)), BS_XOR((BS_AND(t_29, t_23)), BS_XOR((BS_AND(t_29, t_24)), BS_XOR((BS_AND(t_32, t_24)), BS_XOR((BS_AND(t_36, t_24)), BS_XOR((BS_AND(t_38, t_24)), BS_XOR((BS_AND(t_41, t_24)), BS_XOR((BS_AND(t_44, t_23)), BS_XOR((BS_AND(t_44, t_24)), BS_XOR((BS_AND(t_45, t_24)), BS_XOR((BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR((BS_AND(BS_AND(t_26, t_22), b_0)), BS_XOR((BS_AND(BS_AND(t_35, t_22), b_0)), (BS_AND(BS_AND(t_44, t_22), b_0)))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))))));
#elif BOOLMODE==1
      /* da_diett XOR - pairs of variables */
      out[7] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((b_5), (b_4)), BS_XOR((b_3), (b_0))), BS_XOR(BS_XOR((t_0), (t_4)), BS_XOR((t_5), BS_AND(b_7, b_0)))), BS_XOR(BS_XOR(BS_XOR((t_6), (t_7)), BS_XOR((t_8), (t_9))), BS_XOR(BS_XOR((t_10), (t_11)), BS_XOR((t_12), (t_14))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_15), (t_16)), BS_XOR((t_17), (t_21))), BS_XOR(BS_XOR((t_22), BS_AND(t_0, b_3)), BS_XOR(BS_AND(t_1, b_3), BS_AND(t_1, b_2)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_1, b_1), BS_AND(t_2, b_3)), BS_XOR(BS_AND(t_2, b_1), BS_AND(t_3, b_1))), BS_XOR(BS_XOR(BS_AND(t_4, b_1), BS_AND(t_4, b_0)), BS_XOR(BS_AND(t_6, b_4), BS_AND(t_6, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_7, b_1), BS_AND(t_8, b_0)), BS_XOR(BS_AND(t_9, b_1), BS_AND(t_12, b_0))), BS_XOR(BS_XOR(BS_AND(t_14, b_0), BS_AND(t_15, b_1)), BS_XOR(BS_AND(t_15, b_0), BS_AND(t_16, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_16, b_0), BS_AND(t_20, b_0)), BS_XOR((t_26), BS_AND(BS_AND(t_0, b_5), b_0))), BS_XOR(BS_XOR((t_30), (t_31)), BS_XOR((t_32), BS_AND(t_0, t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_35), (t_36)), BS_XOR(BS_AND(t_1, t_18), (t_38))), BS_XOR(BS_XOR(BS_AND(t_1, t_21), BS_AND(t_1, t_23)), BS_XOR((t_41), BS_AND(t_2, t_20)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_2, t_21), (t_42)), BS_XOR(BS_AND(t_2, t_23), (t_43))), BS_XOR(BS_XOR(BS_AND(t_3, t_23), BS_AND(t_3, t_24)), BS_XOR(BS_AND(t_4, t_24), BS_AND(t_6, t_17))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_47), BS_AND(t_6, t_21)), BS_XOR(BS_AND(t_6, t_24), (t_49))), BS_XOR(BS_XOR(BS_AND(t_7, t_21), (t_51)), BS_XOR(BS_AND(t_7, t_23), BS_AND(t_8, t_23)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_9, t_24), (t_53)), BS_XOR(BS_AND(t_11, t_21), BS_AND(t_11, t_24))), BS_XOR(BS_XOR((t_54), BS_AND(t_15, t_23)), BS_XOR(BS_AND(t_15, t_24), BS_AND(t_16, t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_19, t_24), BS_AND(t_25, b_3)), BS_XOR(BS_AND(t_26, b_1), BS_AND(t_27, b_1))), BS_XOR(BS_XOR(BS_AND(t_28, b_0), BS_AND(t_29, b_2)), BS_XOR(BS_AND(t_30, b_0), BS_AND(t_31, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_32, b_0), BS_AND(t_33, b_0)), BS_XOR(BS_AND(t_34, b_0), BS_AND(t_37, b_0))), BS_XOR(BS_XOR(BS_AND(t_38, b_1), BS_AND(t_41, b_0)), BS_XOR(BS_AND(BS_AND(t_2, t_20), b_0), BS_AND(t_44, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_45, b_0), BS_AND(t_46, b_1)), BS_XOR(BS_AND(t_46, b_0), BS_AND(t_48, b_0))), BS_XOR(BS_XOR(BS_AND(t_49, b_1), BS_AND(t_49, b_0)), BS_XOR(BS_AND(t_50, b_0), BS_AND(BS_AND(t_8, t_22), b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_52, b_0), BS_AND(t_53, b_0)), BS_XOR(BS_AND(t_54, b_0), BS_AND(t_55, b_0))), BS_XOR(BS_XOR(BS_AND(t_25, t_19), BS_AND(t_25, t_21)), BS_XOR(BS_AND(t_25, t_22), BS_AND(t_25, t_23))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_25, t_24), BS_AND(t_26, t_23)), BS_XOR(BS_AND(t_27, t_24), BS_AND(t_29, t_23))), BS_XOR(BS_XOR(BS_AND(t_32, t_24), BS_AND(t_35, t_22)), BS_XOR(BS_AND(t_35, t_23), BS_AND(t_36, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_41, t_24), BS_AND(t_44, t_24)), BS_XOR(BS_AND(t_49, t_24), BS_AND(BS_AND(t_25, t_19), b_1))), BS_XOR(BS_XOR(BS_AND(BS_AND(t_25, t_19), b_0), BS_AND(BS_AND(t_25, t_20), b_0)), BS_AND(BS_AND(t_25, t_22), b_0)))))));
      out[6] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((b_4), (b_1)), BS_XOR((b_0), (t_0))), BS_XOR(BS_XOR(BS_AND(b_7, b_0), (t_6)), BS_XOR((t_9), (t_10)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(b_6, b_0), (t_12)), BS_XOR((t_13), (t_15))), BS_XOR(BS_XOR((t_16), (t_17)), BS_XOR((t_22), (t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_0, b_5), BS_AND(t_0, b_4)), BS_XOR(BS_AND(t_0, b_1), BS_AND(t_0, b_0))), BS_XOR(BS_XOR(BS_AND(t_1, b_4), BS_AND(t_1, b_3)), BS_XOR(BS_AND(t_2, b_1), BS_AND(t_3, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_3, b_0), BS_AND(t_6, b_4)), BS_XOR(BS_AND(t_6, b_0), BS_AND(t_7, b_3))), BS_XOR(BS_XOR(BS_AND(t_7, b_2), BS_AND(t_7, b_1)), BS_XOR(BS_AND(t_7, b_0), BS_AND(t_8, b_1)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_8, b_0), BS_AND(t_11, b_3)), BS_XOR(BS_AND(t_11, b_0), BS_AND(t_12, b_2))), BS_XOR(BS_XOR(BS_AND(t_12, b_1), BS_AND(t_12, b_0)), BS_XOR(BS_AND(t_13, b_1), BS_AND(t_13, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_15, b_2), BS_AND(t_15, b_0)), BS_XOR(BS_AND(t_16, b_0), BS_AND(t_17, b_0))), BS_XOR(BS_XOR((t_25), BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_29), BS_AND(t_0, t_18))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_32), (t_33)), BS_XOR(BS_AND(t_0, t_21), (t_34))), BS_XOR(BS_XOR(BS_AND(t_0, t_24), (t_36)), BS_XOR((t_37), (t_39)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_1, t_21), (t_40)), BS_XOR(BS_AND(t_1, t_24), BS_AND(t_2, t_21))), BS_XOR(BS_XOR((t_43), BS_AND(t_3, t_24)), BS_XOR((t_45), BS_AND(t_6, t_17))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_48), BS_AND(t_7, t_24)), BS_XOR(BS_AND(t_8, t_23), BS_AND(t_8, t_24))), BS_XOR(BS_XOR(BS_AND(t_9, t_24), (t_52)), BS_XOR((t_53), BS_AND(t_11, t_24)))), BS_XOR(BS_XOR(BS_XOR((t_54), (t_55)), BS_XOR(BS_AND(t_15, t_23), BS_AND(t_15, t_24))), BS_XOR(BS_XOR(BS_AND(t_26, b_2), BS_AND(t_26, b_1)), BS_XOR(BS_AND(t_26, b_0), BS_AND(t_27, b_1))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_27, b_0), BS_AND(t_29, b_0)), BS_XOR(BS_AND(t_30, b_0), BS_AND(t_31, b_0))), BS_XOR(BS_XOR(BS_AND(t_32, b_1), BS_AND(t_35, b_2)), BS_XOR(BS_AND(t_35, b_0), BS_AND(t_36, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_37, b_0), BS_AND(t_38, b_0)), BS_XOR(BS_AND(t_39, b_0), BS_AND(t_40, b_0))), BS_XOR(BS_XOR(BS_AND(t_42, b_0), BS_AND(t_43, b_0)), BS_XOR(BS_AND(t_44, b_2), BS_AND(t_44, b_1)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_44, b_0), BS_AND(t_45, b_1)), BS_XOR(BS_AND(t_45, b_0), BS_AND(BS_AND(t_6, t_17), b_0))), BS_XOR(BS_XOR(BS_AND(t_46, b_0), BS_AND(t_47, b_0)), BS_XOR(BS_AND(t_48, b_0), BS_AND(t_49, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_50, b_0), BS_AND(BS_AND(t_8, t_22), b_0)), BS_XOR(BS_AND(t_52, b_0), BS_AND(t_54, b_0))), BS_XOR(BS_XOR(BS_AND(t_25, t_19), BS_AND(t_25, t_20)), BS_XOR(BS_AND(t_25, t_23), BS_AND(t_27, t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_29, t_23), BS_AND(t_29, t_24)), BS_XOR(BS_AND(t_30, t_24), BS_AND(t_32, t_24))), BS_XOR(BS_XOR(BS_AND(t_35, t_23), BS_AND(t_35, t_24)), BS_XOR(BS_AND(t_38, t_24), BS_AND(t_44, t_22)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_45, t_24), BS_AND(t_52, t_24)), BS_XOR(BS_AND(BS_AND(t_25, t_19), b_1), BS_AND(BS_AND(t_25, t_19), b_0))), BS_XOR(BS_XOR(BS_AND(BS_AND(t_25, t_20), b_0), BS_AND(BS_AND(t_26, t_22), b_0)), BS_AND(BS_AND(t_29, t_22), b_0)))))));
      out[5] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((all1), (b_6)), BS_XOR((b_3), (t_0))), BS_XOR(BS_XOR((t_1), (t_3)), BS_XOR((t_4), (t_6)))), BS_XOR(BS_XOR(BS_XOR((t_7), (t_9)), BS_XOR((t_10), BS_AND(b_6, b_0))), BS_XOR(BS_XOR((t_13), (t_15)), BS_XOR((t_16), (t_19))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_20), (t_22)), BS_XOR(BS_AND(t_0, b_0), BS_AND(t_1, b_3))), BS_XOR(BS_XOR(BS_AND(t_2, b_0), BS_AND(t_3, b_2)), BS_XOR(BS_AND(t_3, b_0), BS_AND(t_5, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_6, b_4), BS_AND(t_6, b_2)), BS_XOR(BS_AND(t_7, b_1), BS_AND(t_7, b_0))), BS_XOR(BS_XOR(BS_AND(t_8, b_2), BS_AND(t_8, b_1)), BS_XOR(BS_AND(t_9, b_0), BS_AND(t_11, b_2)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_13, b_1), BS_AND(t_14, b_0)), BS_XOR(BS_AND(t_15, b_2), BS_AND(t_15, b_0))), BS_XOR(BS_XOR(BS_AND(t_16, b_0), BS_AND(t_17, b_0)), BS_XOR((t_27), (t_28)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(BS_AND(t_0, b_5), b_0), (t_29)), BS_XOR((t_30), (t_31))), BS_XOR(BS_XOR(BS_AND(t_0, t_18), (t_32)), BS_XOR(BS_AND(t_0, t_24), (t_35))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_37), BS_AND(t_1, t_18)), BS_XOR((t_38), (t_39))), BS_XOR(BS_XOR((t_40), (t_41)), BS_XOR(BS_AND(t_2, t_21), (t_42)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_2, t_23), BS_AND(t_2, t_24)), BS_XOR((t_43), (t_44))), BS_XOR(BS_XOR((t_45), BS_AND(t_6, t_17)), BS_XOR(BS_AND(t_6, t_18), (t_46))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_47), (t_48)), BS_XOR(BS_AND(t_6, t_23), BS_AND(t_6, t_24))), BS_XOR(BS_XOR((t_49), (t_50)), BS_XOR(BS_AND(t_7, t_21), BS_AND(t_8, t_22)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_8, t_24), BS_AND(t_11, t_21)), BS_XOR(BS_AND(t_11, t_23), BS_AND(t_11, t_24))), BS_XOR(BS_XOR((t_54), BS_AND(t_12, t_24)), BS_XOR((t_55), BS_AND(t_15, t_23))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_15, t_24), BS_AND(t_19, t_24)), BS_XOR(BS_AND(t_25, b_1), BS_AND(t_25, b_0))), BS_XOR(BS_XOR(BS_AND(t_26, b_2), BS_AND(t_29, b_2)), BS_XOR(BS_AND(t_30, b_0), BS_AND(t_31, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_32, b_0), BS_AND(t_33, b_0)), BS_XOR(BS_AND(t_35, b_2), BS_AND(t_35, b_1))), BS_XOR(BS_XOR(BS_AND(t_38, b_0), BS_AND(t_40, b_0)), BS_XOR(BS_AND(t_41, b_1), BS_AND(t_44, b_2)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_45, b_1), BS_AND(BS_AND(t_6, t_17), b_0)), BS_XOR(BS_AND(t_46, b_1), BS_AND(t_46, b_0))), BS_XOR(BS_XOR(BS_AND(t_47, b_0), BS_AND(t_49, b_0)), BS_XOR(BS_AND(t_50, b_0), BS_AND(t_51, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_52, b_1), BS_AND(t_53, b_0)), BS_XOR(BS_AND(BS_AND(t_11, t_22), b_0), BS_AND(t_54, b_0))), BS_XOR(BS_XOR(BS_AND(t_55, b_0), BS_AND(t_25, t_19)), BS_XOR(BS_AND(t_25, t_23), BS_AND(t_25, t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_26, t_23), BS_AND(t_27, t_24)), BS_XOR(BS_AND(t_29, t_22), BS_AND(t_29, t_24))), BS_XOR(BS_XOR(BS_AND(t_30, t_24), BS_AND(t_35, t_23)), BS_XOR(BS_AND(t_36, t_24), BS_AND(t_38, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_41, t_24), BS_AND(t_44, t_22)), BS_XOR(BS_AND(t_44, t_24), BS_AND(t_52, t_24))), BS_XOR(BS_XOR(BS_AND(BS_AND(t_25, t_19), b_1), BS_AND(BS_AND(t_25, t_20), b_0)), BS_XOR(BS_AND(BS_AND(t_29, t_22), b_0), BS_AND(BS_AND(t_44, t_22), b_0))))))));
      out[4] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((all1), (b_7)), BS_XOR((b_4), (b_3))), BS_XOR(BS_XOR((b_1), (b_0)), BS_XOR((t_0), (t_1)))), BS_XOR(BS_XOR(BS_XOR((t_2), (t_3)), BS_XOR((t_5), (t_6))), BS_XOR(BS_XOR((t_7), (t_8)), BS_XOR((t_11), (t_13))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(b_5, b_0), (t_15)), BS_XOR((t_17), (t_18))), BS_XOR(BS_XOR((t_19), (t_20)), BS_XOR((t_21), BS_AND(t_0, b_4)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_0, b_3), BS_AND(t_0, b_1)), BS_XOR(BS_AND(t_0, b_0), BS_AND(t_1, b_2))), BS_XOR(BS_XOR(BS_AND(t_1, b_1), BS_AND(t_2, b_2)), BS_XOR(BS_AND(t_3, b_0), BS_AND(t_6, b_1)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_6, b_0), BS_AND(t_7, b_2)), BS_XOR(BS_AND(t_7, b_0), BS_AND(t_8, b_2))), BS_XOR(BS_XOR(BS_AND(t_10, b_0), BS_AND(t_11, b_1)), BS_XOR(BS_AND(t_13, b_1), BS_AND(t_13, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_15, b_1), BS_AND(t_15, b_0)), BS_XOR(BS_AND(t_16, b_0), BS_AND(t_17, b_0))), BS_XOR(BS_XOR(BS_AND(t_19, b_0), BS_AND(t_20, b_0)), BS_XOR((t_27), (t_28))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_29), (t_31)), BS_XOR((t_33), BS_AND(t_0, t_21))), BS_XOR(BS_XOR((t_34), BS_AND(t_0, t_23)), BS_XOR(BS_AND(t_0, t_24), (t_35)))), BS_XOR(BS_XOR(BS_XOR((t_39), (t_40)), BS_XOR(BS_AND(t_1, t_24), (t_43))), BS_XOR(BS_XOR(BS_AND(t_3, t_23), BS_AND(t_3, t_24)), BS_XOR(BS_AND(t_4, t_24), (t_44))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_45), (t_48)), BS_XOR(BS_AND(t_6, t_23), BS_AND(t_6, t_24))), BS_XOR(BS_XOR((t_49), (t_50)), BS_XOR(BS_AND(t_8, t_22), BS_AND(t_9, t_24)))), BS_XOR(BS_XOR(BS_XOR((t_53), BS_AND(t_11, t_21)), BS_XOR(BS_AND(t_11, t_23), (t_54))), BS_XOR(BS_XOR(BS_AND(t_12, t_24), (t_55)), BS_XOR(BS_AND(t_15, t_23), BS_AND(t_15, t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_16, t_24), BS_AND(t_25, b_1)), BS_XOR(BS_AND(t_26, b_1), BS_AND(t_28, b_0))), BS_XOR(BS_XOR(BS_AND(t_29, b_2), BS_AND(t_29, b_1)), BS_XOR(BS_AND(t_29, b_0), BS_AND(t_30, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_32, b_0), BS_AND(t_33, b_0)), BS_XOR(BS_AND(t_34, b_0), BS_AND(t_35, b_2))), BS_XOR(BS_XOR(BS_AND(t_35, b_1), BS_AND(t_36, b_1)), BS_XOR(BS_AND(t_36, b_0), BS_AND(t_37, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_38, b_1), BS_AND(t_39, b_0)), BS_XOR(BS_AND(t_41, b_1), BS_AND(BS_AND(t_2, t_20), b_0))), BS_XOR(BS_XOR(BS_AND(t_43, b_0), BS_AND(t_46, b_1)), BS_XOR(BS_AND(t_47, b_0), BS_AND(t_49, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_51, b_0), BS_AND(t_52, b_1)), BS_XOR(BS_AND(t_52, b_0), BS_AND(t_53, b_0))), BS_XOR(BS_XOR(BS_AND(t_54, b_0), BS_AND(t_55, b_0)), BS_XOR(BS_AND(t_25, t_20), BS_AND(t_25, t_22))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_25, t_24), BS_AND(t_26, t_22)), BS_XOR(BS_AND(t_29, t_22), BS_AND(t_29, t_24))), BS_XOR(BS_XOR(BS_AND(t_32, t_24), BS_AND(t_35, t_23)), BS_XOR(BS_AND(t_38, t_24), BS_AND(t_41, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_49, t_24), BS_AND(t_52, t_24)), BS_XOR(BS_AND(BS_AND(t_25, t_19), b_1), BS_AND(BS_AND(t_25, t_20), b_0))), BS_XOR(BS_AND(BS_AND(t_25, t_22), b_0), BS_AND(BS_AND(t_35, t_22), b_0)))))));
      out[3] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((all1), (b_6)), BS_XOR((b_3), (b_2))), BS_XOR(BS_XOR((t_0), (t_5)), BS_XOR((t_6), (t_9)))), BS_XOR(BS_XOR(BS_XOR((t_10), BS_AND(b_6, b_0)), BS_XOR((t_12), (t_16))), BS_XOR(BS_XOR((t_17), (t_18)), BS_XOR((t_21), (t_22))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_23), BS_AND(t_0, b_5)), BS_XOR(BS_AND(t_0, b_4), BS_AND(t_0, b_3))), BS_XOR(BS_XOR(BS_AND(t_0, b_2), BS_AND(t_0, b_1)), BS_XOR(BS_AND(t_0, b_0), BS_AND(t_1, b_2)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_1, b_1), BS_AND(t_2, b_3)), BS_XOR(BS_AND(t_2, b_1), BS_AND(t_3, b_2))), BS_XOR(BS_XOR(BS_AND(t_3, b_1), BS_AND(t_3, b_0)), BS_XOR(BS_AND(t_4, b_1), BS_AND(t_6, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_7, b_3), BS_AND(t_7, b_1)), BS_XOR(BS_AND(t_8, b_2), BS_AND(t_8, b_0))), BS_XOR(BS_XOR(BS_AND(t_9, b_1), BS_AND(t_9, b_0)), BS_XOR(BS_AND(t_10, b_0), BS_AND(t_11, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_11, b_0), BS_AND(t_12, b_2)), BS_XOR(BS_AND(t_12, b_1), BS_AND(t_12, b_0))), BS_XOR(BS_XOR(BS_AND(t_13, b_0), BS_AND(t_14, b_0)), BS_XOR(BS_AND(t_15, b_1), BS_AND(t_16, b_1))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_16, b_0), BS_AND(t_17, b_0)), BS_XOR(BS_AND(t_19, b_1), BS_AND(t_19, b_0))), BS_XOR(BS_XOR(BS_AND(t_22, b_0), (t_25)), BS_XOR((t_26), (t_27)))), BS_XOR(BS_XOR(BS_XOR((t_28), (t_29)), BS_XOR((t_30), BS_AND(t_0, t_18))), BS_XOR(BS_XOR(BS_AND(t_0, t_21), (t_38)), BS_XOR((t_39), BS_AND(t_1, t_24))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_42), BS_AND(t_2, t_24)), BS_XOR((t_44), (t_45))), BS_XOR(BS_XOR((t_46), BS_AND(t_6, t_21)), BS_XOR(BS_AND(t_6, t_23), BS_AND(t_6, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_7, t_21), (t_51)), BS_XOR(BS_AND(t_7, t_23), BS_AND(t_9, t_24))), BS_XOR(BS_XOR((t_52), (t_53)), BS_XOR(BS_AND(t_11, t_21), BS_AND(t_11, t_23))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_11, t_24), (t_54)), BS_XOR(BS_AND(t_12, t_23), BS_AND(t_13, t_24))), BS_XOR(BS_XOR((t_55), BS_AND(t_15, t_23)), BS_XOR(BS_AND(t_16, t_24), BS_AND(t_19, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_25, b_2), BS_AND(t_25, b_1)), BS_XOR(BS_AND(t_25, b_0), BS_AND(t_26, b_1))), BS_XOR(BS_XOR(BS_AND(t_27, b_0), BS_AND(t_29, b_2)), BS_XOR(BS_AND(t_30, b_1), BS_AND(t_30, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_31, b_0), BS_AND(t_32, b_1)), BS_XOR(BS_AND(t_34, b_0), BS_AND(t_35, b_2))), BS_XOR(BS_XOR(BS_AND(t_36, b_1), BS_AND(t_36, b_0)), BS_XOR(BS_AND(t_37, b_0), BS_AND(t_39, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_41, b_1), BS_AND(t_42, b_0)), BS_XOR(BS_AND(t_45, b_1), BS_AND(t_45, b_0))), BS_XOR(BS_XOR(BS_AND(t_46, b_1), BS_AND(t_49, b_0)), BS_XOR(BS_AND(t_51, b_0), BS_AND(t_52, b_0))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(BS_AND(t_11, t_22), b_0), BS_AND(t_55, b_0)), BS_XOR(BS_AND(t_25, t_20), BS_AND(t_25, t_21))), BS_XOR(BS_XOR(BS_AND(t_26, t_23), BS_AND(t_29, t_22)), BS_XOR(BS_AND(t_29, t_23), BS_AND(t_29, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_30, t_24), BS_AND(t_32, t_24)), BS_XOR(BS_AND(t_35, t_22), BS_AND(t_35, t_23))), BS_XOR(BS_XOR(BS_AND(t_44, t_22), BS_AND(t_44, t_23)), BS_XOR(BS_AND(t_44, t_24), BS_AND(t_46, t_24)))))))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_49, t_24), BS_AND(t_52, t_24)), BS_XOR(BS_AND(BS_AND(t_25, t_19), b_0), BS_AND(BS_AND(t_25, t_20), b_0))), BS_XOR(BS_XOR(BS_AND(BS_AND(t_26, t_22), b_0), BS_AND(BS_AND(t_29, t_22), b_0)), BS_XOR(BS_AND(BS_AND(t_35, t_22), b_0), BS_AND(BS_AND(t_44, t_22), b_0)))));
      out[2] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((b_6), (b_5)), BS_XOR((t_0), (t_1))), BS_XOR(BS_XOR((t_3), (t_4)), BS_XOR((t_5), BS_AND(b_7, b_0)))), BS_XOR(BS_XOR(BS_XOR((t_6), (t_7)), BS_XOR((t_8), (t_9))), BS_XOR(BS_XOR(BS_AND(b_6, b_0), (t_13)), BS_XOR(BS_AND(b_5, b_0), (t_16))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_18), (t_21)), BS_XOR((t_24), BS_AND(t_0, b_5))), BS_XOR(BS_XOR(BS_AND(t_0, b_4), BS_AND(t_0, b_3)), BS_XOR(BS_AND(t_0, b_1), BS_AND(t_0, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_1, b_4), BS_AND(t_1, b_0)), BS_XOR(BS_AND(t_3, b_2), BS_AND(t_3, b_1))), BS_XOR(BS_XOR(BS_AND(t_5, b_0), BS_AND(t_6, b_4)), BS_XOR(BS_AND(t_6, b_1), BS_AND(t_6, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_7, b_3), BS_AND(t_7, b_2)), BS_XOR(BS_AND(t_8, b_2), BS_AND(t_8, b_1))), BS_XOR(BS_XOR(BS_AND(t_8, b_0), BS_AND(t_9, b_1)), BS_XOR(BS_AND(t_9, b_0), BS_AND(t_11, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_12, b_2), BS_AND(t_12, b_0)), BS_XOR(BS_AND(t_13, b_1), BS_AND(t_13, b_0))), BS_XOR(BS_XOR(BS_AND(t_15, b_0), BS_AND(t_16, b_0)), BS_XOR(BS_AND(t_17, b_0), BS_AND(t_19, b_0))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_20, b_0), BS_AND(t_22, b_0)), BS_XOR((t_25), (t_26))), BS_XOR(BS_XOR((t_27), (t_29)), BS_XOR(BS_AND(t_0, t_18), (t_32)))), BS_XOR(BS_XOR(BS_XOR((t_33), BS_AND(t_0, t_21)), BS_XOR(BS_AND(t_0, t_24), (t_35))), BS_XOR(BS_XOR((t_37), BS_AND(t_1, t_18)), BS_XOR((t_39), BS_AND(t_1, t_21))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_40), BS_AND(t_1, t_23)), BS_XOR(BS_AND(t_2, t_20), BS_AND(t_2, t_24))), BS_XOR(BS_XOR(BS_AND(t_3, t_23), (t_44)), BS_XOR((t_45), (t_47)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_6, t_21), (t_48)), BS_XOR(BS_AND(t_6, t_23), (t_49))), BS_XOR(BS_XOR((t_50), BS_AND(t_7, t_21)), BS_XOR((t_51), BS_AND(t_7, t_23))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_7, t_24), BS_AND(t_8, t_24)), BS_XOR((t_52), (t_53))), BS_XOR(BS_XOR(BS_AND(t_12, t_24), BS_AND(t_13, t_24)), BS_XOR(BS_AND(t_15, t_24), BS_AND(t_19, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_25, b_1), BS_AND(t_26, b_2)), BS_XOR(BS_AND(t_26, b_1), BS_AND(t_29, b_2))), BS_XOR(BS_XOR(BS_AND(t_32, b_0), BS_AND(t_33, b_0)), BS_XOR(BS_AND(t_34, b_0), BS_AND(t_35, b_2)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_36, b_1), BS_AND(t_36, b_0)), BS_XOR(BS_AND(t_37, b_0), BS_AND(t_39, b_0))), BS_XOR(BS_XOR(BS_AND(t_40, b_0), BS_AND(t_41, b_1)), BS_XOR(BS_AND(BS_AND(t_2, t_20), b_0), BS_AND(t_43, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_44, b_1), BS_AND(t_45, b_1)), BS_XOR(BS_AND(t_45, b_0), BS_AND(t_46, b_1))), BS_XOR(BS_XOR(BS_AND(t_47, b_0), BS_AND(t_48, b_0)), BS_XOR(BS_AND(t_50, b_0), BS_AND(t_51, b_0))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_52, b_0), BS_AND(t_54, b_0)), BS_XOR(BS_AND(t_25, t_19), BS_AND(t_25, t_20))), BS_XOR(BS_XOR(BS_AND(t_25, t_21), BS_AND(t_25, t_22)), BS_XOR(BS_AND(t_26, t_22), BS_AND(t_26, t_23)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_26, t_24), BS_AND(t_29, t_22)), BS_XOR(BS_AND(t_29, t_23), BS_AND(t_30, t_24))), BS_XOR(BS_XOR(BS_AND(t_35, t_23), BS_AND(t_41, t_24)), BS_XOR(BS_AND(t_44, t_22), BS_AND(t_44, t_24)))))))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_45, t_24), BS_AND(t_49, t_24)), BS_XOR(BS_AND(t_52, t_24), BS_AND(BS_AND(t_25, t_19), b_1))), BS_XOR(BS_AND(BS_AND(t_25, t_20), b_0), BS_AND(BS_AND(t_35, t_22), b_0))));
      out[1] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((all1), (b_7)), BS_XOR((b_4), (b_1))), BS_XOR(BS_XOR((t_4), (t_6)), BS_XOR((t_9), (t_11)))), BS_XOR(BS_XOR(BS_XOR((t_12), (t_13)), BS_XOR((t_15), (t_17))), BS_XOR(BS_XOR((t_18), (t_23)), BS_XOR((t_24), BS_AND(t_0, b_4))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_0, b_1), BS_AND(t_1, b_4)), BS_XOR(BS_AND(t_1, b_2), BS_AND(t_1, b_1))), BS_XOR(BS_XOR(BS_AND(t_1, b_0), BS_AND(t_2, b_1)), BS_XOR(BS_AND(t_2, b_0), BS_AND(t_3, b_2)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_3, b_0), BS_AND(t_4, b_1)), BS_XOR(BS_AND(t_4, b_0), BS_AND(t_5, b_0))), BS_XOR(BS_XOR(BS_AND(t_6, b_4), BS_AND(t_7, b_0)), BS_XOR(BS_AND(t_8, b_0), BS_AND(t_10, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_11, b_2), BS_AND(t_12, b_2)), BS_XOR(BS_AND(t_12, b_0), BS_AND(t_13, b_0))), BS_XOR(BS_XOR(BS_AND(t_15, b_0), BS_AND(t_16, b_0)), BS_XOR(BS_AND(t_19, b_0), BS_AND(t_22, b_0)))), BS_XOR(BS_XOR(BS_XOR((t_28), BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_29), BS_AND(t_0, t_21))), BS_XOR(BS_XOR(BS_AND(t_0, t_24), (t_38)), BS_XOR((t_39), BS_AND(t_1, t_21))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR((t_40), BS_AND(t_1, t_23)), BS_XOR(BS_AND(t_1, t_24), BS_AND(t_2, t_21))), BS_XOR(BS_XOR(BS_AND(t_2, t_23), BS_AND(t_3, t_23)), BS_XOR(BS_AND(t_4, t_24), (t_45)))), BS_XOR(BS_XOR(BS_XOR((t_46), (t_47)), BS_XOR(BS_AND(t_6, t_21), BS_AND(t_6, t_23))), BS_XOR(BS_XOR(BS_AND(t_6, t_24), BS_AND(t_7, t_21)), BS_XOR((t_51), BS_AND(t_7, t_24))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_8, t_23), BS_AND(t_8, t_24)), BS_XOR(BS_AND(t_9, t_24), (t_53))), BS_XOR(BS_XOR(BS_AND(t_11, t_23), (t_54)), BS_XOR(BS_AND(t_12, t_24), BS_AND(t_15, t_23)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_16, t_24), BS_AND(t_19, t_24)), BS_XOR(BS_AND(t_25, b_3), BS_AND(t_25, b_1))), BS_XOR(BS_XOR(BS_AND(t_27, b_0), BS_AND(t_29, b_2)), BS_XOR(BS_AND(t_29, b_1), BS_AND(t_30, b_1))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_35, b_1), BS_AND(t_36, b_1)), BS_XOR(BS_AND(t_36, b_0), BS_AND(t_37, b_0))), BS_XOR(BS_XOR(BS_AND(t_41, b_0), BS_AND(t_42, b_0)), BS_XOR(BS_AND(t_43, b_0), BS_AND(t_44, b_2)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_44, b_0), BS_AND(t_45, b_1)), BS_XOR(BS_AND(t_46, b_1), BS_AND(t_46, b_0))), BS_XOR(BS_XOR(BS_AND(t_47, b_0), BS_AND(t_49, b_1)), BS_XOR(BS_AND(t_50, b_0), BS_AND(t_51, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_52, b_0), BS_AND(t_53, b_0)), BS_XOR(BS_AND(BS_AND(t_11, t_22), b_0), BS_AND(t_55, b_0))), BS_XOR(BS_XOR(BS_AND(t_25, t_19), BS_AND(t_25, t_20)), BS_XOR(BS_AND(t_25, t_21), BS_AND(t_25, t_22)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_25, t_24), BS_AND(t_26, t_22)), BS_XOR(BS_AND(t_26, t_24), BS_AND(t_29, t_23))), BS_XOR(BS_XOR(BS_AND(t_30, t_24), BS_AND(t_35, t_23)), BS_XOR(BS_AND(t_35, t_24), BS_AND(t_36, t_24))))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_38, t_24), BS_AND(t_49, t_24)), BS_XOR(BS_AND(t_52, t_24), BS_AND(BS_AND(t_25, t_20), b_0))), BS_XOR(BS_AND(BS_AND(t_26, t_22), b_0), BS_AND(BS_AND(t_44, t_22), b_0))))));
      out[0] = BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR((b_7), (b_3)), BS_XOR((b_2), (t_0))), BS_XOR(BS_XOR((t_3), (t_4)), BS_XOR((t_7), BS_AND(b_6, b_0)))), BS_XOR(BS_XOR(BS_XOR((t_11), (t_12)), BS_XOR((t_14), (t_15))), BS_XOR(BS_XOR((t_16), (t_17)), BS_XOR((t_18), (t_22))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_0, b_5), BS_AND(t_0, b_3)), BS_XOR(BS_AND(t_0, b_2), BS_AND(t_0, b_1))), BS_XOR(BS_XOR(BS_AND(t_0, b_0), BS_AND(t_1, b_2)), BS_XOR(BS_AND(t_1, b_1), BS_AND(t_1, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_2, b_0), BS_AND(t_4, b_1)), BS_XOR(BS_AND(t_5, b_0), BS_AND(t_6, b_1))), BS_XOR(BS_XOR(BS_AND(t_7, b_2), BS_AND(t_7, b_1)), BS_XOR(BS_AND(t_9, b_1), BS_AND(t_10, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_11, b_3), BS_AND(t_11, b_2)), BS_XOR(BS_AND(t_11, b_0), BS_AND(t_12, b_0))), BS_XOR(BS_XOR(BS_AND(t_15, b_2), BS_AND(t_15, b_1)), BS_XOR(BS_AND(t_15, b_0), BS_AND(t_16, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_16, b_0), BS_AND(t_17, b_0)), BS_XOR(BS_AND(t_19, b_1), (t_26))), BS_XOR(BS_XOR((t_28), BS_AND(BS_AND(t_0, b_5), b_0)), BS_XOR((t_34), (t_36))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_1, t_18), (t_38)), BS_XOR((t_39), BS_AND(t_1, t_21))), BS_XOR(BS_XOR((t_40), BS_AND(t_2, t_20)), BS_XOR((t_42), BS_AND(t_2, t_23)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_2, t_24), BS_AND(t_3, t_23)), BS_XOR(BS_AND(t_4, t_24), BS_AND(t_6, t_18))), BS_XOR(BS_XOR((t_48), BS_AND(t_6, t_24)), BS_XOR((t_50), BS_AND(t_7, t_21))))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_7, t_23), BS_AND(t_8, t_23)), BS_XOR(BS_AND(t_8, t_24), BS_AND(t_9, t_24))), BS_XOR(BS_XOR((t_52), BS_AND(t_11, t_21)), BS_XOR(BS_AND(t_11, t_23), BS_AND(t_11, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_12, t_24), BS_AND(t_15, t_23)), BS_XOR(BS_AND(t_15, t_24), BS_AND(t_25, b_2))), BS_XOR(BS_XOR(BS_AND(t_25, b_1), BS_AND(t_26, b_0)), BS_XOR(BS_AND(t_27, b_1), BS_AND(t_27, b_0))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_28, b_0), BS_AND(t_29, b_0)), BS_XOR(BS_AND(t_30, b_0), BS_AND(t_31, b_0))), BS_XOR(BS_XOR(BS_AND(t_32, b_0), BS_AND(t_33, b_0)), BS_XOR(BS_AND(t_34, b_0), BS_AND(t_35, b_1)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_35, b_0), BS_AND(t_36, b_1)), BS_XOR(BS_AND(t_37, b_0), BS_AND(t_38, b_0))), BS_XOR(BS_XOR(BS_AND(t_40, b_0), BS_AND(t_41, b_0)), BS_XOR(BS_AND(BS_AND(t_2, t_20), b_0), BS_AND(t_42, b_0)))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_43, b_0), BS_AND(t_44, b_0)), BS_XOR(BS_AND(BS_AND(t_6, t_17), b_0), BS_AND(t_46, b_1))), BS_XOR(BS_XOR(BS_AND(t_46, b_0), BS_AND(t_47, b_0)), BS_XOR(BS_AND(t_49, b_1), BS_AND(t_49, b_0)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_50, b_0), BS_AND(t_52, b_0)), BS_XOR(BS_AND(t_53, b_0), BS_AND(t_54, b_0))), BS_XOR(BS_XOR(BS_AND(t_55, b_0), BS_AND(t_25, t_20)), BS_XOR(BS_AND(t_25, t_21), BS_AND(t_25, t_23))))), BS_XOR(BS_XOR(BS_XOR(BS_XOR(BS_AND(t_25, t_24), BS_AND(t_26, t_22)), BS_XOR(BS_AND(t_29, t_22), BS_AND(t_29, t_23))), BS_XOR(BS_XOR(BS_AND(t_29, t_24), BS_AND(t_32, t_24)), BS_XOR(BS_AND(t_36, t_24), BS_AND(t_38, t_24)))), BS_XOR(BS_XOR(BS_XOR(BS_AND(t_41, t_24), BS_AND(t_44, t_23)), BS_XOR(BS_AND(t_44, t_24), BS_AND(t_45, t_24))), BS_XOR(BS_XOR(BS_AND(BS_AND(t_25, t_20), b_0), BS_AND(BS_AND(t_26, t_22), b_0)), BS_XOR(BS_AND(BS_AND(t_35, t_22), b_0), BS_AND(BS_AND(t_44, t_22), b_0))))))));
#elif BOOLMODE==10
      /* QuineMcCluskey optimized DNF with X(N)OR */
      out[0] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_2, BS_NOT(b_4))), BS_XOR(BS_XOR(b_5, b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), b_4), BS_NOT(BS_OR(b_2, b_3)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_AND(BS_NOT(b_2), b_5)), BS_NOT(BS_XOR(b_3, b_6))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), b_5), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_4, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(BS_XOR(b_1, b_3), b_6)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_XOR(b_2, b_3)), BS_NOT(BS_OR(b_5, b_6)))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_6), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_2, BS_NOT(b_4))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(BS_XOR(b_1, b_7))), BS_AND(b_2, b_5))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), BS_XOR(b_4, b_5)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(BS_XOR(b_1, b_5))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_4), b_6), BS_AND(b_1, b_2)), BS_AND(b_3, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_2, BS_NOT(b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_XOR(b_5, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_7))), BS_XOR(BS_XOR(b_2, b_3), BS_XOR(b_4, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_7), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_3, b_5)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(BS_XOR(b_2, b_3), b_4)), BS_AND(BS_NOT(b_5), b_6)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_4))), BS_XOR(b_2, b_3))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_XOR(b_2, b_4)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_7), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_3, b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_2, b_4), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_XOR(b_1, b_4))), BS_AND(BS_NOT(b_2), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_AND(BS_NOT(b_2), b_7)), BS_XOR(b_3, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_1), b_4)), BS_XOR(BS_XOR(b_2, b_6), b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_XOR(BS_XOR(b_1, b_4), b_5))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_7)), BS_AND(b_2, b_3)), BS_XOR(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_AND(BS_NOT(b_2), b_7)), BS_NOT(BS_XOR(b_3, b_5))), BS_AND(BS_AND(BS_XOR(b_0, b_7), BS_AND(b_1, b_5)), BS_NOT(BS_OR(b_4, b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_1, b_4), b_5), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_XOR(b_0, b_2), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_3, b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(b_5)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_7)), BS_XOR(b_1, b_5)), BS_AND(b_2, b_6))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_1, b_7), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_4, BS_NOT(b_5))), BS_AND(BS_AND(BS_AND(b_1, b_5), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_3, b_6)))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_3, BS_NOT(b_6))), BS_AND(BS_AND(BS_XOR(b_0, b_3), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_4, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_XOR(b_3, b_4)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_1, BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_6))), BS_XOR(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_3)), BS_AND(b_4, BS_NOT(b_7))), BS_XOR(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, BS_NOT(b_5))), BS_XOR(BS_XOR(b_3, b_4), b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_2, b_3)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), b_4), BS_AND(b_1, b_5)), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_XOR(b_3, b_6))), BS_AND(BS_NOT(b_4), b_5)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_4)), BS_AND(b_1, b_7)), BS_NOT(BS_OR(b_2, b_6))), BS_AND(BS_AND(BS_AND(b_1, b_5), BS_NOT(b_6)), BS_NOT(BS_OR(b_3, b_4)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_3), b_4), BS_XOR(b_2, b_7)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_XOR(b_0, b_6), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_XOR(BS_XOR(b_3, b_4), b_6)), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_6), b_7), BS_AND(b_1, b_2)), BS_AND(b_3, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_5)), BS_XOR(BS_XOR(b_2, b_3), b_4)), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_5)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(BS_XOR(b_2, b_3), b_6)), BS_NOT(BS_OR(b_4, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), b_7), BS_NOT(BS_OR(b_2, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_2), b_5)), BS_NOT(BS_XOR(b_4, b_7))))))));
      out[1] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(b_3, b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_2), b_6), BS_AND(b_1, b_5)), BS_NOT(BS_OR(b_3, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_4)), BS_XOR(b_3, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_6), BS_AND(BS_NOT(b_1), b_7)), BS_XOR(b_3, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_4), b_6), BS_NOT(BS_OR(b_1, b_2))), BS_XOR(b_5, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_XOR(BS_XOR(b_1, b_3), BS_XOR(b_4, b_6)))), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_AND(BS_NOT(b_2), b_6)), BS_XOR(b_3, b_5)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_4), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_XOR(b_3, b_5)), BS_AND(b_4, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_1, b_7), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_6)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), b_6), BS_AND(b_1, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_3, BS_NOT(b_6))), BS_NOT(BS_XOR(b_5, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_XOR(b_3, b_6)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), b_7), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_5, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_5), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_3, b_7))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_NOT(BS_XOR(b_2, b_7))), BS_NOT(BS_OR(b_4, b_5))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_7)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_4, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(b_7)), BS_AND(b_1, b_2)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_XOR(BS_XOR(b_1, b_4), b_6)), BS_NOT(BS_OR(b_3, b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_5), BS_AND(b_2, b_4)), BS_XOR(b_3, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_7))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_AND(b_2, b_7)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_5), BS_AND(b_1, b_2)), BS_NOT(BS_XOR(b_3, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_XOR(b_1, b_7)), BS_AND(BS_NOT(b_3), b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_7)), BS_AND(b_2, b_6)), BS_XOR(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_6), BS_AND(b_2, b_5)), BS_XOR(BS_XOR(b_3, b_4), b_7)), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_3, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_3, BS_NOT(b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_5)), b_3), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_6), BS_AND(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_3), b_7), BS_NOT(BS_OR(b_1, b_5)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_5), BS_XOR(b_2, b_7)), BS_AND(BS_NOT(b_3), b_6)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_6)), BS_XOR(b_1, b_7)), BS_AND(b_2, b_5))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_7))), BS_NOT(BS_XOR(b_4, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_3)), BS_XOR(b_4, b_7)), BS_AND(b_5, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_6), BS_AND(b_1, b_5)), BS_XOR(b_2, b_4)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_5)), BS_XOR(b_2, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_2, b_5)), BS_XOR(b_4, b_7)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_4), b_7), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_3), b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_XOR(b_3, b_6)), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, b_7)), BS_NOT(BS_XOR(BS_XOR(b_3, b_5), b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_6), BS_AND(b_1, b_2)), BS_NOT(BS_XOR(BS_XOR(b_4, b_5), b_7))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_4), b_7), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_3), b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_XOR(b_3, b_5)), BS_AND(b_4, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_5)))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_3), BS_AND(b_1, b_4)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_1)), BS_NOT(BS_OR(b_4, b_5))), BS_NOT(BS_OR(b_6, b_7))))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_XOR(BS_XOR(b_1, b_4), b_5))), BS_AND(b_3, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_2))), BS_XOR(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_XOR(b_1, b_4)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_4), BS_NOT(BS_OR(b_1, b_5))), BS_XOR(b_3, b_6)))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_XOR(b_1, b_3)), BS_NOT(BS_OR(b_4, b_5))))));
      out[2] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_6)), BS_AND(b_3, b_7)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_2), b_5), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_3, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_XOR(BS_XOR(b_1, b_2), b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_XOR(b_1, b_3)), BS_AND(b_5, BS_NOT(b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), b_4), BS_NOT(BS_OR(b_2, b_6))), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(b_5)), BS_AND(b_2, b_3)), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_XOR(b_4, b_7)), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_XOR(b_1, b_3), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_XOR(b_4, b_7))), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_1, b_6), BS_XOR(b_2, b_3)), BS_NOT(BS_OR(b_4, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_XOR(b_2, b_4)), BS_AND(b_3, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_XOR(b_2, b_5))), BS_AND(b_4, BS_NOT(b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_XOR(b_1, b_3)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(b_2, b_3)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_2, b_7)), BS_AND(b_3, b_4)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, BS_NOT(b_4))), BS_XOR(BS_XOR(b_5, b_6), b_7)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_AND(b_2, b_7)), BS_XOR(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_XOR(b_1, b_5))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_XOR(b_2, b_3)), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(BS_XOR(b_1, b_3), b_6)), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_XOR(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_5), BS_AND(b_3, b_7)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(b_7)), BS_NOT(BS_OR(b_3, b_4))), BS_XOR(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_XOR(b_1, b_7)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_AND(b_3, b_5)), BS_XOR(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_NOT(b_7)), BS_AND(b_2, b_4)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), BS_XOR(b_5, b_6)), BS_NOT(BS_OR(b_1, b_7))), BS_AND(b_2, b_4)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_4), b_7)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_3), b_5)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_3), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_3, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_1, BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_4))), BS_XOR(b_5, b_6))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_XOR(BS_XOR(b_1, b_3), b_5)), BS_AND(BS_NOT(b_2), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_AND(BS_NOT(b_2), b_7)), BS_XOR(b_3, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_7), b_6), BS_AND(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_XOR(b_2, b_4)), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_2, b_7), BS_AND(b_3, b_4)), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_3)), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_5), BS_XOR(b_2, b_3)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_XOR(b_0, b_2), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_5, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_2), BS_AND(b_4, BS_NOT(b_7))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_2), b_5)), BS_XOR(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_XOR(b_1, b_7)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(BS_AND(BS_XOR(b_0, b_7), BS_AND(BS_NOT(b_2), b_5)), BS_AND(b_3, b_4)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_AND(b_3, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_1), b_3), BS_NOT(BS_OR(b_2, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_XOR(b_3, b_5)), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_3)), BS_AND(b_1, b_5)), BS_AND(BS_NOT(b_6), b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), b_7), BS_XOR(b_1, b_2)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_3, b_7)), BS_XOR(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_6), BS_XOR(b_1, b_7)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_XOR(b_5, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(b_1, b_3)), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_7))), BS_XOR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_3), b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_4, b_5))))));
      out[3] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_7)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_7)), BS_AND(BS_NOT(b_3), b_6)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_5, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(b_1, BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_5)), BS_XOR(b_3, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_5), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_6), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_NOT(b_4), b_5))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_7), BS_NOT(b_5)), BS_AND(b_1, b_3)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_XOR(b_1, b_3)), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_5)), BS_XOR(b_1, b_7)), BS_AND(b_3, b_4)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), BS_XOR(b_5, b_7)), BS_AND(b_1, b_2)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_5)), BS_XOR(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_XOR(b_1, b_5), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_6, BS_NOT(b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_3))), BS_XOR(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_2, b_5)), BS_AND(BS_NOT(b_3), b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_6)), BS_AND(b_1, b_2)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_3))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(BS_NOT(b_3), b_5)), BS_NOT(BS_XOR(b_4, b_6))), BS_AND(BS_AND(BS_XOR(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_4), b_5), BS_AND(BS_NOT(b_1), b_7)), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_4))), BS_XOR(b_3, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_2)), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_5), BS_NOT(BS_OR(b_1, b_6))), BS_XOR(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_7)), BS_XOR(BS_XOR(b_4, b_5), b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_6), BS_XOR(b_1, b_4)), BS_AND(b_3, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(BS_XOR(b_1, b_3), b_6)), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_3)), BS_AND(b_6, b_7)), BS_AND(BS_AND(b_0, BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_4)), BS_NOT(BS_OR(b_1, b_3))), BS_XOR(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(BS_XOR(BS_XOR(b_1, b_2), BS_XOR(b_4, b_5)))), BS_NOT(BS_OR(b_3, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_5)), BS_XOR(b_2, b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(b_3, b_7)), BS_NOT(BS_OR(b_4, b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_2), BS_AND(b_3, BS_NOT(b_7))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_7)), b_6), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_7), BS_NOT(BS_XOR(b_1, b_2))), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_7)), b_5), BS_XOR(BS_XOR(b_3, b_4), b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_3, b_4)), BS_NOT(b_6)), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_XOR(b_1, b_7), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_5)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(BS_NOT(b_4), b_6)), BS_XOR(b_5, b_7)), BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_1), b_2)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_XOR(b_3, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_NOT(BS_XOR(b_2, b_3))), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_XOR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_4), BS_XOR(b_5, b_7))), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_3, b_6)))))));
      out[4] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(b_2, b_5)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_XOR(b_0, b_3), BS_AND(b_1, b_5)), BS_AND(b_6, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, BS_NOT(b_3))), BS_NOT(BS_XOR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_7)), BS_AND(b_3, b_6)), BS_NOT(BS_XOR(b_4, b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), BS_XOR(b_2, b_4)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_1, b_5), BS_XOR(b_2, b_4)), BS_AND(b_6, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_2, b_7)), BS_XOR(b_3, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_XOR(BS_XOR(b_1, b_2), BS_XOR(b_3, b_6))), BS_AND(b_4, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_XOR(b_2, b_3)), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_XOR(b_0, b_3), BS_AND(b_2, b_4)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_6)), BS_NOT(BS_XOR(BS_XOR(b_3, b_4), b_5))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_3, b_6))), BS_NOT(BS_XOR(b_5, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_2), b_7), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_XOR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_4)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_3, b_4)), BS_XOR(b_5, b_7)), BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_5, b_7)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_6), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, BS_NOT(b_5))), BS_NOT(BS_XOR(b_4, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_5)), BS_XOR(b_4, b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_7), BS_AND(b_2, b_4)), BS_XOR(BS_XOR(b_3, b_5), b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_XOR(BS_XOR(b_1, b_2), b_3))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_6), BS_NOT(BS_OR(b_4, b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_4, b_5)), BS_XOR(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_XOR(b_2, b_6))), BS_AND(BS_NOT(b_3), b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_5)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), b_5), BS_AND(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_XOR(b_1, b_5)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(b_7)), BS_XOR(b_2, b_6)), BS_NOT(BS_OR(b_4, b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_6))), BS_NOT(BS_XOR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_2), BS_XOR(b_6, b_7))), BS_NOT(BS_OR(b_1, b_3))), BS_AND(BS_NOT(b_4), b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), b_7), BS_NOT(BS_OR(b_2, b_6))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_5), b_6), BS_NOT(BS_OR(b_1, b_3))), BS_AND(BS_NOT(b_4), b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_3), b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_5), b_6)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_7)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(BS_XOR(b_1, b_3), b_6)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(b_6)), BS_AND(b_1, b_7)), BS_NOT(BS_OR(b_2, b_3))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_3), b_5)), BS_XOR(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_5)), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_2, b_3))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), b_5), BS_NOT(BS_OR(b_1, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(BS_XOR(b_2, b_4), b_5)), BS_AND(b_3, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_6)), BS_NOT(BS_XOR(BS_XOR(b_4, b_5), b_7))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_2), b_3), BS_AND(b_4, b_6)), BS_AND(BS_NOT(b_5), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(BS_XOR(b_0, b_5), b_7)), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_XOR(BS_XOR(b_1, b_2), BS_XOR(b_4, b_6))), BS_AND(b_3, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_2)), BS_AND(b_1, b_4)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(b_2, b_7)), BS_AND(b_5, b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_NOT(BS_OR(b_3, b_6))), BS_XOR(b_4, b_5))))));
      out[5] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_XOR(b_2, b_4)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_5))), BS_XOR(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_5)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_2)), BS_XOR(b_3, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_1), b_5)), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_XOR(BS_XOR(b_1, b_5), b_6)), BS_AND(BS_NOT(b_2), b_4))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_3), b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_XOR(b_1, b_4)), BS_NOT(BS_OR(b_6, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_6)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_6)), BS_AND(b_1, b_4)), BS_AND(BS_NOT(b_2), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_XOR(b_3, b_5))), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_2, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_XOR(BS_XOR(b_1, b_2), b_3)), BS_AND(b_6, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_7)), BS_NOT(BS_XOR(BS_XOR(b_2, b_4), BS_XOR(b_5, b_6)))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_XOR(b_2, b_7)), BS_NOT(BS_OR(b_4, b_5))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_1), b_4)), BS_XOR(BS_XOR(b_2, b_5), b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_3), b_5), BS_XOR(BS_XOR(b_1, b_4), b_6)), BS_NOT(BS_OR(b_2, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_5)), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_XOR(b_1, b_4), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_5)), BS_NOT(BS_XOR(b_4, b_6))), BS_AND(BS_AND(BS_XOR(b_1, b_2), BS_AND(b_3, b_4)), BS_AND(b_5, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_4, b_7)), BS_AND(BS_NOT(b_5), b_6)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_5), b_6), BS_AND(b_1, b_4)), BS_AND(BS_NOT(b_3), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_XOR(BS_XOR(b_2, b_3), b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_5)), BS_AND(b_3, b_4)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_5)), BS_NOT(b_7)), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), b_7), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_5)), BS_NOT(BS_XOR(BS_XOR(b_1, b_4), BS_XOR(b_6, b_7))))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_1, b_2), BS_NOT(BS_OR(b_4, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_1, b_2), b_4), BS_NOT(BS_OR(b_3, b_5))), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(b_0, BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_XOR(b_1, b_4), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_3, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_4, BS_NOT(b_7))), BS_XOR(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_AND(b_1, b_7)), BS_XOR(b_2, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_XOR(BS_XOR(b_1, b_3), BS_XOR(b_5, b_6))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_XOR(BS_XOR(b_1, b_2), BS_XOR(b_5, b_6))), BS_NOT(BS_OR(b_3, b_4)))))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_XOR(BS_XOR(b_2, b_3), b_5))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_5, b_7))))));
      out[6] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_XOR(BS_XOR(b_2, b_3), b_4)), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_6)), BS_XOR(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), b_6), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_4))), BS_XOR(b_2, b_3)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_7)), BS_AND(b_2, b_5)), BS_XOR(b_4, b_6)), BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_AND(b_1, b_2)), BS_AND(b_4, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_7), b_6), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_XOR(b_3, b_5)), BS_AND(BS_NOT(b_4), b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_7)), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_3)), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(b_1, b_3)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_1)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), BS_AND(b_4, BS_NOT(b_7))), BS_XOR(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_4, b_6)), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_4, b_7)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_XOR(BS_XOR(b_1, b_2), BS_XOR(b_4, b_7))), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_XOR(b_3, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_4)), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_7))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_XOR(b_1, b_3)), BS_NOT(BS_OR(b_2, b_4))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), b_6), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(b_7)), BS_AND(b_1, b_2)), BS_AND(b_3, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_6)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_3), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, b_6)), BS_XOR(b_3, b_5))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_XOR(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_XOR(b_1, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_2, b_7)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_AND(b_3, b_7)), BS_XOR(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_XOR(b_2, b_3)), BS_AND(b_5, b_6))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_6), b_7), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), b_4), BS_AND(b_1, b_2)), BS_NOT(BS_XOR(BS_XOR(b_3, b_5), b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_XOR(b_2, b_5)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), b_6), BS_AND(b_1, b_2)), BS_XOR(b_4, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_NOT(b_7)), BS_AND(b_2, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(b_1, b_3)), BS_AND(BS_NOT(b_4), b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), b_5), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(BS_XOR(b_1, b_3), b_4)), BS_AND(b_6, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_XOR(b_2, b_3)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_XOR(BS_XOR(b_1, b_2), b_5)), BS_NOT(BS_OR(b_4, b_6)))), BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_4), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_2, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_XOR(b_1, b_3)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_XOR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_XOR(b_2, b_6))), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_5))), BS_NOT(BS_XOR(b_4, b_7))))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_1, b_6), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_XOR(b_4, b_7)))), BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), b_7), BS_AND(b_1, BS_NOT(b_6))), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_NOT(BS_XOR(BS_XOR(b_1, b_4), b_7))), BS_AND(b_2, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_XOR(b_2, b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_XOR(b_3, b_7)))), BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_6, b_7)))))));
      out[7] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_XOR(b_1, b_5))), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_XOR(b_3, b_6)), BS_AND(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_3), b_7)), BS_XOR(b_5, b_6)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_5), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_3, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_XOR(b_1, b_7)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(b_5)), BS_AND(b_1, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_XOR(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, BS_NOT(b_4))), BS_XOR(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_NOT(BS_XOR(b_6, b_7))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_1), b_5), BS_AND(b_3, b_4)), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_3)), BS_AND(BS_NOT(b_1), b_7)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_XOR(BS_XOR(b_2, b_5), b_6))), BS_AND(b_3, BS_NOT(b_4))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_3)), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), b_6), BS_AND(b_1, BS_NOT(b_5))), BS_NOT(BS_OR(b_2, b_4)))), BS_OR(BS_AND(BS_AND(BS_NOT(b_1), BS_AND(b_2, b_3)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(BS_XOR(b_0, b_7), b_6), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_2, b_4)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_7)), BS_AND(b_1, b_4)), BS_XOR(b_2, b_5)), BS_AND(BS_AND(BS_XOR(b_0, b_1), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_NOT(b_5), b_6))), BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_2), BS_XOR(b_4, b_7)), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, BS_NOT(b_6))), BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_4, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_XOR(b_1, b_5)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_XOR(b_1, b_6)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_7), BS_XOR(b_1, b_5)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_7)), BS_XOR(BS_XOR(b_4, b_5), b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), b_7), BS_AND(b_1, b_3)), BS_NOT(BS_XOR(b_4, b_6))), BS_AND(BS_AND(BS_XOR(BS_XOR(b_0, b_3), b_6), BS_AND(b_1, BS_NOT(b_7))), BS_NOT(BS_OR(b_2, b_5)))), BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_1, b_2), b_5), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), b_6), BS_AND(b_1, b_4)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(BS_NOT(b_3), b_7)), BS_XOR(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_XOR(BS_XOR(b_2, b_4), b_6))), BS_AND(BS_NOT(b_3), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_XOR(b_2, b_3))), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(BS_XOR(b_2, b_4), b_5)), BS_AND(b_3, BS_NOT(b_7)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_5)), BS_NOT(BS_XOR(b_4, b_7))), BS_AND(BS_AND(BS_XOR(b_2, b_7), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_XOR(b_0, b_5)), BS_AND(b_1, b_4)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(BS_XOR(b_2, b_3), BS_XOR(b_4, b_5))), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_1, b_2), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_NOT(BS_XOR(b_1, b_6)), BS_AND(b_2, b_3)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_XOR(BS_XOR(b_1, b_2), b_5)), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_3)), BS_XOR(b_4, b_5)), BS_AND(b_6, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_XOR(BS_XOR(b_1, b_4), b_7)), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_XOR(b_1, b_4), BS_AND(b_2, b_3)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_2, b_6)), BS_AND(BS_NOT(b_3), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(BS_XOR(b_1, b_5), b_6), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_7), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_XOR(b_2, b_6)), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_XOR(b_0, b_4), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_5, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_XOR(b_0, b_5), BS_NOT(BS_OR(b_1, b_4))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_7)), BS_AND(b_1, b_5)), BS_XOR(b_2, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_4, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), b_2), BS_XOR(b_1, b_7)), BS_NOT(BS_OR(b_4, b_6))))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_7)), BS_AND(b_2, b_3)), BS_NOT(BS_XOR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_1), b_3)), BS_NOT(BS_XOR(b_4, b_5)))))));
#elif BOOLMODE==11
      /* QuineMcCluskey optimized DNF without X(N)OR */
      out[0] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_1, b_6), b_7), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_1), b_4), BS_NOT(BS_OR(b_2, b_3)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_7), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), b_6), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_5, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_2), b_6)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_4, b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_4, b_6)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_7), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_4, b_6)), BS_NOT(BS_OR(b_5, b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_7), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_AND(b_3, b_4)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_5)), BS_NOT(BS_OR(b_4, b_6)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_1, b_5), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_3)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_2, b_5)), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_3))), BS_AND(BS_AND(b_4, b_5), BS_AND(b_6, BS_NOT(b_7)))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_3)), BS_AND(b_4, b_5)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_5, b_7)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_7)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_6)), BS_AND(b_3, b_4)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_3, b_7)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_1, b_5)), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(b_4)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, BS_NOT(b_7))), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), b_6), BS_AND(b_1, b_2)), BS_NOT(BS_OR(b_5, b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_AND(b_2, BS_NOT(b_7))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(b_5)), BS_NOT(BS_OR(b_2, b_3)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_3, b_4)), BS_AND(BS_NOT(b_5), b_6)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_5), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_3, b_4)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_2, b_5), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_5), b_6), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_4))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_4), b_5)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_5), BS_NOT(b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_5)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_5)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_6), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_4, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_AND(b_2, b_3)), BS_AND(b_5, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_2), b_6)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_3))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_1, b_2)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), b_7), BS_NOT(BS_OR(b_2, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_5)), b_4), BS_AND(b_2, b_3)), BS_NOT(BS_OR(b_6, b_7))))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(b_3)), BS_AND(b_4, b_5)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(b_4, BS_NOT(b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, b_4)), BS_AND(BS_NOT(b_5), b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), BS_AND(b_1, b_2)), BS_AND(b_3, b_4)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_5), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, b_7))))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_1)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7)))));
      out[1] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_AND(b_2, b_3)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_4, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_AND(b_3, b_4)), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_4)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_4, b_5)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_1, b_7), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_6)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_5)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_3), b_6)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_7), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(b_0), BS_AND(b_2, b_3)), BS_AND(b_4, b_5)), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), b_6), BS_AND(b_1, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_4)), BS_AND(BS_NOT(b_3), b_5))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_3, b_5)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_3)), BS_AND(b_4, BS_NOT(b_5))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_1, b_2)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_6), BS_AND(b_1, b_3)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_5, b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_7)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_3, b_7))), BS_AND(b_4, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_5)), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_3, b_4)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_AND(b_2, b_4)), BS_AND(b_5, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_4, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, BS_NOT(b_6))), BS_NOT(BS_OR(b_4, b_5)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), b_7), BS_AND(b_1, b_2)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), b_7), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_7), BS_AND(b_1, b_3)), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_NOT(b_5)), BS_AND(b_2, b_3)), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), b_7), BS_NOT(BS_OR(b_1, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_6), b_7)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_6), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_6), BS_AND(b_1, b_2)), BS_AND(b_3, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_5)), b_3), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_1, b_2)), BS_AND(b_5, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_7), BS_AND(b_1, b_2)), BS_AND(b_3, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_6)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_4, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, b_4)), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_7))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), b_5), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_6, b_7)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_5), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_3)), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_6), BS_AND(b_2, b_4)), BS_NOT(BS_OR(b_3, b_7))), BS_AND(BS_AND(BS_AND(b_1, b_5), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_6, b_7))))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_NOT(b_6), b_7))));
      out[2] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_5)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), b_6), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_6)), BS_AND(b_3, b_7)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_7)), BS_AND(b_1, b_2)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), b_6), BS_AND(b_1, b_2)), BS_AND(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), b_4), BS_NOT(BS_OR(b_2, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_4)), BS_AND(b_5, BS_NOT(b_6)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_6, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_5, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), BS_AND(b_4, b_5)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_5))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_4), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_2, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, b_4)), BS_AND(b_5, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_3, b_7)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(b_4, b_5)), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_NOT(b_6)), BS_AND(b_3, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_3, b_7))), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_4)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_5)), BS_AND(b_3, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_AND(b_3, b_4)), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_5, b_6)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(b_3, b_7)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_6, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_7)), BS_NOT(BS_OR(b_3, b_6)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_NOT(b_7)), BS_AND(b_2, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_6), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_5)), BS_NOT(BS_OR(b_3, b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_3, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_4), b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_AND(b_4, BS_NOT(b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_4, b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, b_3)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_2, b_5), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_2, b_3), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_6)), BS_AND(b_2, b_7)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_6, BS_NOT(b_7)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_6), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_AND(b_3, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), b_3), BS_NOT(BS_OR(b_2, b_7))), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_7))))))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_5, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, b_7))));
      out[3] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_7)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_7), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_4, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(b_1, BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_5), BS_NOT(BS_OR(b_2, b_3)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), b_7), BS_AND(b_2, b_3)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_7), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_3, b_4))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_6), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_3)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_2, b_3), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_AND(b_2, b_4)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_3, b_6)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_7), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_5, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_NOT(b_7)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_2, b_3)), BS_NOT(BS_OR(b_6, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(BS_NOT(b_3), b_6)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_6)), BS_AND(b_1, b_2))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_4)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_3)), BS_AND(b_2, b_4)), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_4), b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_NOT(b_6), b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_5), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(b_0, BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_AND(b_2, b_3)), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_2)), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_7)), b_6), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_3, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_7)), BS_AND(b_1, b_3)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_6)), BS_AND(b_1, b_2)), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_5)), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_3, b_4)), BS_NOT(b_6)), BS_AND(b_5, b_7)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_4)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_NOT(b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), b_5), BS_NOT(BS_OR(b_4, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_1), b_6)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), b_5), BS_NOT(BS_OR(b_3, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_7), BS_AND(b_1, b_2)), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_4, b_6))))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_1)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7)))));
      out[4] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_2)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_4, b_5)), BS_AND(b_6, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_2, b_6)), BS_AND(BS_NOT(b_5), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, BS_NOT(b_7))), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_5)), BS_AND(b_2, b_3)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_AND(b_4, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_AND(b_4, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_5)), BS_AND(b_3, b_4)), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_4, b_5))), BS_NOT(BS_OR(b_6, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_4, b_5)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_OR(b_3, b_7))), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_4, b_7))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_3), b_6)), BS_AND(b_4, b_5)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_4))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), b_7), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_5)), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_7), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_3, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_3, b_7))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_5, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_4)), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_4), b_7)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(b_4, b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_6), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_5, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_3), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_5)), BS_AND(b_6, b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), b_5), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_4)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_4))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_4), BS_NOT(BS_OR(b_3, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(BS_AND(b_1, b_3), b_7), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_3, b_4)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_4)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_3, b_5))), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_2, b_5)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_5), b_7), BS_NOT(BS_OR(b_2, b_6))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_7)), BS_AND(b_3, b_4)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(b_6)), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_4, b_5)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_3)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_3, b_4))), BS_NOT(BS_OR(b_5, b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), b_7), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_AND(b_2, b_3)), BS_AND(b_4, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_4)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(b_0), b_6), BS_AND(b_2, b_3)), BS_AND(b_4, b_5))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), BS_AND(b_2, b_3)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), b_5), BS_NOT(BS_OR(b_1, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_4))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_3, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_4)), BS_AND(BS_NOT(b_5), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_7), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_4, b_5)))))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, BS_NOT(b_7))), BS_NOT(BS_OR(b_3, b_5)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_5))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_5), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), BS_AND(b_1, b_3)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_2, b_3)), BS_NOT(BS_OR(b_5, b_6)))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_5), b_7)))));
      out[5] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_1), b_5)), BS_AND(b_3, b_4)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_6)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_7)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(b_1), b_7), BS_AND(b_2, b_3)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_4, b_5))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_4, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_4), b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, BS_NOT(b_7))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_6)), BS_AND(BS_NOT(b_5), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, b_6)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_4, b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_6)), BS_AND(b_3, b_4)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_2)), BS_AND(b_3, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_5))), BS_AND(b_3, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(b_4, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_4)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(b_4, b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), b_7), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_7)), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_2)), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_4, BS_NOT(b_6)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_4, b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_5, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_4, b_7)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(b_3, b_4)), BS_AND(b_5, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(BS_OR(b_4, b_7)), BS_AND(b_5, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_5)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_3, b_4))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_6)), BS_AND(b_4, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_5)), BS_NOT(b_7)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_AND(b_1, b_4), b_7), BS_NOT(BS_OR(b_3, b_5)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(b_6)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_5), b_7)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_6)), BS_AND(BS_NOT(b_5), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(b_0, BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_1, b_2)), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_AND(b_1, BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_5, b_6)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, BS_NOT(b_7))), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(b_7)), BS_NOT(BS_OR(b_3, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_7), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(b_4, b_5)), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_3, b_7))), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_NOT(BS_OR(b_6, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_2, b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_4, b_5))), BS_AND(b_6, BS_NOT(b_7))))))))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_2)), BS_AND(b_3, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(b_7)), BS_NOT(BS_OR(b_3, b_6)))));
      out[6] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_AND(b_2, b_4)), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_4))), BS_NOT(BS_OR(b_5, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), b_6), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_4)), BS_NOT(BS_OR(b_5, b_7)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_NOT(b_7)), BS_AND(b_2, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_1, b_3)), BS_AND(BS_NOT(b_5), b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_7))), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_AND(b_2, b_3), BS_AND(b_4, b_5)), BS_NOT(BS_OR(b_6, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_AND(b_3, b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_6)), BS_AND(b_1, b_2)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_5), BS_AND(b_2, b_3)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_4), b_5)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_4, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_3, BS_NOT(b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_2)), BS_AND(b_4, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), BS_AND(b_1, b_2)), BS_AND(BS_AND(b_3, b_4), BS_AND(BS_NOT(b_6), b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), b_6), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), BS_AND(b_1, b_2)), BS_AND(b_4, b_5)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_6)), BS_AND(b_2, b_7)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_5))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_5), b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, BS_NOT(b_6))), BS_NOT(BS_OR(b_3, b_4)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_6, BS_NOT(b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_3, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_3), b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_4, b_7)), BS_AND(BS_AND(BS_AND(b_1, b_5), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_NOT(b_6), b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), BS_AND(b_1, b_2)), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, BS_NOT(b_7))), BS_NOT(BS_OR(b_4, b_6)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_3), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), BS_NOT(b_5)), BS_AND(b_1, b_2)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_4, b_6)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_7)), BS_AND(b_1, b_2)), BS_AND(b_3, b_6)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_3))), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_4)), BS_AND(b_5, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_5), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), b_5), BS_NOT(BS_OR(b_3, b_4))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_3), b_6)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_AND(b_3, b_4)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_4), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_3, b_4))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_7)), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_4, BS_NOT(b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_4, b_6)))))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_3)), BS_AND(b_4, b_5)), BS_NOT(BS_OR(b_6, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_6))), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_3, BS_NOT(b_6))))));
      out[7] = BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_3))), BS_AND(b_4, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_4, b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(BS_OR(b_1, b_4))), BS_AND(b_3, BS_NOT(b_5))), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(b_3, b_4)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_4)), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_7)), BS_NOT(BS_OR(b_4, b_5)))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_NOT(b_5)), BS_AND(b_1, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_4, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_NOT(b_7)), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(BS_NOT(b_1), b_7)), BS_AND(b_4, b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_4, b_5)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(b_3)), BS_AND(b_4, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_4, b_7))), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(b_1), BS_AND(b_2, b_3)), BS_AND(b_4, b_5)))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), b_6), BS_NOT(BS_OR(b_1, b_7))), BS_AND(b_4, b_5)), BS_AND(BS_AND(BS_AND(b_2, b_5), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_6, BS_NOT(b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_4), b_6)), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_4)), BS_AND(b_5, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_AND(b_6, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_AND(b_1, b_4)), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_3)), BS_AND(BS_NOT(b_4), b_7)), BS_AND(b_5, b_6))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_AND(b_2, b_6)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_AND(b_2, b_4)), BS_NOT(BS_OR(b_3, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_4)), BS_AND(b_5, b_7)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_5)), BS_AND(BS_NOT(b_4), b_6)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_7)), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(BS_NOT(b_3), b_7)), BS_AND(b_5, b_6))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_2)), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_NOT(BS_OR(b_2, b_3))), BS_NOT(BS_OR(b_4, b_6)))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, BS_NOT(b_6))), BS_NOT(BS_OR(b_4, b_5))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), b_5), BS_AND(b_1, b_4)), BS_NOT(BS_OR(b_3, b_7)))), BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_5))), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_2, b_5)), BS_NOT(BS_OR(b_4, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_6), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_3, b_5))), BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), BS_NOT(b_7)), BS_AND(b_1, b_2)), BS_NOT(BS_OR(b_5, b_6)))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_4, b_6))), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_AND(b_4, b_5)), BS_AND(b_6, b_7))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_2, b_3)), BS_AND(b_4, b_6)), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_5)), b_6), BS_AND(b_1, b_4))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, b_3)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_1, b_4))), BS_NOT(BS_OR(b_5, b_7))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_3)), BS_AND(b_5, BS_NOT(b_6))), BS_AND(BS_AND(BS_AND(b_1, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(BS_NOT(b_5), b_6))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_3)), b_4), BS_AND(b_1, b_2)), BS_NOT(BS_OR(b_5, b_7))), BS_AND(BS_AND(BS_AND(b_0, b_1), BS_AND(b_3, b_5)), BS_NOT(BS_OR(b_4, b_7))))))), BS_OR(BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, b_3)), BS_AND(BS_NOT(b_5), b_6)), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_4))), BS_NOT(BS_OR(b_5, b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_4)), b_7), BS_AND(b_1, b_3)), BS_NOT(BS_OR(b_5, b_6))), BS_AND(BS_AND(BS_AND(b_0, BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_2))), BS_NOT(BS_OR(b_4, b_5))))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_1, b_2), BS_NOT(BS_OR(b_3, b_4))), BS_AND(b_5, BS_NOT(b_7))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(b_2, b_4)), BS_AND(BS_NOT(b_6), b_7))), BS_OR(BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_2), BS_NOT(b_7)), BS_NOT(BS_OR(b_1, b_6))), BS_AND(b_3, b_4)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_7), BS_AND(b_4, b_5))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_1, b_4))), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(b_0, b_2), BS_AND(b_3, b_4)), BS_AND(b_5, BS_NOT(b_6)))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_3), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_6, BS_NOT(b_7))), BS_AND(BS_AND(BS_AND(b_0, b_5), BS_NOT(BS_OR(b_2, b_3))), BS_AND(BS_NOT(b_4), b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), b_6), BS_NOT(BS_OR(b_2, b_4))), BS_AND(b_3, b_5)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_AND(BS_NOT(b_2), b_7)), BS_AND(b_5, b_6)), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_1)), BS_NOT(BS_OR(b_2, b_3))), BS_AND(b_4, BS_NOT(b_6))))))))), BS_OR(BS_OR(BS_OR(BS_AND(BS_AND(BS_AND(b_2, b_3), BS_AND(b_4, b_5)), BS_AND(b_6, b_7)), BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_6)), BS_AND(b_2, b_3)), BS_AND(b_5, b_7))), BS_OR(BS_AND(BS_AND(BS_AND(b_0, b_4), BS_NOT(BS_OR(b_1, b_2))), BS_AND(BS_NOT(b_5), b_7)), BS_AND(BS_AND(BS_AND(b_1, b_2), BS_AND(b_3, b_5)), BS_AND(b_6, b_7)))), BS_OR(BS_OR(BS_AND(BS_AND(BS_NOT(BS_OR(b_1, b_4)), BS_AND(b_2, b_5)), BS_AND(BS_NOT(b_6), b_7)), BS_AND(BS_AND(BS_AND(BS_AND(b_0, b_1), b_7), BS_NOT(BS_OR(b_2, b_6))), BS_AND(b_3, b_4))), BS_AND(BS_AND(BS_NOT(BS_OR(b_0, b_2)), BS_AND(b_3, b_4)), BS_NOT(BS_OR(b_5, b_7))))));
#elif BOOLMODE==12
/* generated by sbox/anf_cse.py --emit-scheduled - ANF + CSE, 666 2-input ops
         (244 AND + 422 XOR), kill-first gate schedule for shorter live ranges */
      dvbcsa_bs_word_t s_8 = BS_AND(in[0], in[4]);
      dvbcsa_bs_word_t s_9 = BS_AND(in[1], in[7]);
      dvbcsa_bs_word_t s_10 = BS_AND(in[2], in[3]);
      dvbcsa_bs_word_t s_11 = BS_AND(in[5], in[6]);
      dvbcsa_bs_word_t s_13 = BS_AND(in[6], in[7]);
      dvbcsa_bs_word_t s_16 = BS_AND(in[0], in[3]);
      dvbcsa_bs_word_t s_18 = BS_AND(in[1], in[6]);
      dvbcsa_bs_word_t s_24 = BS_AND(in[5], in[7]);
      dvbcsa_bs_word_t s_25 = BS_AND(in[3], in[4]);
      dvbcsa_bs_word_t s_26 = BS_AND(in[1], in[5]);
      dvbcsa_bs_word_t s_27 = BS_AND(in[2], in[4]);
      dvbcsa_bs_word_t s_29 = BS_AND(in[0], in[2]);
      dvbcsa_bs_word_t s_36 = BS_AND(in[1], in[4]);
      dvbcsa_bs_word_t s_57 = BS_AND(in[2], in[6]);
      dvbcsa_bs_word_t s_62 = BS_AND(in[1], in[2]);
      dvbcsa_bs_word_t s_63 = BS_AND(in[3], in[5]);
      dvbcsa_bs_word_t s_69 = BS_AND(in[0], in[6]);
      dvbcsa_bs_word_t s_71 = BS_AND(in[4], in[6]);
      dvbcsa_bs_word_t s_77 = BS_AND(in[2], in[7]);
      dvbcsa_bs_word_t s_97 = BS_AND(in[2], in[5]);
      dvbcsa_bs_word_t s_115 = BS_AND(in[4], in[5]);
      dvbcsa_bs_word_t s_130 = BS_AND(in[3], in[7]);
      dvbcsa_bs_word_t s_188 = BS_AND(in[0], in[1]);
      dvbcsa_bs_word_t s_198 = BS_AND(in[3], in[6]);
      dvbcsa_bs_word_t s_202 = BS_AND(in[0], in[7]);
      dvbcsa_bs_word_t s_230 = BS_AND(in[0], in[5]);
      dvbcsa_bs_word_t s_239 = BS_AND(in[1], in[3]);
      dvbcsa_bs_word_t s_248 = BS_AND(in[4], in[7]);
      dvbcsa_bs_word_t s_391 = BS_XOR(in[1], in[4]);
      dvbcsa_bs_word_t s_158 = BS_AND(in[2], s_26);
      dvbcsa_bs_word_t s_207 = BS_AND(in[0], s_26);
      dvbcsa_bs_word_t s_233 = BS_AND(in[3], s_26);
      dvbcsa_bs_word_t s_234 = BS_AND(in[4], s_26);
      dvbcsa_bs_word_t s_40 = BS_AND(in[5], s_16);
      dvbcsa_bs_word_t s_99 = BS_AND(in[6], s_16);
      dvbcsa_bs_word_t s_105 = BS_AND(in[7], s_16);
      dvbcsa_bs_word_t s_196 = BS_AND(in[1], s_16);
      dvbcsa_bs_word_t s_408 = BS_XOR(s_196, s_198);
      dvbcsa_bs_word_t s_81 = BS_AND(in[2], s_24);
      dvbcsa_bs_word_t s_181 = BS_AND(in[0], s_24);
      dvbcsa_bs_word_t s_195 = BS_AND(in[4], s_24);
      dvbcsa_bs_word_t s_214 = BS_AND(in[3], s_24);
      dvbcsa_bs_word_t s_98 = BS_AND(in[5], s_29);
      dvbcsa_bs_word_t s_189 = BS_AND(in[1], s_29);
      dvbcsa_bs_word_t s_197 = BS_AND(in[6], s_29);
      dvbcsa_bs_word_t s_224 = BS_AND(in[7], s_29);
      dvbcsa_bs_word_t s_114 = BS_AND(in[1], s_25);
      dvbcsa_bs_word_t s_200 = BS_AND(in[6], s_25);
      dvbcsa_bs_word_t s_217 = BS_AND(in[5], s_25);
      dvbcsa_bs_word_t s_235 = BS_AND(in[7], s_25);
      dvbcsa_bs_word_t s_121 = BS_AND(in[6], s_27);
      dvbcsa_bs_word_t s_174 = BS_AND(in[1], s_27);
      dvbcsa_bs_word_t s_175 = BS_AND(in[5], s_27);
      dvbcsa_bs_word_t s_249 = BS_AND(in[7], s_27);
      dvbcsa_bs_word_t s_49 = BS_AND(in[0], s_13);
      dvbcsa_bs_word_t s_86 = BS_AND(in[3], s_13);
      dvbcsa_bs_word_t s_107 = BS_AND(in[4], s_13);
      dvbcsa_bs_word_t s_221 = BS_AND(in[2], s_13);
      dvbcsa_bs_word_t s_72 = BS_AND(in[4], s_18);
      dvbcsa_bs_word_t s_118 = BS_AND(in[0], s_18);
      dvbcsa_bs_word_t s_119 = BS_AND(in[2], s_18);
      dvbcsa_bs_word_t s_199 = BS_AND(in[3], s_18);
      dvbcsa_bs_word_t s_644 = BS_XOR(in[4], s_18);
      dvbcsa_bs_word_t s_22 = BS_AND(in[1], s_11);
      dvbcsa_bs_word_t s_45 = BS_AND(in[0], s_22);
      dvbcsa_bs_word_t s_74 = BS_AND(in[2], s_22);
      dvbcsa_bs_word_t s_151 = BS_AND(in[3], s_22);
      dvbcsa_bs_word_t s_213 = BS_AND(in[4], s_22);
      dvbcsa_bs_word_t s_425 = BS_XOR(s_213, s_214);
      dvbcsa_bs_word_t s_28 = BS_AND(in[7], s_11);
      dvbcsa_bs_word_t s_93 = BS_AND(in[0], s_28);
      dvbcsa_bs_word_t s_142 = BS_AND(in[3], s_28);
      dvbcsa_bs_word_t s_170 = BS_AND(in[2], s_28);
      dvbcsa_bs_word_t s_206 = BS_AND(in[4], s_28);
      dvbcsa_bs_word_t s_410 = BS_XOR(s_200, s_206);
      dvbcsa_bs_word_t s_103 = BS_AND(in[4], s_11);
      dvbcsa_bs_word_t s_110 = BS_AND(in[0], s_11);
      dvbcsa_bs_word_t s_251 = BS_AND(in[2], s_11);
      dvbcsa_bs_word_t s_12 = BS_AND(in[3], s_8);
      dvbcsa_bs_word_t s_38 = BS_AND(in[1], s_12);
      dvbcsa_bs_word_t s_43 = BS_AND(in[6], s_12);
      dvbcsa_bs_word_t s_67 = BS_AND(in[5], s_12);
      dvbcsa_bs_word_t s_273 = BS_XOR(in[3], s_67);
      dvbcsa_bs_word_t s_314 = BS_XOR(s_114, s_273);
      dvbcsa_bs_word_t s_154 = BS_AND(in[7], s_12);
      dvbcsa_bs_word_t s_277 = BS_XOR(s_27, s_43);
      dvbcsa_bs_word_t s_15 = BS_AND(in[2], s_8);
      dvbcsa_bs_word_t s_66 = BS_AND(in[5], s_15);
      dvbcsa_bs_word_t s_122 = BS_AND(in[6], s_15);
      dvbcsa_bs_word_t s_320 = BS_XOR(s_122, s_142);
      dvbcsa_bs_word_t s_132 = BS_AND(in[7], s_15);
      dvbcsa_bs_word_t s_146 = BS_AND(in[1], s_15);
      dvbcsa_bs_word_t s_37 = BS_AND(in[1], s_8);
      dvbcsa_bs_word_t s_261 = BS_XOR(s_37, s_49);
      dvbcsa_bs_word_t s_283 = BS_XOR(s_69, s_261);
      dvbcsa_bs_word_t s_116 = BS_AND(in[5], s_8);
      dvbcsa_bs_word_t s_309 = BS_XOR(s_28, s_116);
      dvbcsa_bs_word_t s_148 = BS_AND(in[6], s_8);
      dvbcsa_bs_word_t s_178 = BS_AND(in[7], s_8);
      dvbcsa_bs_word_t s_370 = BS_XOR(s_175, s_178);
      dvbcsa_bs_word_t s_17 = BS_AND(in[5], s_9);
      dvbcsa_bs_word_t s_275 = BS_XOR(s_17, s_81);
      dvbcsa_bs_word_t s_33 = BS_AND(in[3], s_17);
      dvbcsa_bs_word_t s_47 = BS_AND(in[2], s_17);
      dvbcsa_bs_word_t s_155 = BS_AND(in[0], s_17);
      dvbcsa_bs_word_t s_203 = BS_AND(in[4], s_17);
      dvbcsa_bs_word_t s_19 = BS_AND(in[6], s_9);
      dvbcsa_bs_word_t s_59 = BS_AND(in[0], s_19);
      dvbcsa_bs_word_t s_618 = BS_XOR(s_27, s_59);
      dvbcsa_bs_word_t s_184 = BS_AND(in[2], s_19);
      dvbcsa_bs_word_t s_204 = BS_AND(in[3], s_19);
      dvbcsa_bs_word_t s_212 = BS_AND(in[4], s_19);
      dvbcsa_bs_word_t s_257 = BS_XOR(s_19, s_33);
      dvbcsa_bs_word_t s_127 = BS_AND(in[0], s_9);
      dvbcsa_bs_word_t s_128 = BS_AND(in[2], s_9);
      dvbcsa_bs_word_t s_324 = BS_XOR(s_128, s_275);
      dvbcsa_bs_word_t s_369 = BS_XOR(s_174, s_324);
      dvbcsa_bs_word_t s_153 = BS_AND(in[4], s_9);
      dvbcsa_bs_word_t s_619 = BS_XOR(s_618, s_153);
      dvbcsa_bs_word_t s_392 = BS_XOR(s_146, s_153);
      dvbcsa_bs_word_t s_164 = BS_AND(in[3], s_9);
      dvbcsa_bs_word_t s_21 = BS_AND(in[0], s_10);
      dvbcsa_bs_word_t s_78 = BS_AND(in[7], s_21);
      dvbcsa_bs_word_t s_310 = BS_XOR(s_77, s_78);
      dvbcsa_bs_word_t s_96 = BS_AND(in[1], s_21);
      dvbcsa_bs_word_t s_120 = BS_AND(in[6], s_21);
      dvbcsa_bs_word_t s_246 = BS_AND(in[5], s_21);
      dvbcsa_bs_word_t s_23 = BS_AND(in[4], s_10);
      dvbcsa_bs_word_t s_117 = BS_AND(in[5], s_23);
      dvbcsa_bs_word_t s_316 = BS_XOR(s_117, s_283);
      dvbcsa_bs_word_t s_338 = BS_XOR(s_309, s_316);
      dvbcsa_bs_word_t s_160 = BS_AND(in[6], s_23);
      dvbcsa_bs_word_t s_172 = BS_AND(in[1], s_23);
      dvbcsa_bs_word_t s_244 = BS_AND(in[7], s_23);
      dvbcsa_bs_word_t s_420 = BS_XOR(s_18, s_172);
      dvbcsa_bs_word_t s_147 = BS_AND(in[5], s_10);
      dvbcsa_bs_word_t s_152 = BS_AND(in[7], s_10);
      dvbcsa_bs_word_t s_159 = BS_AND(in[6], s_10);
      dvbcsa_bs_word_t s_216 = BS_AND(in[1], s_10);
      dvbcsa_bs_word_t s_427 = BS_XOR(in[2], s_216);
      dvbcsa_bs_word_t s_467 = BS_XOR(s_10, s_212);
      dvbcsa_bs_word_t s_48 = BS_AND(s_17, s_27);
      dvbcsa_bs_word_t s_149 = BS_AND(s_18, s_27);
      dvbcsa_bs_word_t s_346 = BS_XOR(s_96, s_149);
      dvbcsa_bs_word_t s_223 = BS_AND(s_27, s_28);
      dvbcsa_bs_word_t s_226 = BS_AND(s_19, s_27);
      dvbcsa_bs_word_t s_446 = BS_XOR(s_29, s_226);
      dvbcsa_bs_word_t s_104 = BS_AND(s_22, s_27);
      dvbcsa_bs_word_t s_183 = BS_AND(s_24, s_27);
      dvbcsa_bs_word_t s_58 = BS_AND(s_11, s_27);
      dvbcsa_bs_word_t s_133 = BS_AND(s_9, s_27);
      dvbcsa_bs_word_t s_208 = BS_AND(s_13, s_27);
      dvbcsa_bs_word_t s_421 = BS_XOR(s_207, s_208);
      dvbcsa_bs_word_t s_42 = BS_AND(s_18, s_29);
      dvbcsa_bs_word_t s_260 = BS_XOR(s_36, s_42);
      dvbcsa_bs_word_t s_280 = BS_XOR(s_63, s_260);
      dvbcsa_bs_word_t s_85 = BS_AND(s_19, s_29);
      dvbcsa_bs_word_t s_293 = BS_XOR(s_85, s_86);
      dvbcsa_bs_word_t s_136 = BS_AND(s_17, s_29);
      dvbcsa_bs_word_t s_368 = BS_XOR(s_23, s_136);
      dvbcsa_bs_word_t s_141 = BS_AND(s_28, s_29);
      dvbcsa_bs_word_t s_194 = BS_AND(s_24, s_29);
      dvbcsa_bs_word_t s_201 = BS_AND(s_22, s_29);
      dvbcsa_bs_word_t s_411 = BS_XOR(s_201, s_202);
      dvbcsa_bs_word_t s_456 = BS_XOR(in[5], s_411);
      dvbcsa_bs_word_t s_231 = BS_AND(s_26, s_29);
      dvbcsa_bs_word_t s_102 = BS_AND(s_11, s_29);
      dvbcsa_bs_word_t s_129 = BS_AND(s_9, s_29);
      dvbcsa_bs_word_t s_315 = BS_XOR(s_115, s_129);
      dvbcsa_bs_word_t s_366 = BS_XOR(in[7], s_315);
      dvbcsa_bs_word_t s_250 = BS_AND(s_13, s_29);
      dvbcsa_bs_word_t s_73 = BS_AND(s_18, s_23);
      dvbcsa_bs_word_t s_92 = BS_AND(s_19, s_23);
      dvbcsa_bs_word_t s_109 = BS_AND(s_23, s_28);
      dvbcsa_bs_word_t s_304 = BS_XOR(s_103, s_109);
      dvbcsa_bs_word_t s_352 = BS_XOR(s_154, s_304);
      dvbcsa_bs_word_t s_236 = BS_AND(s_17, s_23);
      dvbcsa_bs_word_t s_463 = BS_XOR(s_235, s_236);
      dvbcsa_bs_word_t s_111 = BS_AND(s_23, s_24);
      dvbcsa_bs_word_t s_163 = BS_AND(s_22, s_23);
      dvbcsa_bs_word_t s_240 = BS_AND(s_23, s_26);
      dvbcsa_bs_word_t s_468 = BS_XOR(s_239, s_240);
      dvbcsa_bs_word_t s_61 = BS_AND(s_13, s_23);
      dvbcsa_bs_word_t s_299 = BS_XOR(s_59, s_61);
      dvbcsa_bs_word_t s_350 = BS_XOR(s_151, s_299);
      dvbcsa_bs_word_t s_165 = BS_AND(s_9, s_23);
      dvbcsa_bs_word_t s_363 = BS_XOR(s_165, s_170);
      dvbcsa_bs_word_t s_193 = BS_AND(s_11, s_23);
      dvbcsa_bs_word_t s_20 = BS_AND(s_9, s_11);
      dvbcsa_bs_word_t s_113 = BS_AND(s_20, s_23);
      dvbcsa_bs_word_t s_157 = BS_AND(s_20, s_27);
      dvbcsa_bs_word_t s_393 = BS_XOR(s_157, s_194);
      dvbcsa_bs_word_t s_215 = BS_AND(s_20, s_29);
      dvbcsa_bs_word_t s_426 = BS_XOR(s_215, s_425);
      dvbcsa_bs_word_t s_473 = BS_XOR(s_244, s_426);
      dvbcsa_bs_word_t s_276 = BS_XOR(s_20, s_66);
      dvbcsa_bs_word_t s_357 = BS_XOR(s_111, s_113);
      dvbcsa_bs_word_t s_358 = BS_XOR(s_158, s_357);
      dvbcsa_bs_word_t s_52 = BS_AND(in[4], s_20);
      dvbcsa_bs_word_t s_586 = BS_XOR(s_33, s_52);
      dvbcsa_bs_word_t s_587 = BS_XOR(s_586, s_57);
      dvbcsa_bs_word_t s_588 = BS_XOR(s_587, s_77);
      dvbcsa_bs_word_t s_589 = BS_XOR(s_588, s_96);
      dvbcsa_bs_word_t s_274 = BS_XOR(s_8, s_52);
      dvbcsa_bs_word_t s_317 = BS_XOR(s_118, s_274);
      dvbcsa_bs_word_t s_112 = BS_AND(in[3], s_20);
      dvbcsa_bs_word_t s_308 = BS_XOR(s_110, s_112);
      dvbcsa_bs_word_t s_186 = BS_AND(in[0], s_20);
      dvbcsa_bs_word_t s_187 = BS_AND(in[2], s_20);
      dvbcsa_bs_word_t s_376 = BS_XOR(s_183, s_187);
      dvbcsa_bs_word_t s_406 = BS_XOR(s_24, s_358);
      dvbcsa_bs_word_t s_457 = BS_XOR(s_230, s_406);
      dvbcsa_bs_word_t s_30 = BS_AND(s_12, s_20);
      dvbcsa_bs_word_t s_252 = BS_XOR(s_15, s_30);
      dvbcsa_bs_word_t s_253 = BS_XOR(s_12, s_252);
      dvbcsa_bs_word_t s_258 = BS_XOR(s_25, s_253);
      dvbcsa_bs_word_t s_286 = BS_XOR(s_73, s_258);
      dvbcsa_bs_word_t s_53 = BS_AND(s_20, s_25);
      dvbcsa_bs_word_t s_266 = BS_XOR(s_48, s_53);
      dvbcsa_bs_word_t s_243 = BS_AND(s_15, s_20);
      dvbcsa_bs_word_t s_94 = BS_AND(s_8, s_20);
      dvbcsa_bs_word_t s_143 = BS_AND(s_10, s_20);
      dvbcsa_bs_word_t s_144 = BS_AND(s_20, s_21);
      dvbcsa_bs_word_t s_333 = BS_XOR(s_144, s_280);
      dvbcsa_bs_word_t s_228 = BS_AND(s_16, s_20);
      dvbcsa_bs_word_t s_44 = BS_AND(s_12, s_18);
      dvbcsa_bs_word_t s_645 = BS_XOR(s_644, s_44);
      dvbcsa_bs_word_t s_91 = BS_AND(s_12, s_19);
      dvbcsa_bs_word_t s_527 = BS_XOR(s_61, s_91);
      dvbcsa_bs_word_t s_528 = BS_XOR(s_527, s_92);
      dvbcsa_bs_word_t s_529 = BS_XOR(s_528, s_111);
      dvbcsa_bs_word_t s_95 = BS_AND(s_12, s_28);
      dvbcsa_bs_word_t s_313 = BS_XOR(s_95, s_119);
      dvbcsa_bs_word_t s_340 = BS_XOR(s_313, s_320);
      dvbcsa_bs_word_t s_220 = BS_AND(s_12, s_24);
      dvbcsa_bs_word_t s_429 = BS_XOR(s_217, s_220);
      dvbcsa_bs_word_t s_225 = BS_AND(s_12, s_17);
      dvbcsa_bs_word_t s_448 = BS_XOR(s_225, s_391);
      dvbcsa_bs_word_t s_68 = BS_AND(s_12, s_26);
      dvbcsa_bs_word_t s_282 = BS_XOR(s_68, s_94);
      dvbcsa_bs_word_t s_76 = BS_AND(s_12, s_22);
      dvbcsa_bs_word_t s_289 = BS_XOR(s_76, s_277);
      dvbcsa_bs_word_t s_125 = BS_AND(s_11, s_12);
      dvbcsa_bs_word_t s_318 = BS_XOR(s_120, s_125);
      dvbcsa_bs_word_t s_135 = BS_AND(s_9, s_12);
      dvbcsa_bs_word_t s_329 = BS_XOR(s_135, s_293);
      dvbcsa_bs_word_t s_378 = BS_XOR(s_186, s_329);
      dvbcsa_bs_word_t s_185 = BS_AND(s_12, s_13);
      dvbcsa_bs_word_t s_377 = BS_XOR(s_184, s_185);
      dvbcsa_bs_word_t s_436 = BS_XOR(s_377, s_378);
      dvbcsa_bs_word_t s_100 = BS_AND(s_15, s_18);
      dvbcsa_bs_word_t s_303 = BS_XOR(s_100, s_102);
      dvbcsa_bs_word_t s_344 = BS_XOR(all1, s_303);
      dvbcsa_bs_word_t s_108 = BS_AND(s_15, s_19);
      dvbcsa_bs_word_t s_305 = BS_XOR(s_104, s_108);
      dvbcsa_bs_word_t s_351 = BS_XOR(s_152, s_305);
      dvbcsa_bs_word_t s_399 = BS_XOR(s_344, s_351);
      dvbcsa_bs_word_t s_138 = BS_AND(s_15, s_17);
      dvbcsa_bs_word_t s_327 = BS_XOR(s_132, s_138);
      dvbcsa_bs_word_t s_145 = BS_AND(s_15, s_28);
      dvbcsa_bs_word_t s_156 = BS_AND(s_15, s_24);
      dvbcsa_bs_word_t s_134 = BS_AND(s_9, s_15);
      dvbcsa_bs_word_t s_328 = BS_XOR(s_134, s_141);
      dvbcsa_bs_word_t s_343 = BS_XOR(s_328, s_333);
      dvbcsa_bs_word_t s_385 = BS_XOR(s_338, s_343);
      dvbcsa_bs_word_t s_161 = BS_AND(s_11, s_15);
      dvbcsa_bs_word_t s_361 = BS_XOR(s_161, s_164);
      dvbcsa_bs_word_t s_415 = BS_XOR(s_361, s_410);
      dvbcsa_bs_word_t s_458 = BS_XOR(s_231, s_415);
      dvbcsa_bs_word_t s_177 = BS_AND(s_15, s_22);
      dvbcsa_bs_word_t s_190 = BS_AND(s_15, s_26);
      dvbcsa_bs_word_t s_50 = BS_AND(s_13, s_15);
      dvbcsa_bs_word_t s_123 = BS_AND(s_18, s_25);
      dvbcsa_bs_word_t s_312 = BS_XOR(s_92, s_123);
      dvbcsa_bs_word_t s_139 = BS_AND(s_17, s_25);
      dvbcsa_bs_word_t s_331 = BS_XOR(s_139, s_282);
      dvbcsa_bs_word_t s_167 = BS_AND(s_24, s_25);
      dvbcsa_bs_word_t s_360 = BS_XOR(s_160, s_167);
      dvbcsa_bs_word_t s_227 = BS_AND(s_19, s_25);
      dvbcsa_bs_word_t s_229 = BS_AND(s_25, s_28);
      dvbcsa_bs_word_t s_447 = BS_XOR(s_224, s_229);
      dvbcsa_bs_word_t s_55 = BS_AND(s_25, s_26);
      dvbcsa_bs_word_t s_298 = BS_XOR(s_55, s_57);
      dvbcsa_bs_word_t s_302 = BS_XOR(s_99, s_298);
      dvbcsa_bs_word_t s_555 = BS_XOR(s_55, s_78);
      dvbcsa_bs_word_t s_556 = BS_XOR(s_555, s_146);
      dvbcsa_bs_word_t s_557 = BS_XOR(s_556, s_157);
      dvbcsa_bs_word_t s_558 = BS_XOR(s_557, s_172);
      dvbcsa_bs_word_t s_347 = BS_XOR(s_147, s_302);
      dvbcsa_bs_word_t s_395 = BS_XOR(s_189, s_347);
      dvbcsa_bs_word_t s_450 = BS_XOR(s_228, s_395);
      dvbcsa_bs_word_t s_559 = BS_XOR(s_558, s_234);
      dvbcsa_bs_word_t s_560 = BS_XOR(s_559, s_248);
      dvbcsa_bs_word_t s_561 = BS_XOR(s_560, s_249);
      dvbcsa_bs_word_t s_562 = BS_XOR(s_561, s_250);
      dvbcsa_bs_word_t s_563 = BS_XOR(s_562, s_260);
      dvbcsa_bs_word_t s_564 = BS_XOR(s_563, s_261);
      dvbcsa_bs_word_t s_162 = BS_AND(s_11, s_25);
      dvbcsa_bs_word_t s_359 = BS_XOR(s_159, s_162);
      dvbcsa_bs_word_t s_365 = BS_XOR(s_359, s_363);
      dvbcsa_bs_word_t s_179 = BS_AND(s_9, s_25);
      dvbcsa_bs_word_t s_373 = BS_XOR(s_179, s_310);
      dvbcsa_bs_word_t s_428 = BS_XOR(s_26, s_373);
      dvbcsa_bs_word_t s_232 = BS_AND(s_22, s_25);
      dvbcsa_bs_word_t s_60 = BS_AND(s_13, s_25);
      dvbcsa_bs_word_t s_34 = BS_AND(s_8, s_17);
      dvbcsa_bs_word_t s_65 = BS_AND(s_8, s_26);
      dvbcsa_bs_word_t s_279 = BS_XOR(s_62, s_65);
      dvbcsa_bs_word_t s_90 = BS_AND(s_8, s_19);
      dvbcsa_bs_word_t s_285 = BS_XOR(s_72, s_90);
      dvbcsa_bs_word_t s_296 = BS_XOR(s_279, s_285);
      dvbcsa_bs_word_t s_137 = BS_AND(s_8, s_24);
      dvbcsa_bs_word_t s_191 = BS_AND(s_8, s_18);
      dvbcsa_bs_word_t s_394 = BS_XOR(s_188, s_191);
      dvbcsa_bs_word_t s_398 = BS_XOR(s_195, s_394);
      dvbcsa_bs_word_t s_238 = BS_AND(s_8, s_28);
      dvbcsa_bs_word_t s_465 = BS_XOR(s_238, s_421);
      dvbcsa_bs_word_t s_131 = BS_AND(s_8, s_9);
      dvbcsa_bs_word_t s_326 = BS_XOR(s_131, s_289);
      dvbcsa_bs_word_t s_176 = BS_AND(s_8, s_22);
      dvbcsa_bs_word_t s_218 = BS_AND(s_8, s_11);
      dvbcsa_bs_word_t s_430 = BS_XOR(s_218, s_370);
      dvbcsa_bs_word_t s_169 = BS_AND(s_8, s_13);
      dvbcsa_bs_word_t s_362 = BS_XOR(s_163, s_169);
      dvbcsa_bs_word_t s_409 = BS_XOR(s_197, s_362);
      dvbcsa_bs_word_t s_14 = BS_AND(s_8, s_10);
      dvbcsa_bs_word_t s_480 = BS_XOR(s_14, s_43);
      dvbcsa_bs_word_t s_54 = BS_AND(s_10, s_26);
      dvbcsa_bs_word_t s_83 = BS_AND(s_10, s_24);
      dvbcsa_bs_word_t s_205 = BS_AND(s_10, s_28);
      dvbcsa_bs_word_t s_412 = BS_XOR(s_203, s_205);
      dvbcsa_bs_word_t s_237 = BS_AND(s_10, s_19);
      dvbcsa_bs_word_t s_241 = BS_AND(s_10, s_18);
      dvbcsa_bs_word_t s_469 = BS_XOR(s_241, s_467);
      dvbcsa_bs_word_t s_472 = BS_XOR(s_468, s_469);
      dvbcsa_bs_word_t s_242 = BS_AND(s_10, s_17);
      dvbcsa_bs_word_t s_470 = BS_XOR(s_242, s_243);
      dvbcsa_bs_word_t s_32 = BS_AND(s_10, s_22);
      dvbcsa_bs_word_t s_173 = BS_AND(s_9, s_10);
      dvbcsa_bs_word_t s_590 = BS_XOR(s_589, s_173);
      dvbcsa_bs_word_t s_591 = BS_XOR(s_590, s_251);
      dvbcsa_bs_word_t s_592 = BS_XOR(s_591, s_258);
      dvbcsa_bs_word_t s_423 = BS_XOR(in[0], s_173);
      dvbcsa_bs_word_t s_192 = BS_AND(s_10, s_11);
      dvbcsa_bs_word_t s_396 = BS_XOR(s_190, s_192);
      dvbcsa_bs_word_t s_404 = BS_XOR(s_396, s_399);
      dvbcsa_bs_word_t s_453 = BS_XOR(s_404, s_446);
      dvbcsa_bs_word_t s_168 = BS_AND(s_10, s_13);
      dvbcsa_bs_word_t s_407 = BS_XOR(s_168, s_199);
      dvbcsa_bs_word_t s_417 = BS_XOR(s_407, s_412);
      dvbcsa_bs_word_t s_501 = BS_XOR(s_13, s_32);
      dvbcsa_bs_word_t s_502 = BS_XOR(s_501, s_136);
      dvbcsa_bs_word_t s_503 = BS_XOR(s_502, s_253);
      dvbcsa_bs_word_t s_41 = BS_AND(s_21, s_26);
      dvbcsa_bs_word_t s_262 = BS_XOR(s_38, s_41);
      dvbcsa_bs_word_t s_287 = BS_XOR(s_74, s_262);
      dvbcsa_bs_word_t s_319 = BS_XOR(s_121, s_287);
      dvbcsa_bs_word_t s_372 = BS_XOR(s_177, s_319);
      dvbcsa_bs_word_t s_64 = BS_AND(s_16, s_26);
      dvbcsa_bs_word_t s_56 = BS_AND(s_14, s_26);
      dvbcsa_bs_word_t s_271 = BS_XOR(s_56, s_58);
      dvbcsa_bs_word_t s_272 = BS_XOR(s_60, s_271);
      dvbcsa_bs_word_t s_300 = BS_XOR(s_97, s_272);
      dvbcsa_bs_word_t s_348 = BS_XOR(s_148, s_300);
      dvbcsa_bs_word_t s_397 = BS_XOR(s_193, s_348);
      dvbcsa_bs_word_t s_401 = BS_XOR(s_352, s_397);
      dvbcsa_bs_word_t s_452 = BS_XOR(s_398, s_401);
      dvbcsa_bs_word_t s_455 = BS_XOR(s_448, s_452);
      dvbcsa_bs_word_t s_70 = BS_AND(s_16, s_18);
      dvbcsa_bs_word_t s_278 = BS_XOR(s_44, s_70);
      dvbcsa_bs_word_t s_323 = BS_XOR(s_127, s_278);
      dvbcsa_bs_word_t s_375 = BS_XOR(s_181, s_323);
      dvbcsa_bs_word_t s_82 = BS_AND(s_16, s_24);
      dvbcsa_bs_word_t s_87 = BS_AND(s_16, s_19);
      dvbcsa_bs_word_t s_166 = BS_AND(s_16, s_17);
      dvbcsa_bs_word_t s_364 = BS_XOR(s_166, s_308);
      dvbcsa_bs_word_t s_413 = BS_XOR(s_204, s_364);
      dvbcsa_bs_word_t s_459 = BS_XOR(s_232, s_413);
      dvbcsa_bs_word_t s_222 = BS_AND(s_16, s_28);
      dvbcsa_bs_word_t s_432 = BS_XOR(s_222, s_372);
      dvbcsa_bs_word_t s_442 = BS_XOR(s_429, s_432);
      dvbcsa_bs_word_t s_46 = BS_AND(s_16, s_22);
      dvbcsa_bs_word_t s_265 = BS_XOR(s_46, s_47);
      dvbcsa_bs_word_t s_281 = BS_XOR(s_64, s_265);
      dvbcsa_bs_word_t s_325 = BS_XOR(s_130, s_281);
      dvbcsa_bs_word_t s_339 = BS_XOR(s_312, s_325);
      dvbcsa_bs_word_t s_106 = BS_AND(s_13, s_16);
      dvbcsa_bs_word_t s_301 = BS_XOR(s_98, s_106);
      dvbcsa_bs_word_t s_307 = BS_XOR(s_107, s_301);
      dvbcsa_bs_word_t s_354 = BS_XOR(s_156, s_307);
      dvbcsa_bs_word_t s_150 = BS_AND(s_11, s_16);
      dvbcsa_bs_word_t s_349 = BS_XOR(s_150, s_346);
      dvbcsa_bs_word_t s_400 = BS_XOR(s_349, s_350);
      dvbcsa_bs_word_t s_403 = BS_XOR(s_393, s_400);
      dvbcsa_bs_word_t s_451 = BS_XOR(s_392, s_403);
      dvbcsa_bs_word_t s_454 = BS_XOR(s_447, s_451);
      dvbcsa_bs_word_t s_211 = BS_AND(s_9, s_16);
      dvbcsa_bs_word_t s_424 = BS_XOR(s_211, s_423);
      dvbcsa_bs_word_t s_471 = BS_XOR(s_424, s_470);
      dvbcsa_bs_word_t s_356 = BS_XOR(s_9, s_16);
      dvbcsa_bs_word_t s_414 = BS_XOR(s_356, s_360);
      dvbcsa_bs_word_t s_418 = BS_XOR(s_408, s_414);
      dvbcsa_bs_word_t s_461 = BS_XOR(s_418, s_456);
      dvbcsa_bs_word_t s_79 = BS_AND(s_9, s_21);
      dvbcsa_bs_word_t s_80 = BS_AND(s_9, s_14);
      dvbcsa_bs_word_t s_284 = BS_XOR(s_71, s_80);
      dvbcsa_bs_word_t s_84 = BS_AND(s_17, s_21);
      dvbcsa_bs_word_t s_311 = BS_XOR(s_84, s_91);
      dvbcsa_bs_word_t s_481 = BS_XOR(s_480, s_84);
      dvbcsa_bs_word_t s_482 = BS_XOR(s_481, s_95);
      dvbcsa_bs_word_t s_483 = BS_XOR(s_482, s_281);
      dvbcsa_bs_word_t s_140 = BS_AND(s_14, s_17);
      dvbcsa_bs_word_t s_530 = BS_XOR(s_529, s_140);
      dvbcsa_bs_word_t s_531 = BS_XOR(s_530, s_234);
      dvbcsa_bs_word_t s_532 = BS_XOR(s_531, s_246);
      dvbcsa_bs_word_t s_367 = BS_XOR(s_22, s_140);
      dvbcsa_bs_word_t s_379 = BS_XOR(s_311, s_331);
      dvbcsa_bs_word_t s_89 = BS_AND(s_19, s_21);
      dvbcsa_bs_word_t s_209 = BS_AND(s_14, s_19);
      dvbcsa_bs_word_t s_422 = BS_XOR(s_209, s_420);
      dvbcsa_bs_word_t s_464 = BS_XOR(s_237, s_422);
      dvbcsa_bs_word_t s_171 = BS_AND(s_21, s_28);
      dvbcsa_bs_word_t s_210 = BS_AND(s_14, s_28);
      dvbcsa_bs_word_t s_462 = BS_XOR(s_210, s_233);
      dvbcsa_bs_word_t s_466 = BS_XOR(s_462, s_464);
      dvbcsa_bs_word_t s_405 = BS_XOR(in[6], s_171);
      dvbcsa_bs_word_t s_416 = BS_XOR(s_365, s_405);
      dvbcsa_bs_word_t s_419 = BS_XOR(s_409, s_416);
      dvbcsa_bs_word_t s_460 = BS_XOR(s_417, s_419);
      dvbcsa_bs_word_t s_182 = BS_AND(s_21, s_24);
      dvbcsa_bs_word_t s_371 = BS_XOR(s_176, s_182);
      dvbcsa_bs_word_t s_388 = BS_XOR(s_368, s_371);
      dvbcsa_bs_word_t s_35 = BS_AND(s_14, s_24);
      dvbcsa_bs_word_t s_255 = BS_XOR(s_11, s_35);
      dvbcsa_bs_word_t s_270 = BS_XOR(s_54, s_255);
      dvbcsa_bs_word_t s_504 = BS_XOR(s_503, s_255);
      dvbcsa_bs_word_t s_505 = BS_XOR(s_504, s_274);
      dvbcsa_bs_word_t s_306 = BS_XOR(s_105, s_270);
      dvbcsa_bs_word_t s_353 = BS_XOR(s_155, s_306);
      dvbcsa_bs_word_t s_438 = BS_XOR(s_385, s_388);
      dvbcsa_bs_word_t s_445 = BS_XOR(s_438, s_442);
      dvbcsa_bs_word_t s_75 = BS_AND(s_11, s_21);
      dvbcsa_bs_word_t s_288 = BS_XOR(s_75, s_93);
      dvbcsa_bs_word_t s_334 = BS_XOR(s_145, s_288);
      dvbcsa_bs_word_t s_484 = BS_XOR(s_483, s_288);
      dvbcsa_bs_word_t s_219 = BS_AND(s_11, s_14);
      dvbcsa_bs_word_t s_431 = BS_XOR(s_219, s_221);
      dvbcsa_bs_word_t s_440 = BS_XOR(s_427, s_431);
      dvbcsa_bs_word_t s_245 = BS_AND(s_18, s_21);
      dvbcsa_bs_word_t s_620 = BS_XOR(s_619, s_245);
      dvbcsa_bs_word_t s_621 = BS_XOR(s_620, s_265);
      dvbcsa_bs_word_t s_622 = BS_XOR(s_621, s_278);
      dvbcsa_bs_word_t s_101 = BS_AND(s_14, s_18);
      dvbcsa_bs_word_t s_646 = BS_XOR(s_645, s_101);
      dvbcsa_bs_word_t s_647 = BS_XOR(s_646, s_113);
      dvbcsa_bs_word_t s_648 = BS_XOR(s_647, s_168);
      dvbcsa_bs_word_t s_649 = BS_XOR(s_648, s_171);
      dvbcsa_bs_word_t s_650 = BS_XOR(s_649, s_210);
      dvbcsa_bs_word_t s_651 = BS_XOR(s_650, s_212);
      dvbcsa_bs_word_t s_652 = BS_XOR(s_651, s_245);
      dvbcsa_bs_word_t s_345 = BS_XOR(s_21, s_101);
      dvbcsa_bs_word_t s_355 = BS_XOR(s_345, s_354);
      dvbcsa_bs_word_t s_247 = BS_AND(s_21, s_22);
      dvbcsa_bs_word_t s_533 = BS_XOR(s_532, s_247);
      dvbcsa_bs_word_t s_534 = BS_XOR(s_533, s_252);
      dvbcsa_bs_word_t s_88 = BS_AND(s_13, s_21);
      dvbcsa_bs_word_t s_294 = BS_XOR(s_87, s_88);
      dvbcsa_bs_word_t s_297 = BS_XOR(s_284, s_294);
      dvbcsa_bs_word_t s_330 = BS_XOR(s_137, s_297);
      dvbcsa_bs_word_t s_126 = BS_AND(s_14, s_22);
      dvbcsa_bs_word_t s_322 = BS_XOR(s_126, s_276);
      dvbcsa_bs_word_t s_380 = BS_XOR(s_317, s_322);
      dvbcsa_bs_word_t s_433 = BS_XOR(s_223, s_380);
      dvbcsa_bs_word_t s_443 = BS_XOR(s_433, s_440);
      dvbcsa_bs_word_t s_381 = BS_XOR(s_326, s_330);
      dvbcsa_bs_word_t s_402 = BS_XOR(s_353, s_355);
      dvbcsa_bs_word_t s_449 = BS_XOR(s_227, s_402);
      dvbcsa_bs_word_t s_435 = BS_XOR(s_375, s_381);
      dvbcsa_bs_word_t s_31 = BS_AND(in[5], s_14);
      dvbcsa_bs_word_t s_254 = BS_XOR(s_31, s_34);
      dvbcsa_bs_word_t s_268 = BS_XOR(s_254, s_257);
      dvbcsa_bs_word_t s_269 = BS_XOR(s_266, s_268);
      dvbcsa_bs_word_t s_653 = BS_XOR(s_652, s_254);
      dvbcsa_bs_word_t s_654 = BS_XOR(s_653, s_262);
      dvbcsa_bs_word_t s_655 = BS_XOR(s_654, s_270);
      dvbcsa_bs_word_t s_656 = BS_XOR(s_655, s_280);
      dvbcsa_bs_word_t s_657 = BS_XOR(s_656, s_282);
      dvbcsa_bs_word_t s_658 = BS_XOR(s_657, s_289);
      dvbcsa_bs_word_t s_659 = BS_XOR(s_658, s_302);
      dvbcsa_bs_word_t s_660 = BS_XOR(s_659, s_308);
      dvbcsa_bs_word_t s_661 = BS_XOR(s_660, s_315);
      dvbcsa_bs_word_t s_662 = BS_XOR(s_661, s_330);
      dvbcsa_bs_word_t s_663 = BS_XOR(s_662, s_352);
      dvbcsa_bs_word_t s_664 = BS_XOR(s_663, s_361);
      dvbcsa_bs_word_t s_290 = BS_XOR(s_79, s_269);
      dvbcsa_bs_word_t s_332 = BS_XOR(s_143, s_290);
      dvbcsa_bs_word_t s_623 = BS_XOR(s_622, s_290);
      dvbcsa_bs_word_t s_382 = BS_XOR(s_332, s_339);
      dvbcsa_bs_word_t s_387 = BS_XOR(s_367, s_382);
      dvbcsa_bs_word_t s_437 = BS_XOR(s_379, s_387);
      dvbcsa_bs_word_t s_444 = BS_XOR(s_436, s_437);
      dvbcsa_bs_word_t s_39 = BS_AND(in[1], s_14);
      dvbcsa_bs_word_t s_259 = BS_XOR(s_32, s_39);
      dvbcsa_bs_word_t s_264 = BS_XOR(s_45, s_259);
      dvbcsa_bs_word_t s_292 = BS_XOR(s_83, s_264);
      dvbcsa_bs_word_t s_565 = BS_XOR(s_564, s_264);
      dvbcsa_bs_word_t s_566 = BS_XOR(s_565, s_275);
      dvbcsa_bs_word_t s_567 = BS_XOR(s_566, s_276);
      dvbcsa_bs_word_t s_485 = BS_XOR(s_484, s_292);
      dvbcsa_bs_word_t s_486 = BS_XOR(s_485, s_310);
      dvbcsa_bs_word_t s_487 = BS_XOR(s_486, s_324);
      dvbcsa_bs_word_t s_488 = BS_XOR(s_487, s_331);
      dvbcsa_bs_word_t s_489 = BS_XOR(s_488, s_332);
      dvbcsa_bs_word_t s_336 = BS_XOR(s_292, s_296);
      dvbcsa_bs_word_t s_568 = BS_XOR(s_567, s_286);
      dvbcsa_bs_word_t s_569 = BS_XOR(s_568, s_297);
      dvbcsa_bs_word_t s_570 = BS_XOR(s_569, s_299);
      dvbcsa_bs_word_t s_571 = BS_XOR(s_570, s_317);
      dvbcsa_bs_word_t s_572 = BS_XOR(s_571, s_319);
      dvbcsa_bs_word_t s_124 = BS_AND(in[6], s_14);
      dvbcsa_bs_word_t s_321 = BS_XOR(s_124, s_133);
      dvbcsa_bs_word_t s_342 = BS_XOR(s_321, s_336);
      dvbcsa_bs_word_t s_386 = BS_XOR(s_342, s_369);
      dvbcsa_bs_word_t s_180 = BS_AND(in[7], s_14);
      dvbcsa_bs_word_t s_374 = BS_XOR(s_180, s_327);
      dvbcsa_bs_word_t s_665 = BS_XOR(s_664, s_374);
      dvbcsa_bs_word_t s_666 = BS_XOR(s_665, s_378);
      dvbcsa_bs_word_t s_667 = BS_XOR(s_666, s_421);
      dvbcsa_bs_word_t s_434 = BS_XOR(s_366, s_374);
      dvbcsa_bs_word_t s_51 = BS_AND(s_13, s_14);
      dvbcsa_bs_word_t s_256 = BS_XOR(s_13, s_14);
      dvbcsa_bs_word_t s_263 = BS_XOR(s_40, s_51);
      dvbcsa_bs_word_t s_267 = BS_XOR(s_50, s_256);
      dvbcsa_bs_word_t s_291 = BS_XOR(s_82, s_263);
      dvbcsa_bs_word_t s_535 = BS_XOR(s_534, s_263);
      dvbcsa_bs_word_t s_536 = BS_XOR(s_535, s_269);
      dvbcsa_bs_word_t s_537 = BS_XOR(s_536, s_272);
      dvbcsa_bs_word_t s_538 = BS_XOR(s_537, s_293);
      dvbcsa_bs_word_t s_539 = BS_XOR(s_538, s_326);
      dvbcsa_bs_word_t s_540 = BS_XOR(s_539, s_349);
      dvbcsa_bs_word_t s_541 = BS_XOR(s_540, s_356);
      dvbcsa_bs_word_t s_542 = BS_XOR(s_541, s_364);
      dvbcsa_bs_word_t s_543 = BS_XOR(s_542, s_385);
      dvbcsa_bs_word_t s_295 = BS_XOR(s_89, s_267);
      dvbcsa_bs_word_t s_593 = BS_XOR(s_592, s_267);
      dvbcsa_bs_word_t s_594 = BS_XOR(s_593, s_273);
      dvbcsa_bs_word_t s_595 = BS_XOR(s_594, s_283);
      dvbcsa_bs_word_t s_596 = BS_XOR(s_595, s_287);
      dvbcsa_bs_word_t s_597 = BS_XOR(s_596, s_306);
      dvbcsa_bs_word_t s_598 = BS_XOR(s_597, s_322);
      dvbcsa_bs_word_t s_599 = BS_XOR(s_598, s_323);
      dvbcsa_bs_word_t s_600 = BS_XOR(s_599, s_327);
      dvbcsa_bs_word_t s_335 = BS_XOR(s_286, s_291);
      dvbcsa_bs_word_t s_341 = BS_XOR(s_318, s_335);
      dvbcsa_bs_word_t s_506 = BS_XOR(s_505, s_291);
      dvbcsa_bs_word_t s_507 = BS_XOR(s_506, s_300);
      dvbcsa_bs_word_t s_508 = BS_XOR(s_507, s_303);
      dvbcsa_bs_word_t s_509 = BS_XOR(s_508, s_304);
      dvbcsa_bs_word_t s_510 = BS_XOR(s_509, s_329);
      dvbcsa_bs_word_t s_511 = BS_XOR(s_510, s_338);
      dvbcsa_bs_word_t s_337 = BS_XOR(s_295, s_314);
      dvbcsa_bs_word_t s_624 = BS_XOR(s_623, s_295);
      dvbcsa_bs_word_t s_625 = BS_XOR(s_624, s_296);
      dvbcsa_bs_word_t s_626 = BS_XOR(s_625, s_305);
      dvbcsa_bs_word_t s_627 = BS_XOR(s_626, s_307);
      dvbcsa_bs_word_t s_628 = BS_XOR(s_627, s_311);
      dvbcsa_bs_word_t s_629 = BS_XOR(s_628, s_347);
      dvbcsa_bs_word_t s_630 = BS_XOR(s_629, s_353);
      dvbcsa_bs_word_t s_631 = BS_XOR(s_630, s_358);
      dvbcsa_bs_word_t s_632 = BS_XOR(s_631, s_362);
      dvbcsa_bs_word_t s_633 = BS_XOR(s_632, s_377);
      dvbcsa_bs_word_t s_490 = BS_XOR(s_489, s_341);
      dvbcsa_bs_word_t s_491 = BS_XOR(s_490, s_343);
      dvbcsa_bs_word_t s_492 = BS_XOR(s_491, s_370);
      dvbcsa_bs_word_t s_493 = BS_XOR(s_492, s_375);
      dvbcsa_bs_word_t s_494 = BS_XOR(s_493, s_380);
      dvbcsa_bs_word_t s_383 = BS_XOR(s_334, s_341);
      dvbcsa_bs_word_t s_389 = BS_XOR(s_376, s_383);
      dvbcsa_bs_word_t s_601 = BS_XOR(s_600, s_334);
      dvbcsa_bs_word_t s_602 = BS_XOR(s_601, s_339);
      dvbcsa_bs_word_t s_603 = BS_XOR(s_602, s_342);
      dvbcsa_bs_word_t s_604 = BS_XOR(s_603, s_350);
      dvbcsa_bs_word_t s_605 = BS_XOR(s_604, s_360);
      dvbcsa_bs_word_t s_606 = BS_XOR(s_605, s_379);
      dvbcsa_bs_word_t s_607 = BS_XOR(s_606, s_381);
      dvbcsa_bs_word_t s_608 = BS_XOR(s_607, s_388);
      dvbcsa_bs_word_t s_609 = BS_XOR(s_608, s_401);
      dvbcsa_bs_word_t s_610 = BS_XOR(s_609, s_404);
      dvbcsa_bs_word_t s_611 = BS_XOR(s_610, s_406);
      dvbcsa_bs_word_t s_612 = BS_XOR(s_611, s_422);
      dvbcsa_bs_word_t s_495 = BS_XOR(s_494, s_434);
      dvbcsa_bs_word_t s_474 = BS_XOR(s_430, s_434);
      dvbcsa_bs_word_t s_613 = BS_XOR(s_612, s_430);
      dvbcsa_bs_word_t s_475 = BS_XOR(s_474, s_435);
      dvbcsa_bs_word_t s_496 = BS_XOR(s_495, s_449);
      dvbcsa_bs_word_t s_497 = BS_XOR(s_496, s_450);
      dvbcsa_bs_word_t s_498 = BS_XOR(s_497, s_453);
      dvbcsa_bs_word_t s_499 = BS_XOR(s_498, s_454);
      out[1] = BS_XOR(s_499, s_455);
      dvbcsa_bs_word_t s_512 = BS_XOR(s_511, s_340);
      dvbcsa_bs_word_t s_513 = BS_XOR(s_512, s_351);
      dvbcsa_bs_word_t s_514 = BS_XOR(s_513, s_355);
      dvbcsa_bs_word_t s_515 = BS_XOR(s_514, s_372);
      dvbcsa_bs_word_t s_516 = BS_XOR(s_515, s_373);
      dvbcsa_bs_word_t s_517 = BS_XOR(s_516, s_387);
      dvbcsa_bs_word_t s_518 = BS_XOR(s_517, s_398);
      dvbcsa_bs_word_t s_519 = BS_XOR(s_518, s_403);
      dvbcsa_bs_word_t s_520 = BS_XOR(s_519, s_435);
      dvbcsa_bs_word_t s_521 = BS_XOR(s_520, s_450);
      dvbcsa_bs_word_t s_384 = BS_XOR(s_337, s_340);
      dvbcsa_bs_word_t s_390 = BS_XOR(s_384, s_386);
      dvbcsa_bs_word_t s_573 = BS_XOR(s_572, s_337);
      dvbcsa_bs_word_t s_574 = BS_XOR(s_573, s_344);
      dvbcsa_bs_word_t s_575 = BS_XOR(s_574, s_348);
      dvbcsa_bs_word_t s_576 = BS_XOR(s_575, s_365);
      dvbcsa_bs_word_t s_577 = BS_XOR(s_576, s_366);
      dvbcsa_bs_word_t s_578 = BS_XOR(s_577, s_391);
      dvbcsa_bs_word_t s_579 = BS_XOR(s_578, s_413);
      dvbcsa_bs_word_t s_580 = BS_XOR(s_579, s_418);
      dvbcsa_bs_word_t s_522 = BS_XOR(s_521, s_457);
      dvbcsa_bs_word_t s_523 = BS_XOR(s_522, s_458);
      dvbcsa_bs_word_t s_524 = BS_XOR(s_523, s_459);
      dvbcsa_bs_word_t s_525 = BS_XOR(s_524, s_460);
      dvbcsa_bs_word_t s_614 = BS_XOR(s_613, s_460);
      out[2] = BS_XOR(s_525, s_461);
      dvbcsa_bs_word_t s_544 = BS_XOR(s_543, s_390);
      dvbcsa_bs_word_t s_545 = BS_XOR(s_544, s_392);
      dvbcsa_bs_word_t s_546 = BS_XOR(s_545, s_395);
      dvbcsa_bs_word_t s_547 = BS_XOR(s_546, s_402);
      dvbcsa_bs_word_t s_548 = BS_XOR(s_547, s_419);
      dvbcsa_bs_word_t s_439 = BS_XOR(s_389, s_390);
      dvbcsa_bs_word_t s_441 = BS_XOR(s_428, s_439);
      dvbcsa_bs_word_t s_634 = BS_XOR(s_633, s_389);
      dvbcsa_bs_word_t s_635 = BS_XOR(s_634, s_411);
      dvbcsa_bs_word_t s_636 = BS_XOR(s_635, s_415);
      dvbcsa_bs_word_t s_637 = BS_XOR(s_636, s_417);
      dvbcsa_bs_word_t s_638 = BS_XOR(s_637, s_424);
      dvbcsa_bs_word_t s_639 = BS_XOR(s_638, s_426);
      dvbcsa_bs_word_t s_476 = BS_XOR(s_475, s_441);
      dvbcsa_bs_word_t s_668 = BS_XOR(s_667, s_441);
      dvbcsa_bs_word_t s_669 = BS_XOR(s_668, s_454);
      dvbcsa_bs_word_t s_670 = BS_XOR(s_669, s_461);
      dvbcsa_bs_word_t s_477 = BS_XOR(s_476, s_443);
      dvbcsa_bs_word_t s_549 = BS_XOR(s_548, s_443);
      dvbcsa_bs_word_t s_550 = BS_XOR(s_549, s_453);
      dvbcsa_bs_word_t s_551 = BS_XOR(s_550, s_458);
      dvbcsa_bs_word_t s_478 = BS_XOR(s_477, s_444);
      dvbcsa_bs_word_t s_581 = BS_XOR(s_580, s_444);
      dvbcsa_bs_word_t s_582 = BS_XOR(s_581, s_449);
      dvbcsa_bs_word_t s_583 = BS_XOR(s_582, s_457);
      out[0] = BS_XOR(s_478, s_445);
      dvbcsa_bs_word_t s_640 = BS_XOR(s_639, s_445);
      dvbcsa_bs_word_t s_641 = BS_XOR(s_640, s_455);
      dvbcsa_bs_word_t s_642 = BS_XOR(s_641, s_459);
      dvbcsa_bs_word_t s_552 = BS_XOR(s_551, s_463);
      dvbcsa_bs_word_t s_671 = BS_XOR(s_670, s_463);
      dvbcsa_bs_word_t s_553 = BS_XOR(s_552, s_465);
      dvbcsa_bs_word_t s_615 = BS_XOR(s_614, s_465);
      out[3] = BS_XOR(s_553, s_466);
      out[6] = BS_XOR(s_642, s_466);
      dvbcsa_bs_word_t s_584 = BS_XOR(s_583, s_471);
      dvbcsa_bs_word_t s_672 = BS_XOR(s_671, s_471);
      out[4] = BS_XOR(s_584, s_472);
      dvbcsa_bs_word_t s_616 = BS_XOR(s_615, s_472);
      out[5] = BS_XOR(s_616, s_473);
      out[7] = BS_XOR(s_672, s_473);
#else
#error undefined BOOLMODE
#endif
/* performance times in seconds for 56*512k*blocksbox calls in SSE2 config
mode  MSVC13   gcc
0     8,313    7,544
1     7,907    7,140
10    7,829    7,871
11    8,438    8,446

table 5M7      5M3
bool  5M7      5M4
*/
}


/* sbox init not needed in all bitsliced mode */
void aycw_init_block(void) {}

/**
   out[i] = in1[i] ^ in2[i]  for i 0...7
*/
AYCW_INLINE void aycw_block_xor8(dvbcsa_bs_word_t *out, dvbcsa_bs_word_t *in1, dvbcsa_bs_word_t *in2)
{
   out[0] = BS_XOR(in1[0], in2[0]);
   out[1] = BS_XOR(in1[1], in2[1]);
   out[2] = BS_XOR(in1[2], in2[2]);
   out[3] = BS_XOR(in1[3], in2[3]);
   out[4] = BS_XOR(in1[4], in2[4]);
   out[5] = BS_XOR(in1[5], in2[5]);
   out[6] = BS_XOR(in1[6], in2[6]);
   out[7] = BS_XOR(in1[7], in2[7]);
}

#ifndef USEBLOCKVIRTUALSHIFT
#error all bit slice without virtual shift not implemented!
#endif

/**
   Nearly the same as dvbcsa_bs_block_decrypt_register. kkmulti is now 8 times in size.
   @parameter keys[in]  bit sliced key array [56][8][BS_BATCH_BYTES]
   @parameter r         ts input data ib0 + some free space left in front for virtual shift
   https://upload.wikimedia.org/wikipedia/commons/e/e4/Dvbcsa_Block_decrypt_shift.svg
*/
void aycw_block_decrypt(const dvbcsa_bs_word_t* keys, dvbcsa_bs_word_t* r)
{
   int	i,j;

   r += 8 * 56;

   // loop over kk[55]..kk[0]
   for (i = 55; i >= 0; i--)
   {
      // OPTIMIZEME: can this function use less temp batch variables?
      dvbcsa_bs_word_t r6xK[8];       // copy of r6 (before shift) after xoring with keys
      dvbcsa_bs_word_t r7xS[8];       // sbox output xor r7 (before shift), aka 'L'
      dvbcsa_bs_word_t sbox_out[8];   // sbox output
      dvbcsa_bs_word_t perm_temp_0;

      r -= 8;   /* virtual shift of registers */

      aycw_block_xor8(r6xK, &r[8 * 7], (dvbcsa_bs_word_t*)&keys[i * 8]);   // cast to suppress 'const' warning
      aycw_block_sbox(sbox_out, r6xK);
      aycw_block_xor8(r7xS, sbox_out, &r[8 * 8]);

#ifdef BLOCKDEBUG
      {
         // debug dump slice 0 regs before 1st shift
         uint8 dump[9]r6xK_,sout,r7xS_;
         aycw_extractbsdata(r, 0, 64+8, dump);
         aycw_extractbsdata(&r6xK, 0, 8, &r6xK_);
         aycw_extractbsdata(&sbox_out, 0, 8, &sout);
         aycw_extractbsdata(&r7xS, 0, 8, &r7xS_);
         printf("%d: %02x %02x %02x %02x %02x %02x %02x %02x r6xK %02x sout %02x\n", i, dump[1], dump[2], dump[3], dump[4], dump[5], dump[6], dump[7], dump[8], r6xK_, sout);
     }
#endif

      // bit permutation
      perm_temp_0 = sbox_out[0];
      sbox_out[0] = sbox_out[6];
      sbox_out[6] = sbox_out[5];
      sbox_out[5] = sbox_out[2];
      sbox_out[2] = sbox_out[4];
      sbox_out[4] = sbox_out[3];
      sbox_out[3] = sbox_out[7];
      sbox_out[7] = sbox_out[1];
      sbox_out[1] = perm_temp_0;

      // r1, r5, r7 remain at shifted value
      for (j = 0; j < 8; j++) r[8 * 0 + j] = r7xS[j];
      aycw_block_xor8(&r[8 * 2], &r[8 * 2], r7xS);
      aycw_block_xor8(&r[8 * 3], &r[8 * 3], r7xS);
      aycw_block_xor8(&r[8 * 4], &r[8 * 4], r7xS);
      aycw_block_xor8(&r[8 * 6], &r[8 * 6], sbox_out);
   }
}

#if 0
/* xor 1st decrypted (stream+block) block with 2nd decrypted (stream only) block */
void aycw_block_xor(dvbcsa_bs_word_t *r, dvbcsa_bs_word_t *bs_data)
{
   int i;

   for (i = 0; i < 64; i++)      /* OPTIMIZEME: only first three bytes needed for PES check */
   {
      BS_XOREQ(r[i], bs_data[i]); /* result in r */
   }
}
#endif

int aycw_checkPESheader(dvbcsa_bs_word_t *data, dvbcsa_bs_word_t *candidates)
{
   int i, ret;
   dvbcsa_bs_word_t c;

   // check also for 4th byte Audio streams (0xC0-0xDF), Video streams (0xE0-0xEF) ?
   // 0x00 | 0x00 | 0x01^0x01 == 0x00

   c = data[0];
   for (i = 1; i < 16; i++)
   {
      c = BS_OR(data[i], c);
   }

   // OPTIMIZEME: return if 1st two bytes were not 00 00

   c = BS_OR(BS_NOT(data[16]), c);

   for (i = 17; i < 24; i++)
   {
      c = BS_OR(data[i], c);
   }
   // bit in c batch is zero if the slice data is a hit

   // ret is not number of hits, but slice position MOD 32
#if PARALLEL_MODE == PARALLEL_32_INT
   ret  = BS_EXTLS32(c);
#elif PARALLEL_MODE == PARALLEL_128_SSE2 || PARALLEL_MODE == PARALLEL_128_NEON
	 ret  = BS_EXTRACT32(c,0);
	 ret &= BS_EXTRACT32(c,1);
	 ret &= BS_EXTRACT32(c,2);
	 ret &= BS_EXTRACT32(c,3);
#elif PARALLEL_MODE == PARALLEL_256_AVX2
	 ret  = BS_EXTRACT32(c,0);
	 ret &= BS_EXTRACT32(c,1);
	 ret &= BS_EXTRACT32(c,2);
	 ret &= BS_EXTRACT32(c,3);
	 ret &= BS_EXTRACT32(c,4);
	 ret &= BS_EXTRACT32(c,5);
	 ret &= BS_EXTRACT32(c,6);
	 ret &= BS_EXTRACT32(c,7);
#else
#error wrong parallel mode
#endif

   *candidates = BS_NOT(c);
   return ~ret;
}

#endif //#ifdef USEALLBITSLICE

