#include <ch552e/io.h>
#include <ch552e/memory.h>
#include <hardware/usb/usb.h>
#include <stddef.h>

#include "../request.h"
#include "../device.h"
#include "internal.h"

static bool is_get_descriptor(usb_setup_packet_ptr packet) {
    return packet->bmRequestType == (MREQ_DIRECTION_D2H | MREQ_TYPE_STANDARD | MREQ_TARGET_DEVICE) &&
           packet->bRequest == REQ_GET_DESCRIPTOR &&
           packet->wIndex == 0 &&
           (uint8_t)packet->wValue == 0x00;
}

static bool is_get_device_descriptor(usb_setup_packet_ptr packet) {
    return is_get_descriptor(packet) && (packet->wValue >> 8) == USB_DESCRIPTOR_TYPE_DEVICE;
}

static bool is_get_configuration_descriptor(usb_setup_packet_ptr packet) {
    return is_get_descriptor(packet) && (packet->wValue >> 8) == USB_DESCRIPTOR_TYPE_CONFIGURATION;
}

static bool is_set_address(usb_setup_packet_ptr packet) {
    return packet->bmRequestType == (MREQ_DIRECTION_H2D | MREQ_TYPE_STANDARD | MREQ_TARGET_DEVICE) &&
           packet->bRequest == REQ_SET_ADDRESS &&
           packet->wIndex == 0 &&
           packet->wLength == 0 &&
           packet->wValue <= 127 &&
           usb_device_get_configuration() == 0;
}

static bool is_set_configuration(usb_setup_packet_ptr packet) {
    return packet->bmRequestType == (MREQ_DIRECTION_H2D | MREQ_TYPE_STANDARD | MREQ_TARGET_DEVICE) &&
           packet->bRequest == REQ_SET_CONFIGURATION &&
           packet->wIndex == 0 &&
           packet->wLength == 0 &&
           (packet->wValue == 0 ||
            packet->wValue == usb_get_configuration_descriptor()->bConfigurationValue);
}

bool usb_ep0_handle_setup(usb_setup_packet_ptr packet) {
    // 新しいSETUPは、Status未完了の要求を必ず中断する。
    usb_ep0_ctx.state = USB_STATE_IDLE;
    UEP0_T_LEN = 0;
    UEP0_CTRL = UEP_R_RES_ACK | UEP_T_RES_NAK;
    usb_ep0_finish_control(false);

    if (is_set_address(packet)) {
        usb_ep0_ctx.state = USB_STATE_WAIT_DEVICE_ADDRESS;
        usb_ep0_ctx.address_pending.address_candidate = (uint8_t)packet->wValue;

        UEP0_T_LEN = 0x00;
        UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
        return true;
    }

    if (is_get_device_descriptor(packet)) {
        usb_ep0_ctx.state = USB_STATE_SEND_DEVICE_DESCRIPTOR;

        usb_device_descriptor_ptr descriptor = usb_get_device_descriptor();
        uint8_t descriptor_size = descriptor->bLength;

        memcpy_code_to_xdata(ep0_buffer, descriptor, descriptor_size);

        UEP0_T_LEN = descriptor_size > packet->wLength ? packet->wLength : descriptor_size;
        UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
        return true;
    }

    if (is_get_configuration_descriptor(packet)) {
        usb_ep0_ctx.state = USB_STATE_SEND_CONFIGURATION_DESCRIPTOR;

        usb_configuration_descriptor_ptr config = usb_get_configuration_descriptor();

        usb_ep0_ctx.config_stream.cursor = (usb_descriptor_ptr)config;
        usb_ep0_ctx.config_stream.remaining = config->bLength;
        usb_ep0_ctx.config_stream.request_remaining = packet->wLength;
        usb_ep0_ctx.config_stream.total_remaining = config->wTotalLength;
        usb_ep0_ctx.config_stream.entry_index = 0;
        usb_ep0_ctx.config_stream.child_index = 0;
        usb_ep0_ctx.config_stream.phase = USB_CONFIG_PHASE_HEADER;

        if (packet->wLength == 0) {
            usb_ep0_ctx.state = USB_STATE_WAIT_STATUS_OUT;
            UEP0_T_LEN = 0;
            UEP0_CTRL = bUEP_R_TOG | UEP_R_RES_ACK | UEP_T_RES_NAK;
            return true;
        }

        UEP0_T_LEN = usb_ep0_prepare_descriptor();
        UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
        return true;
    }

    if (is_set_configuration(packet)) {
        usb_ep0_ctx.state = USB_STATE_WAIT_SET_CONFIGURATION;
        usb_ep0_ctx.configuration_pending.configuration_candidate = (uint8_t)packet->wValue;

        UEP0_T_LEN = 0;
        UEP0_CTRL = bUEP_T_TOG | bUEP_R_TOG | UEP_R_RES_ACK | UEP_T_RES_ACK;
        return true;
    }

    uint8_t type = packet->bmRequestType & MASK_MREQ_TYPE;
    if (type == MREQ_TYPE_CLASS || type == MREQ_TYPE_VENDOR) {
        return usb_ep0_setup_control(packet);
    }

    return false;
}
