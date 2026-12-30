#include <hardware/usb/hooks.h>

#include "../request.h"
#include "internal.h"

bool usb_ep0_setup_control(usb_setup_packet_ptr packet) {
    uint8_t __idata length = 0;
    usb_control_response_t response = usb_control_setup(packet, ep0_buffer, &length);
    if (response == USB_CONTROL_STALL) {
        return false;
    }

    usb_ep0_ctx.control_active = true;

    switch (response) {
        case USB_CONTROL_STATUS:
            if (packet->wLength != 0) {
                return false;
            }
            usb_ep0_ctx.state = USB_STATE_CONTROL_STATUS_IN;
            UEP0_T_LEN = 0;
            UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_NAK | UEP_T_RES_ACK;
            return true;

        case USB_CONTROL_IN:
            if (!(packet->bmRequestType & MASK_MREQ_DIRECTION) || packet->wLength == 0 ||
                length > USB_CONTROL_MAX_DATA_SIZE) {
                return false;
            }
            usb_ep0_ctx.control.needs_zlp = length == USB_CONTROL_MAX_DATA_SIZE &&
                                            packet->wLength > length;
            usb_ep0_ctx.state = USB_STATE_SEND_CONTROL_DATA;
            UEP0_T_LEN = min(length, packet->wLength);
            UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_NAK | UEP_T_RES_ACK;
            return true;

        case USB_CONTROL_OUT:
            if ((packet->bmRequestType & MASK_MREQ_DIRECTION) || length == 0 ||
                length > USB_CONTROL_MAX_DATA_SIZE || packet->wLength != length) {
                return false;
            }
            usb_ep0_ctx.control.length = length;
            usb_ep0_ctx.state = USB_STATE_RECEIVE_CONTROL_DATA;
            UEP0_T_LEN = 0;
            UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_ACK | UEP_T_RES_NAK;
            return true;

        default:
            return false;
    }
}
