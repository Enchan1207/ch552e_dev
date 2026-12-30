#include "internal.h"
#include <hardware/usb/hooks.h>

void usb_ep0_handle_out(uint8_t length) {
    switch (usb_ep0_ctx.state) {
        case USB_STATE_RECEIVE_CONTROL_DATA:
            if (length != usb_ep0_ctx.control.length || !usb_control_out(ep0_buffer, length)) {
                usb_ep0_stall();
                return;
            }
            usb_ep0_ctx.state = USB_STATE_CONTROL_STATUS_IN;
            UEP0_T_LEN = 0;
            UEP0_CTRL = bUEP_T_TOG | UEP_R_RES_NAK | UEP_T_RES_ACK;
            return;

        case USB_STATE_WAIT_STATUS_OUT:
            if (length != 0) {
                usb_ep0_stall();
                break;
            }

            usb_ep0_ctx.state = USB_STATE_IDLE;
            UEP0_T_LEN = 0x00;
            UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
            usb_ep0_finish_control(true);
            break;

        default:
            break;
    }
}
