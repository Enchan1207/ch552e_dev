#include "ep0.h"

#include <stddef.h>
#include <hardware/usb/hooks.h>

#include "internal.h"
#include "usb_setup_fifo.h"

__idata usb_ep0_ctx_t usb_ep0_ctx = {
    .state = USB_STATE_INIT,
};

__xdata __at(USB_EP0_BUFFER_ADDRESS)
uint8_t ep0_buffer[USB_EP0_BUFFER_SIZE];

void usb_ep0_finish_control(bool success) {
    if (usb_ep0_ctx.control_active) {
        usb_ep0_ctx.control_active = false;
        usb_control_complete(success);
    }
}

void usb_ep0_stall(void) {
    usb_ep0_ctx.state = USB_STATE_IDLE;
    UEP0_T_LEN = 0;
    UEP0_CTRL = UEP_R_RES_STALL | UEP_T_RES_STALL;
    P1_4 = 1;
    usb_ep0_finish_control(false);
}

void usb_ep0_init(void) {
    UEP0_DMA = USB_EP0_BUFFER_ADDRESS;
    usb_ep0_reset();
}

void usb_ep0_reset(void) {
    usb_ep0_ctx.state = USB_STATE_INIT;

    UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    UEP0_T_LEN = 0x00;
    usb_ep0_finish_control(false);
}

static void copy_setup_packet(usb_setup_packet_t __idata* _dest, const __xdata void* _src) {
    uint8_t __idata* dest = (uint8_t __idata*)_dest;
    const __xdata uint8_t* src = _src;

    for (size_t i = 0; i < sizeof(usb_setup_packet_t); i++) {
        *dest = *src;
        dest++;
        src++;
    }
}

void usb_ep0_handle_packet(uint8_t status) {
    if (status & bUIS_IS_NAK) {
        return;
    }

    switch (status & MASK_UIS_TOKEN) {
        case UIS_TOKEN_SETUP:
            if (USB_RX_LEN != 8) {
                usb_ep0_stall();
                break;
            }

            usb_setup_packet_t __idata packet;
            copy_setup_packet(&packet, ep0_buffer);

            usb_setup_fifo_push_isr(&packet);

            bool result = usb_ep0_handle_setup(&packet);

            if (!result) {
                usb_ep0_stall();
                break;
            }

            break;

        case UIS_TOKEN_IN:
            if ((UEP0_CTRL & MASK_UEP_T_RES) == UEP_T_RES_ACK) {
                usb_ep0_handle_in();
            }
            break;

        case UIS_TOKEN_OUT:
            if ((status & bUIS_TOG_OK) && (UEP0_CTRL & MASK_UEP_R_RES) == UEP_R_RES_ACK) {
                usb_ep0_handle_out(USB_RX_LEN);
            }
            break;

        default:
            break;
    }
}
