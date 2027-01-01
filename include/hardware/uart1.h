#ifndef HARDWARE_UART1_H
#define HARDWARE_UART1_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ch552e/interrupt.h"

#ifndef UART1_RX_BUFSIZE
/** UART1受信バッファサイズ */
#define UART1_RX_BUFSIZE 128
#endif

#if (UART1_RX_BUFSIZE & (UART1_RX_BUFSIZE - 1)) != 0
#error "UART1_RX_BUFSIZE must be a power of 2"
#endif

#if (UART1_RX_BUFSIZE < 2) || (UART1_RX_BUFSIZE > 255)
#error "UART1_RX_BUFSIZE must be at least 2 and less than 255"
#endif

#ifndef UART1_TX_BUFSIZE
/** UART1送信バッファサイズ */
#define UART1_TX_BUFSIZE 128
#endif

#if (UART1_TX_BUFSIZE & (UART1_TX_BUFSIZE - 1)) != 0
#error "UART1_TX_BUFSIZE must be a power of 2"
#endif

#if (UART1_TX_BUFSIZE < 2) || (UART1_TX_BUFSIZE > 255)
#error "UART1_TX_BUFSIZE must be at least 2 and less than 255"
#endif

#ifndef UART1_BAUD_RATE
/** UART1ボーレート */
#define UART1_BAUD_RATE 9600
#endif

ISR(INT_NO_UART1);

/** UART1を初期化する。UART1_BAUD_RATE等はドライバのコンパイル時に指定する。 */
void uart_begin(void);

/**
 * mainから呼ぶ非ブロッキングAPI。TXキューへコピーできたバイト数を返す。
 * 戻り値がlength未満なら残りは呼び出し側で保持し、次の機会に再試行する。
 * dataは戻った後に再利用できる。ISRからは呼ばない。
 * TX開始に必要な短い区間だけIE_UART1を保存・禁止・復元する。
 */
uint8_t uart_write(const uint8_t __xdata* data, uint8_t length);

/** mainから呼ぶ。RXキューから最大capacityバイトを取り出し、実際のバイト数を返す。 */
uint8_t uart_read(uint8_t __xdata* data, uint8_t capacity);

/** ソフトウェアRXキューの溢れを取得・クリアする。IE_UART1は保存・復元する。 */
bool uart_take_rx_overrun(void);

/**
 * RX/TXの保留データとoverrunを破棄する。IE_UART1は保存・復元する。
 * USBの再構成フックからも呼べるが、uart_read/writeと同時には呼ばないこと。
 * 既にSBUF1へ渡した1バイトの送信は中断しない。
 */
void uart_discard(void);

#endif /* HARDWARE_UART1_H */
