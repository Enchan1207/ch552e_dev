#ifndef HARDWARE_USB_DEVICE_INTERNAL_H
#define HARDWARE_USB_DEVICE_INTERNAL_H

#include <stdint.h>

/**
 * @brief USBデバイスの状態を初期化する
 * @note デバイスアドレスとConfigurationを0に戻し、EP1-4を無効化する。
 */
void usb_device_reset(void);

/**
 * @brief デバイスアドレスを設定する
 *
 * @param address デバイスアドレス (0-127)
 */
void usb_device_set_address(uint8_t address);

/**
 * @brief Configurationを設定し、エンドポイントを再構成する
 *
 * @param configuration Configuration値 (0の場合は構成を解除)
 */
void usb_device_set_configuration(uint8_t configuration);

/**
 * @brief 現在のConfiguration値を取得する
 *
 * @return uint8_t Configuration値 (0の場合は未構成)
 */
uint8_t usb_device_get_configuration(void);

#endif
