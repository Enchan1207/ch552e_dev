#include <ch552e/interrupt.h>
#include <ch552e/io.h>
#include <stdint.h>

#include "ep0/ep0.h"
#include "device.h"
#include "endpoint.h"

ISR(INT_NO_USB) {
    if (UIF_BUS_RST) {
        usb_device_reset();
        usb_ep0_reset();
        UIF_TRANSFER = 0;
        UIF_BUS_RST = 0;
    }

    if (UIF_TRANSFER) {
        uint8_t status = USB_INT_ST;

        if ((status & MASK_UIS_ENDP) == 0) {
            usb_ep0_handle_packet(status & MASK_UIS_TOKEN);
        } else {
            usb_endpoint_handle_transfer(status);
        }

        UIF_TRANSFER = 0;
    }

    if (UIF_SUSPEND) {
        // NOTE: 現時点では特に何もしない
        UIF_SUSPEND = 0;
    }
}
