#ifndef HARDWARE_USB_CONTROL_H
#define HARDWARE_USB_CONTROL_H

#include <stdint.h>

/** USB SETUPの8バイト。16bitフィールドはリトルエンディアン。 */
typedef struct {
    uint8_t bmRequestType;
    uint8_t bRequest;
    uint16_t wValue;
    uint16_t wIndex;
    uint16_t wLength;
} usb_setup_packet_t;

/** クラス・ベンダー要求に対する応答方法。 */
typedef enum {
    USB_CONTROL_STALL,
    USB_CONTROL_STATUS,
    USB_CONTROL_IN,
    USB_CONTROL_OUT,
} usb_control_response_t;

/** クラス・ベンダー要求のデータステージは1パケットまで対応する。 */
#define USB_CONTROL_MAX_DATA_SIZE 64

#endif
