#ifndef HARDWARE_USB_EP0_CONTEXT_H
#define HARDWARE_USB_EP0_CONTEXT_H

#include <ch552e/io.h>
#include <stdbool.h>
#include <stdint.h>
#include <hardware/usb/control.h>

// MARK: - macros

#define min(lhs, rhs) (lhs > rhs ? rhs : lhs)
#define max(lhs, rhs) (lhs > rhs ? lhs : rhs)

// MARK: - structs

/** Configuration Descriptor 内の列挙段階 */
#define USB_CONFIG_PHASE_HEADER 0
#define USB_CONFIG_PHASE_ENTRY 1
#define USB_CONFIG_PHASE_CHILD 2

/** EP0の状態 */
typedef enum {
    /** 初期状態 */
    USB_STATE_INIT,

    /** デバイスアドレス確定待ち */
    USB_STATE_WAIT_DEVICE_ADDRESS,

    /** コンフィギュレーション設定確認待ち */
    USB_STATE_WAIT_SET_CONFIGURATION,

    /** デバイスディスクリプタ送信中 */
    USB_STATE_SEND_DEVICE_DESCRIPTOR,

    /** コンフィギュレーションディスクリプタ送信中 */
    USB_STATE_SEND_CONFIGURATION_DESCRIPTOR,

    /** コンフィギュレーションディスクリプタの終端ZLP送信中 */
    USB_STATE_SEND_CONFIGURATION_ZLP,

    /** フックの応答データを送信中 */
    USB_STATE_SEND_CONTROL_DATA,

    /** フックの応答データの終端ZLPを送信中 */
    USB_STATE_SEND_CONTROL_ZLP,

    /** フックへ渡すOUTデータを受信待ち */
    USB_STATE_RECEIVE_CONTROL_DATA,

    /** フックの要求に対するStatus INを送信中 */
    USB_STATE_CONTROL_STATUS_IN,

    /** StatusステージでOUTを待機中 */
    USB_STATE_WAIT_STATUS_OUT,

    /** アイドル (リクエストを処理できる状態) */
    USB_STATE_IDLE,

    /** 完了通知済み。次のSETUPまでStatus INのDATA1 ZLPを再送できる。 */
    USB_STATE_CONTROL_STATUS_DONE,
} usb_ep0_state;

/** USBコンテキスト */
typedef struct {
    /** EP0の状態 */
    usb_ep0_state state;

    /** フックが受理した要求の完了・中断通知が未実行 */
    bool control_active;

    union {
        struct {
            uint8_t length;
            bool needs_zlp;
        } control;

        struct {
            /** デバイスアドレス候補 */
            uint8_t address_candidate;
        } address_pending;

        struct {
            /** コンフィギュレーション候補 */
            uint8_t configuration_candidate;
        } configuration_pending;

        /** コンフィギュレーションディスクリプタのストリーム */
        struct {
            /** 送信位置 */
            const uint8_t __code* cursor;

            /** このディスクリプタの残りバイト数 */
            uint8_t remaining;

            /** ホストが要求した残りバイト数 */
            uint16_t request_remaining;

            /** Configuration Descriptor全体の残りバイト数 */
            uint16_t total_remaining;

            /** Configuration 直下の列挙インデックス */
            uint8_t entry_index;

            /** Interface Entry に従属するディスクリプタの列挙インデックス */
            uint8_t child_index;

            /** Configuration / Entry / Child の列挙段階 */
            uint8_t phase;
        } config_stream;
    };

} usb_ep0_ctx_t;

/** SETUPパケットのポインタ */
typedef const usb_setup_packet_t __idata* usb_setup_packet_ptr;

// MARK: - globals

/** EP0のDMA転送先xRAMアドレス */
#define USB_EP0_BUFFER_ADDRESS 0x0000

/** EP0のDMAバッファ長 */
#define USB_EP0_BUFFER_SIZE USB_CONTROL_MAX_DATA_SIZE

extern __xdata __at(USB_EP0_BUFFER_ADDRESS)
/** xRAM上のEP0のバッファ */
uint8_t ep0_buffer[USB_EP0_BUFFER_SIZE];

/** EP0コンテキスト */
extern __idata usb_ep0_ctx_t usb_ep0_ctx;

// MARK: - functions

/** EP0をSTALL状態にする */
void usb_ep0_stall(void);

/** 受理したフック要求があれば一度だけ完了・中断を通知する。 */
void usb_ep0_finish_control(bool success);

/** クラス・ベンダー要求の応答方法を検証して転送を開始する。 */
bool usb_ep0_setup_control(usb_setup_packet_ptr packet);

/**
 * @brief SETUPを処理する
 *
 * @param packet
 * @return bool 処理成否
 */
bool usb_ep0_handle_setup(usb_setup_packet_ptr packet);

/**
 * @brief INを処理する
 *
 */
void usb_ep0_handle_in(void);

/**
 * @brief OUTを処理する
 *
 * @param length
 */
void usb_ep0_handle_out(uint8_t length);

/**
 * @brief ディスクリプタ返答用のデータを準備する
 * @note コンフィギュレーションディスクリプタ送信要求に対する応答に利用することを想定しています。
 *
 * @return 実際に詰めたデータの長さ
 */
uint8_t usb_ep0_prepare_descriptor(void);

#endif /* HARDWARE_USB_EP0_CONTEXT_H */
