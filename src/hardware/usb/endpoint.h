#ifndef HARDWARE_USB_ENDPOINT_INTERNAL_H
#define HARDWARE_USB_ENDPOINT_INTERNAL_H

#include <stdint.h>

/**
 * @brief EP1-4を無効化し、転送状態を初期化する
 */
void usb_endpoints_reset(void);

/**
 * @brief ユーザプログラムが定義したエンドポイントを構成する
 * @note usb_endpoints_reset()で初期化してから呼び出す。
 */
void usb_endpoints_configure(void);

/**
 * @brief EP1-4の転送完了を処理する
 * @note USB ISRから呼び出す。
 *
 * @param status USB_INT_STレジスタの読み取り値
 */
void usb_endpoint_handle_transfer(uint8_t status);

#endif
