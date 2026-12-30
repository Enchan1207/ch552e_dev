#ifndef HARDWARE_USB_ENDPOINT_H
#define HARDWARE_USB_ENDPOINT_H

#include <stdbool.h>
#include <stdint.h>

#include <sdcc/identifier.h>

/** 受信パケットなし。0はZLPを表す。 */
#define USB_RX_EMPTY 0xFF

/** OUT方向の転送コンテキスト。使用するEPにだけ確保する。 */
typedef struct {
    volatile uint8_t length;
    volatile uint8_t offset;
} usb_endpoint_rx_ctx_t;

/** 各方向の静的な転送構成 (__code)。 */
typedef struct {
    uint8_t __xdata* buffer;
    uint8_t max_packet_size;
    usb_endpoint_rx_ctx_t __idata* rx;
} usb_endpoint_config_t;

typedef const __code usb_endpoint_config_t* usb_endpoint_config_ptr;

/**
 * @brief INパケットを登録する
 * @note メインループから呼び出してください。登録完了はホストへの送信完了を意味しません。
 *
 * @param ep エンドポイント番号 (1-4)
 * @param data 送信データ (xRAM)。lengthが0の場合はNULLでも可。
 * @param length データ長 (0の場合はZLPを登録)
 * @retval true パケットの登録が完了した
 * @retval false IN転送が無効、送信待ち、バスリセット待ち、または引数が不正
 */
bool usb_endpoint_write(uint8_t ep, const uint8_t __xdata* data, uint8_t length) __reentrant;

/**
 * @brief OUTパケットからデータを読み出す
 * @note
 *  メインループから呼び出してください。
 *  パケットをすべて読み出すまで、次のOUT転送にはNAKを応答します。
 *
 * @param ep エンドポイント番号 (1-4)
 * @param data 格納先 (xRAM)。capacityが0の場合はNULLでも可。
 * @param capacity 格納先の容量 (バイト)。0の場合はZLPのみ読み出せる。
 * @return uint8_t 読み出したバイト数 (0はZLP)。
 *  OUT転送が無効、未受信、バスリセット待ち、または引数が不正な場合はUSB_RX_EMPTY。
 */
uint8_t usb_endpoint_read(uint8_t ep, uint8_t __xdata* data, uint8_t capacity) __reentrant;

#endif
