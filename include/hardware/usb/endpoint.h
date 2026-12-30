#ifndef HARDWARE_USB_ENDPOINT_H
#define HARDWARE_USB_ENDPOINT_H

#include <sdcc/identifier.h>
#include <stdbool.h>
#include <stdint.h>

/** 受信パケットなし。0はZLPを表す。 */
#define USB_RX_EMPTY 0xFF

/** OUT方向の転送コンテキスト。使用するEPにだけ確保する。 */
typedef struct {
    volatile uint8_t length;
} usb_endpoint_rx_ctx_t;

/** 各方向の静的な転送構成 (__code)。 */
typedef struct {
    uint8_t max_packet_size;
    usb_endpoint_rx_ctx_t __idata* rx;
} usb_endpoint_config_t;

typedef const __code usb_endpoint_config_t* usb_endpoint_config_ptr;

/**
 * @brief INエンドポイントのDMAバッファへ書き込めるか確認する
 * @note メインループから呼び出してください。USB割り込みを禁止した状態で確認し、
 *  バッファへの書き込みとusb_endpoint_tx_commit()まで禁止を維持してください。
 *
 * @param ep エンドポイント番号 (1-4)
 * @retval true DMAバッファへ書き込み可能
 * @retval false IN転送が無効、送信待ち、またはバスリセット待ち
 */
bool usb_endpoint_tx_ready(uint8_t ep);

/**
 * @brief DMAバッファに格納したINパケットを送信予約する
 * @note USB割り込みを禁止した状態で呼び出してください。送信予約後は次に
 *  usb_endpoint_tx_ready()がtrueになるまでDMAバッファを書き換えないでください。
 *
 * @param ep エンドポイント番号 (1-4)
 * @param length データ長 (0の場合はZLPを送信)
 * @retval true パケットの送信予約が完了した
 * @retval false IN転送が無効、送信待ち、バスリセット待ち、または長さが不正
 */
bool usb_endpoint_tx_commit(uint8_t ep, uint8_t __idata length);

/**
 * @brief 受信したOUTパケットの長さを取得する
 * @note メインループから呼び出してください。USB割り込みを禁止した状態で取得し、
 *  DMAバッファの読み出しとusb_endpoint_rx_release()まで禁止を維持してください。
 *
 * @param ep エンドポイント番号 (1-4)
 * @return uint8_t 受信したパケットの長さ (0はZLP)。
 *  OUT転送が無効、未受信、またはバスリセット待ちの場合はUSB_RX_EMPTY。
 */
uint8_t usb_endpoint_rx_length(uint8_t ep);

/**
 * @brief OUTパケットの消費完了を通知し、次の受信を許可する
 * @note USB割り込みを禁止した状態で呼び出してください。
 *  未受信、OUT転送無効、またはバスリセット待ちの場合は何もしません。
 *
 * @param ep エンドポイント番号 (1-4)
 */
void usb_endpoint_rx_release(uint8_t ep);

#endif
