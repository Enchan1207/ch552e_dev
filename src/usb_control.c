#include <hardware/usb/hooks.h>

/* クラス・ベンダー要求は後続の実装で追加する。 */
usb_control_response_t usb_control_setup(
    const usb_setup_packet_t __idata* packet,
    uint8_t __xdata* buffer,
    uint8_t __idata* length) {
    (void)packet;
    (void)buffer;
    (void)length;
    return USB_CONTROL_STALL;
}

bool usb_control_out(const uint8_t __xdata* buffer, uint8_t length) {
    (void)buffer;
    (void)length;
    return false;
}

void usb_control_complete(bool success) {
    (void)success;
}
