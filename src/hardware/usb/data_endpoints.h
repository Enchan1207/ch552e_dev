#ifndef HARDWARE_USB_DATA_ENDPOINTS_H
#define HARDWARE_USB_DATA_ENDPOINTS_H

#include <stdint.h>

/** EP1/EP2のDMAアドレスと初期状態を設定する。 */
void usb_data_endpoints_init(void);

/** Configuration確定時・バスリセット時に転送状態を初期化する。 */
void usb_data_endpoints_set_configuration(uint8_t configuration);

/** EP1/EP2の転送完了を処理する。statusはUSB_INT_STのスナップショット。 */
void usb_data_endpoints_handle_transfer(uint8_t status);

#endif
