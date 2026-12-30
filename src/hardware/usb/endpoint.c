#include <ch552e/io.h>
#include <hardware/usb/hooks.h>
#include <stddef.h>

#include "endpoint.h"

// SFRはポインタでアクセスできないため、EP番号から直接選択する。
#define EP_DISPATCH(ep, operation) \
    switch (ep) {                 \
        case 1: operation(1); break; \
        case 2: operation(2); break; \
        case 3: operation(3); break; \
        case 4: operation(4); break; \
    }

#define EP_RX_ENABLED 0x08
#define EP_TX_ENABLED 0x04
#define EP_DOUBLE_BUFFER 0x01

static uint8_t endpoint_mode(uint8_t ep) {
    switch (ep) {
        case 1: return UEP4_1_MOD >> 4;
        case 2: return UEP2_3_MOD & 0x0F;
        case 3: return UEP2_3_MOD >> 4;
        case 4: return UEP4_1_MOD & 0x0F;
        default: return 0;
    }
}

static uint8_t endpoint_ctrl(uint8_t ep) {
#define READ_CTRL(n) return UEP##n##_CTRL
    EP_DISPATCH(ep, READ_CTRL);
#undef READ_CTRL
    return UEP_R_RES_NAK | UEP_T_RES_NAK;
}

void usb_endpoints_reset(void) {
    UEP4_1_MOD = 0;
    UEP2_3_MOD = 0;
#define RESET_EP(n) \
    UEP##n##_CTRL = UEP_R_RES_NAK | UEP_T_RES_NAK; \
    UEP##n##_T_LEN = 0
    RESET_EP(1);
    RESET_EP(2);
    RESET_EP(3);
    RESET_EP(4);
#undef RESET_EP

    for (uint8_t ep = 1; ep <= 4; ep++) {
        usb_endpoint_config_ptr config = usb_get_endpoint_config(ep);
        if (config != NULL && config->rx != NULL) {
            config->rx->length = USB_RX_EMPTY;
        }
    }
}

static bool is_endpoint_config_valid(uint8_t address) {
    usb_endpoint_config_ptr config = usb_get_endpoint_config(address);
    if (config == NULL ||
        config->max_packet_size == 0 || config->max_packet_size > 64) {
        return false;
    }

    return (address & USB_ENDPOINT_DIRECTION_IN) ? config->rx == NULL : config->rx != NULL;
}

static void disable_endpoint(uint8_t ep) {
    // 双方向EPの片側だけを無効にするとDMA配置が変わるため、両方向を無効にする。
    switch (ep) {
        case 1:
            UEP4_1_MOD &= ~(bUEP1_RX_EN | bUEP1_TX_EN | bUEP1_BUF_MOD);
            break;
        case 2:
            UEP2_3_MOD &= ~(bUEP2_RX_EN | bUEP2_TX_EN | bUEP2_BUF_MOD);
            break;
        case 3:
            UEP2_3_MOD &= ~(bUEP3_RX_EN | bUEP3_TX_EN | bUEP3_BUF_MOD);
            break;
        case 4:
            UEP4_1_MOD &= ~(bUEP4_RX_EN | bUEP4_TX_EN);
            break;
    }
}

void usb_endpoints_configure(void) {
    usb_configure_endpoints();

    for (uint8_t ep = 1; ep <= 4; ep++) {
        uint8_t mode = endpoint_mode(ep);

        // 有効な転送方向の構成をここで検証し、転送処理では再検証しない。
        if ((mode & EP_DOUBLE_BUFFER) ||
            ((mode & EP_RX_ENABLED) && !is_endpoint_config_valid(ep)) ||
            ((mode & EP_TX_ENABLED) && !is_endpoint_config_valid(ep | USB_ENDPOINT_DIRECTION_IN))) {
            disable_endpoint(ep);
            continue;
        }

        if (mode & EP_RX_ENABLED) {
#define ENABLE_RX(n) UEP##n##_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK
            EP_DISPATCH(ep, ENABLE_RX);
#undef ENABLE_RX
        }
    }
}

