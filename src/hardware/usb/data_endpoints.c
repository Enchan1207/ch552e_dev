#include <ch552e/io.h>
#include <hardware/usb/usb.h>
#include <stddef.h>

#include "data_endpoints.h"

// CH552の単一バッファは方向ごとに64バイトを占有する。
// EP2の双方向モードではOUTが先、INが後に配置される。
#define USB_EP1_BUFFER_ADDRESS 0x0040
#define USB_EP2_OUT_BUFFER_ADDRESS 0x0080
#define USB_EP2_IN_BUFFER_ADDRESS 0x00C0
#define USB_DMA_BUFFER_SIZE 64

#define USB_RX_EMPTY 0xFF

static __xdata __at(USB_EP1_BUFFER_ADDRESS) uint8_t ep1_in_buffer[USB_DMA_BUFFER_SIZE];
static __xdata __at(USB_EP2_OUT_BUFFER_ADDRESS) uint8_t ep2_out_buffer[USB_DMA_BUFFER_SIZE];
static __xdata __at(USB_EP2_IN_BUFFER_ADDRESS) uint8_t ep2_in_buffer[USB_DMA_BUFFER_SIZE];

// EMPTYと長さ0のパケットを区別する。USB ISRとメインループで共有。
static volatile __idata uint8_t ep2_rx_length;
static volatile __idata uint8_t ep2_rx_offset;

void usb_data_endpoints_set_configuration(uint8_t configuration) {
    // EP3/EP4は未使用。再設定時も一旦無効にしてDATA0から開始する。
    UEP4_1_MOD = 0;
    UEP2_3_MOD = 0;
    UEP1_T_LEN = 0;
    UEP2_T_LEN = 0;
    UEP1_CTRL = UEP_R_RES_NAK | UEP_T_RES_NAK;
    UEP2_CTRL = UEP_R_RES_NAK | UEP_T_RES_NAK;
    ep2_rx_length = USB_RX_EMPTY;
    ep2_rx_offset = 0;

    if (configuration == 1) {
        // EP1: INのみ、EP2: OUT/IN各1バンク。
        UEP2_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
        UEP4_1_MOD = bUEP1_TX_EN;
        UEP2_3_MOD = bUEP2_RX_EN | bUEP2_TX_EN;
    }
}

void usb_data_endpoints_init(void) {
    UEP1_DMA = USB_EP1_BUFFER_ADDRESS;
    UEP2_DMA = USB_EP2_OUT_BUFFER_ADDRESS;
    usb_data_endpoints_set_configuration(0);
}

void usb_data_endpoints_handle_transfer(uint8_t status) {
    // NAKされた転送および未構成時の転送は処理しない。
    if ((status & bUIS_IS_NAK) || !(UEP4_1_MOD & bUEP1_TX_EN)) {
        return;
    }

    // DATAトグルは手動管理する。ハードウェアの自動更新と
    // メインループからのCTRLレジスタ更新が競合することを避ける。
    switch (status & (MASK_UIS_ENDP | MASK_UIS_TOKEN)) {
        case UIS_TOKEN_IN | 1:
            if ((UEP1_CTRL & MASK_UEP_T_RES) == UEP_T_RES_ACK) {
                UEP1_CTRL = ((UEP1_CTRL ^ bUEP_T_TOG) & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                UEP1_T_LEN = 0;
            }
            break;

        case UIS_TOKEN_IN | 2:
            if ((UEP2_CTRL & MASK_UEP_T_RES) == UEP_T_RES_ACK) {
                UEP2_CTRL = ((UEP2_CTRL ^ bUEP_T_TOG) & ~MASK_UEP_T_RES) | UEP_T_RES_NAK;
                UEP2_T_LEN = 0;
            }
            break;

        case UIS_TOKEN_OUT | 2:
            // トグル不一致の再送は消費しない。次の受信を許可するまで
            // DMAバッファをメインループが占有する。
            if ((status & bUIS_TOG_OK) &&
                (UEP2_CTRL & MASK_UEP_R_RES) == UEP_R_RES_ACK) {
                if (USB_RX_LEN <= USB_EP2_MAX_PACKET_SIZE) {
                    UEP2_CTRL = ((UEP2_CTRL ^ bUEP_R_TOG) & ~MASK_UEP_R_RES) | UEP_R_RES_NAK;
                    ep2_rx_offset = 0;
                    ep2_rx_length = USB_RX_LEN;
                } else {
                    // 規定外の長さは公開しない。
                    UEP2_CTRL = ((UEP2_CTRL ^ bUEP_R_TOG) & ~MASK_UEP_R_RES) | UEP_R_RES_STALL;
                }
            }
            break;

        default:
            break;
    }
}

static void copy_to_dma(uint8_t __xdata* destination, const uint8_t* source, uint8_t length) {
    for (uint8_t i = 0; i < length; i++) {
        destination[i] = source[i];
    }
}

bool usb_ep1_try_write(const uint8_t* data, uint8_t length) {
    if (length > USB_EP1_MAX_PACKET_SIZE || (length != 0 && data == NULL)) {
        return false;
    }

    // USB ISRの状態変更だけを排他する。UART等のISRは止めない。
    bool irq_enabled = IE_USB;
    IE_USB = 0;
    bool ready = !UIF_BUS_RST && (UEP4_1_MOD & bUEP1_TX_EN) &&
                 (UEP1_CTRL & MASK_UEP_T_RES) == UEP_T_RES_NAK;
    if (ready) {
        copy_to_dma(ep1_in_buffer, data, length);
        UEP1_T_LEN = length;
        UEP1_CTRL = (UEP1_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_ACK;
    }
    IE_USB = irq_enabled;
    return ready;
}

bool usb_ep2_try_write(const uint8_t* data, uint8_t length) {
    if (length > USB_EP2_MAX_PACKET_SIZE || (length != 0 && data == NULL)) {
        return false;
    }

    bool irq_enabled = IE_USB;
    IE_USB = 0;
    bool ready = !UIF_BUS_RST && (UEP2_3_MOD & bUEP2_TX_EN) &&
                 (UEP2_CTRL & MASK_UEP_T_RES) == UEP_T_RES_NAK;
    if (ready) {
        copy_to_dma(ep2_in_buffer, data, length);
        UEP2_T_LEN = length;
        UEP2_CTRL = (UEP2_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_ACK;
    }
    IE_USB = irq_enabled;
    return ready;
}

bool usb_ep2_try_read(uint8_t* data, uint8_t capacity, uint8_t* length) {
    if (length == NULL || (capacity != 0 && data == NULL)) {
        return false;
    }

    bool irq_enabled = IE_USB;
    IE_USB = 0;
    bool ready = !UIF_BUS_RST && (UEP2_3_MOD & bUEP2_RX_EN) && ep2_rx_length != USB_RX_EMPTY;
    if (ready) {
        uint8_t remaining = ep2_rx_length - ep2_rx_offset;
        uint8_t count = remaining > capacity ? capacity : remaining;
        if (count == 0 && remaining != 0) {
            ready = false;
        } else {
            for (uint8_t i = 0; i < count; i++) {
                data[i] = ep2_out_buffer[ep2_rx_offset + i];
            }
            ep2_rx_offset += count;
            *length = count;

            if (ep2_rx_offset == ep2_rx_length) {
                ep2_rx_length = USB_RX_EMPTY;
                ep2_rx_offset = 0;
                // 全データを消費したので次のOUTを許可する。INは変更しない。
                UEP2_CTRL = (UEP2_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_ACK;
            }
        }
    }
    IE_USB = irq_enabled;
    return ready;
}
