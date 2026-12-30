#ifndef HARDWARE_USB_ENDPOINT_INTERNAL_H
#define HARDWARE_USB_ENDPOINT_INTERNAL_H

#include <stdint.h>

/** モードと転送状態を初期化し、全データEPを無効にする。 */
void usb_endpoints_reset(void);

/** ユーザランドの構成に対応する方向を有効にする。 */
void usb_endpoints_configure(void);

/** USB ISRからEP1〜4の転送完了を処理する。 */
void usb_endpoint_handle_transfer(uint8_t status);

#endif
