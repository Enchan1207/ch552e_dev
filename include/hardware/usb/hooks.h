#ifndef HARDWARE_USB_HOOKS_H
#define HARDWARE_USB_HOOKS_H

#include <sdcc/identifier.h>
#include <stdbool.h>

#include "control.h"
#include "descriptor.h"
#include "endpoint.h"

/** デバイスディスクリプタへのポインタ */
typedef const __code usb_device_descriptor_t* usb_device_descriptor_ptr;

/** コンフィギュレーションディスクリプタへのポインタ */
typedef const __code usb_configuration_descriptor_t* usb_configuration_descriptor_ptr;

/** Configuration 内の任意のディスクリプタへのポインタ */
typedef const __code uint8_t* usb_descriptor_ptr;

/**
 * @brief 8バイトのSETUPを受信した際の観測フック
 * @note
 *  ユーザプログラムで実装してください。観測しない場合は空の関数にします。
 *  標準・クラス・ベンダー・未対応要求を含め、要求の検証・処理前にUSB ISR内で呼びます。
 *  長さが8バイトでないSETUPでは呼びません。要求の受理・拒否には関与しません。
 *  packetは呼び出し中のみ有効です。保持する場合はアプリ側の領域へコピーしてください。
 *  待機、packetやEPレジスタの変更、USB APIへの再入は行わないでください。
 */
extern void usb_setup_observed(const usb_setup_packet_t __idata* packet);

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
 * @brief エンドポイントを構成するフック
 * @note
 *  この関数はユーザプログラムで実装する必要があります。Configuration確定時にUSB ISR内で呼び出されます。
 *  EP1-4のモード (IN/OUTの有効化) とDMAアドレスを設定してください。
 *  呼び出し前にすべてのデータエンドポイントは無効化されています。
 *  Bulk/Interruptのシングルバッファのみ対応しており、CTRL/T_LENはライブラリが管理します。
 *  EP4のDMAバッファはEP0のDMA領域の直後に確保してください。
 *  構成情報に不足・不正があるエンドポイントはIN/OUTとも無効化されます。
 */
extern void usb_configure_endpoints(void);

/**
 * @brief エンドポイントアドレスに対応する構成情報を返すフック
 * @note
 *  この関数はユーザプログラムで実装する必要があります。
 *  構成情報は静的に定義し、呼び出し時に状態を変更しないでください。
 *  OUTのみrxを指定してください。DMAバッファはユーザプログラムで定義し、
 *  usb_configure_endpoints()で設定したアドレスに配置してください。
 *
 * @param address エンドポイントアドレス (ビット7: IN/OUT、下位ビット: EP番号1-4)
 * @return usb_endpoint_config_ptr 構成情報へのポインタ。未使用の場合はNULL。
 */
extern usb_endpoint_config_ptr usb_get_endpoint_config(uint8_t address);

/**
 * @brief Configuration確定・解除・バスリセット時の状態通知フック
 * @note
 *  ユーザプログラムで実装してください。初期化時とバスリセット時は0、
 *  SET_CONFIGURATIONのStatus完了後は確定した値を渡します。
 *  同じConfigurationを設定し直した場合も呼びます。EP1-4の再構成・無効化後に
 *  呼ばれるため、アプリ側のクラス状態と送信予約をここで初期化してください。
 *  バスリセットでは進行中のEP0要求の中断通知を先に行います。
 *  初期化時を除きUSB ISR内で呼ばれます。待機やUSB APIへの再入は行わないでください。
 */
extern void usb_configuration_changed(uint8_t configuration);

/**
 * @brief クラス・ベンダー要求のSETUPを処理するフック
 * @note
 *  ユーザプログラムで実装してください。未対応の要求はUSB_CONTROL_STALLを返します。
 *  標準要求・予約タイプは渡されません。対象Interface、Configuration等の検証は
 *  このフックの責務です。要求番号やデータ形式をUSB共通層は解釈しません。
 *
 *  USB_CONTROL_STATUS: wLength=0の要求を受理し、Status INを返します。
 *  USB_CONTROL_IN: D2HかつwLength>0の要求に対し、bufferへ応答を格納し、
 *  *lengthに0〜64バイトの長さを設定してください。実送信長はwLengthで切り詰めます。
 *  USB_CONTROL_OUT: H2Dの要求に対し、*lengthに受信する長さを設定してください。
 *  1〜64バイトかつwLengthと一致する必要があります。受信後にusb_control_out()を呼びます。
 *  応答方法・長さが不正な場合もSTALLし、usb_control_complete(false)を呼びます。
 *
 *  packetとbufferはこの呼び出し中のみ有効です。bufferはEP0の共用DMA領域であり、
 *  最大64バイトまで書き込めます。次のSETUPで上書きされるため、保留する要求や候補値は
 *  アプリ側で保持してください。設定の確定はusb_control_complete(true)で行ってください。
 *  フックはUSB ISR内（初期化時の中断通知を除く）で同期的に呼ばれます。
 *  待機やEP0レジスタ操作、USB APIの再入は行わないでください。
 */
extern usb_control_response_t usb_control_setup(
    const usb_setup_packet_t __idata* packet,
    uint8_t __xdata* buffer,
    uint8_t __idata* length);

/**
 * @brief 要求した長さのOUTデータを受信した際の検証フック
 * @note
 *  bufferはこの呼び出し中のみ有効です。Status完了まで保持する候補値はコピーしてください。
 *  trueでStatus INを返し、falseでSTALLします。ここでは設定を確定しないでください。
 */
extern bool usb_control_out(const uint8_t __xdata* buffer, uint8_t length);

/**
 * @brief 受理したクラス・ベンダー要求の完了・中断フック
 * @note
 *  SETUPフックがSTALL以外を返した要求ごとに一度呼ばれます。
 *  success=trueはStatus完了、falseは新しいSETUP・バスリセット・不正転送による中断です。
 *  trueで候補値を確定し、falseで破棄してください。中断時のEP0 DMA内容は保証しません。
 *  標準要求と、SETUPフックがSTALLを返した要求については呼ばれません。
 */
extern void usb_control_complete(bool success);

#endif /* HARDWARE_USB_HOOKS_H */
