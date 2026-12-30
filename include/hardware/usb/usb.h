#ifndef HARDWARE_USB_H
#define HARDWARE_USB_H

#include <ch552e/interrupt.h>
#include <stdbool.h>
#include <stdint.h>

#include "descriptor.h"
#include "hooks.h"
#include "usb_setup_fifo.h"

ISR(INT_NO_USB);

/**
 * @brief USBモジュールの初期化
 */
void usb_init(void);

#define USB_EP1_MAX_PACKET_SIZE 16
#define USB_EP2_MAX_PACKET_SIZE 64

/**
 * EP1 INへ通知パケットを登録する（最大16バイト）。
 * メインループ専用の非ブロッキングAPI。登録済みデータが未送信、
 * 未構成、または引数不正の場合はfalseを返す。trueは送信完了ではない。
 * length=0でZLPを登録できる。呼び出し後はdataを再利用できる。
 */
bool usb_ep1_try_write(const uint8_t* data, uint8_t length);

/** EP2 INへデータパケットを登録する（最大64バイト）。その他はEP1と同様。 */
bool usb_ep2_try_write(const uint8_t* data, uint8_t length);

/**
 * EP2 OUTから最大capacityバイトを読み取る。メインループ専用、非ブロッキング。
 * 受信パケットは分割して読み取れる。全データの消費まで次のOUTはNAKする。
 * trueの場合のみ*lengthに読み取った長さを設定する（ZLPは0）。
 * capacity=0ではZLPのみ読み取れる。未構成、データなし、引数不正はfalse。
 */
bool usb_ep2_try_read(uint8_t* data, uint8_t capacity, uint8_t* length);

#endif /* HARDWARE_USB_H */
