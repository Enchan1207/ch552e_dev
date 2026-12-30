#include <ch552e/interrupt.h>
#include <ch552e/io.h>
#include <stdint.h>

#include "ep0/ep0.h"
#include "data_endpoints.h"

ISR(INT_NO_USB) {
    // リセットと転送完了が同時に立っている場合、古い転送は破棄する。
    if (UIF_BUS_RST) {
        usb_ep0_reset();
        usb_data_endpoints_set_configuration(0);
        UIF_TRANSFER = 0;
        UIF_BUS_RST = 0;
    }

    if (UIF_TRANSFER) {
        uint8_t status = USB_INT_ST;

        uint8_t endpoint = status & MASK_UIS_ENDP;
        uint8_t token = status & MASK_UIS_TOKEN;

        if (endpoint == 0) {
            usb_ep0_handle_packet(token);
        } else {
            usb_data_endpoints_handle_transfer(status);
        }

        UIF_TRANSFER = 0;
    }

    if (UIF_SUSPEND) {
        // NOTE: 現時点では特に何もしない
        UIF_SUSPEND = 0;
    }
}
