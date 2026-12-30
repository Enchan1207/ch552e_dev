#ifndef HARDWARE_USB_HOOKS_H
#define HARDWARE_USB_HOOKS_H

#include <sdcc/identifier.h>

#include "descriptor.h"
#include "endpoint.h"

/** デバイスディスクリプタへのポインタ */
typedef const __code usb_device_descriptor_t* usb_device_descriptor_ptr;

/** コンフィギュレーションディスクリプタへのポインタ */
typedef const __code usb_configuration_descriptor_t* usb_configuration_descriptor_ptr;

/** Configuration 内の任意のディスクリプタへのポインタ */
typedef const __code uint8_t* usb_descriptor_ptr;

/**
 * @brief デバイスディスクリプタ取得フック
 * @note この関数はユーザプログラムで実装する必要があります。
 *
 * @return const __code* デバイスディスクリプタへのポインタ
 */
extern usb_device_descriptor_ptr usb_get_device_descriptor(void);

/**
 * @brief コンフィギュレーションディスクリプタ取得フック
 * @note この関数はユーザプログラムで実装する必要があります。
 *
 * @return const __code* コンフィギュレーションディスクリプタへのポインタ
 */
extern usb_configuration_descriptor_ptr usb_get_configuration_descriptor(void);

/**
 * @brief Configuration 直下のディスクリプタ取得フック
 * @note
 *  この関数はユーザプログラムで実装する必要があります。
 *  ディスクリプタは出力順に列挙し、存在しない場合は `NULL` を返してください。
 *  長さと種類は先頭の bLength / bDescriptorType から取得します。
 *  返すディスクリプタの bLength は 2 以上にしてください。
 *
 * @param entry_index Configuration 直下の列挙インデックス
 * @return ディスクリプタへのポインタ、または NULL
 */
extern usb_descriptor_ptr usb_get_configuration_entry(uint8_t entry_index);

/**
 * @brief Interface Entry に従属するディスクリプタ取得フック
 * @note
 *  この関数はユーザプログラムで実装する必要があります。
 *  Interface Entry ごとに出力順に列挙し、存在しない場合は `NULL` を返してください。
 *  長さと種類は先頭の bLength / bDescriptorType から取得します。
 *  返すディスクリプタの bLength は 2 以上にしてください。
 *
 * @param entry_index 親となる Interface Entry の列挙インデックス
 * @param child_index 従属ディスクリプタの列挙インデックス
 * @return ディスクリプタへのポインタ、または NULL
 */
extern usb_descriptor_ptr usb_get_configuration_entry_child(uint8_t entry_index, uint8_t child_index);

/**
 * @brief Configuration確定時にEP1〜4のDMAアドレス・方向を一括設定する。
 * @note USB ISR内で呼ばれる。モードレジスタはあらかじめ無効化されている。
 *       Bulk/Interruptのシングルバッファのみ対応。CTRL/T_LENはライブラリが管理する。
 *       EP4のバッファはEP0 DMA直後に確保すること。
 */
extern void usb_configure_endpoints(void);

/**
 * @brief エンドポイントアドレスに対応する静的な転送構成を取得する。
 * @note 未使用方向はNULL。OUTはrxを指定し、INはNULLとする。
 *       bufferは構成フックが設定するDMA領域と一致させる。
 *       ISR・メインループの双方から呼ばれるため状態を変更しないこと。
 */
extern usb_endpoint_config_ptr usb_get_endpoint_config(uint8_t address);

#endif /* HARDWARE_USB_HOOKS_H */
