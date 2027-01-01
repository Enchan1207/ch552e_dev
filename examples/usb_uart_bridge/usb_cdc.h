#ifndef USB_CDC_H
#define USB_CDC_H

#include <stdint.h>

#define CDC_CONFIGURATION_VALUE 1
#define CDC_CONTROL_INTERFACE 0
#define CDC_DATA_INTERFACE 1
#define CDC_NOTIFICATION_ENDPOINT 1
#define CDC_DATA_ENDPOINT 2

/** mainループから呼ぶ。保留中のSERIAL_STATEをEP1の空きに応じて送信する。 */
void usb_cdc_poll(void);

/**
 * mainループから呼ぶ。EP2とUART1を9600・8N1固定で双方向中継する。
 * DTR/RTSには依存しない。USB割り込みの有効状態は保存・復元する。
 */
void usb_cdc_bridge_poll(void);

/** mainループから、確定済みのDTR/RTSを取得する。UARTへはまだ適用しない。 */
uint8_t usb_cdc_get_control_line_state(void);

/**
 * mainループから通知状態を更新する。DCD/DSRはレベルとして保持する。
 * BREAK/RING/エラーはイベントとしてラッチし、次の通知の送信予約時に消費する。
 * 送信中のDMA領域は書き換えず、以後の更新を次の通知へまとめる。
 * 未構成・バスリセット待ちでは無視する。USB割り込みの有効状態は保存・復元する。
 */
void usb_cdc_set_serial_state(uint8_t state);

#endif