void usb_endpoint_handle_transfer(uint8_t status) {
    if (status & bUIS_IS_NAK) {
        return;
    }
    uint8_t ep = status & MASK_UIS_ENDP;
    switch (status & MASK_UIS_TOKEN) {
        case UIS_TOKEN_IN:
            if (!(endpoint_mode(ep) & EP_TX_ENABLED) ||
                (endpoint_ctrl(ep) & MASK_UEP_T_RES) != UEP_T_RES_ACK) {
                break;
            }
#define COMPLETE_IN(n) \
    UEP##n##_CTRL = ((UEP##n##_CTRL ^ bUEP_T_TOG) & ~MASK_UEP_T_RES) | UEP_T_RES_NAK; \
    UEP##n##_T_LEN = 0
            EP_DISPATCH(ep, COMPLETE_IN);
#undef COMPLETE_IN
            break;

        case UIS_TOKEN_OUT:
            if (!(status & bUIS_TOG_OK) || !(endpoint_mode(ep) & EP_RX_ENABLED) ||
                (endpoint_ctrl(ep) & MASK_UEP_R_RES) != UEP_R_RES_ACK) {
                break;
            }
            usb_endpoint_config_ptr config = usb_get_endpoint_config(ep);
            if (USB_RX_LEN > config->max_packet_size) {
#define STALL_RX(n) UEP##n##_CTRL = (UEP##n##_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_STALL
                EP_DISPATCH(ep, STALL_RX);
#undef STALL_RX
                break;
            }
#define COMPLETE_OUT(n) UEP##n##_CTRL = ((UEP##n##_CTRL ^ bUEP_R_TOG) & ~MASK_UEP_R_RES) | UEP_R_RES_NAK
            EP_DISPATCH(ep, COMPLETE_OUT);
#undef COMPLETE_OUT
            config->rx->length = USB_RX_LEN;
            break;
    }
}

bool usb_endpoint_tx_ready(uint8_t ep) {
    return !UIF_BUS_RST && (endpoint_mode(ep) & EP_TX_ENABLED) &&
           (endpoint_ctrl(ep) & MASK_UEP_T_RES) == UEP_T_RES_NAK;
}

bool usb_endpoint_tx_commit(uint8_t ep, uint8_t __idata length) {
    if (!usb_endpoint_tx_ready(ep)) {
        return false;
    }

    usb_endpoint_config_ptr config = usb_get_endpoint_config(ep | USB_ENDPOINT_DIRECTION_IN);
    if (length > config->max_packet_size || UIF_BUS_RST) {
        return false;
    }

#define ARM_TX(n) \
    UEP##n##_T_LEN = length; \
    UEP##n##_CTRL = (UEP##n##_CTRL & ~MASK_UEP_T_RES) | UEP_T_RES_ACK
    EP_DISPATCH(ep, ARM_TX);
#undef ARM_TX
    return true;
}

uint8_t usb_endpoint_rx_length(uint8_t ep) {
    if (UIF_BUS_RST || !(endpoint_mode(ep) & EP_RX_ENABLED)) {
        return USB_RX_EMPTY;
    }

    return usb_get_endpoint_config(ep)->rx->length;
}

void usb_endpoint_rx_release(uint8_t ep) {
    if (UIF_BUS_RST || !(endpoint_mode(ep) & EP_RX_ENABLED)) {
        return;
    }

    usb_endpoint_rx_ctx_t __idata* rx = usb_get_endpoint_config(ep)->rx;
    if (rx->length == USB_RX_EMPTY || UIF_BUS_RST) {
        return;
    }

    rx->length = USB_RX_EMPTY;
#define REARM_RX(n) UEP##n##_CTRL = (UEP##n##_CTRL & ~MASK_UEP_R_RES) | UEP_R_RES_ACK
    EP_DISPATCH(ep, REARM_RX);
#undef REARM_RX
}
