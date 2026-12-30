#ifndef TEST_SDCC_IDENTIFIER_H
#define TEST_SDCC_IDENTIFIER_H

#include <stdint.h>

/* ホスト上ではSFRをextern変数に置き換え、必要なレジスタだけテストで定義する。 */
#define __sfr extern volatile uint8_t
#define __sfr16 extern volatile uint16_t
#define __sbit extern volatile uint8_t
#define __at(address)
#define __data
#define __idata
#define __xdata
#define __code
#define __interrupt(vector)

#endif
