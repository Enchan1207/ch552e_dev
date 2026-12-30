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
 * @brief INパケットを登録する。未構成・送信待ち・引数不正ならfalse。
 * @note メインループ専用。epは1〜4。dataはxRAM、length=0はZLP。
 *       trueは登録完了であり、ホストへの送信完了ではない。
 */
bool usb_endpoint_try_write(uint8_t ep, const uint8_t __xdata* data, uint8_t length) __reentrant;

/**
 * @brief OUTパケットから最大capacityバイトを読み出す。
 * @note メインループ専用。epは1〜4。全データ消費まで次のOUTはNAK。
 * @return 読み出したバイト数 (0はZLP)、またはUSB_RX_EMPTY。
 */
uint8_t usb_endpoint_try_read(uint8_t ep, uint8_t __xdata* data, uint8_t capacity) __reentrant;

#endif
