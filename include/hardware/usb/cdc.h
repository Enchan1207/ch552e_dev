#ifndef HARDWARE_USB_CDC_H
#define HARDWARE_USB_CDC_H

#include <stdint.h>

/** CDCクラス固有のInterface Descriptor */
#define USB_CDC_DESCRIPTOR_TYPE_CS_INTERFACE 0x24

/** Functional Descriptorのサブタイプ */
#define USB_CDC_DESCRIPTOR_SUBTYPE_HEADER 0x00
#define USB_CDC_DESCRIPTOR_SUBTYPE_CALL_MANAGEMENT 0x01
#define USB_CDC_DESCRIPTOR_SUBTYPE_ACM 0x02
#define USB_CDC_DESCRIPTOR_SUBTYPE_UNION 0x06

/** Abstract Control Model (ACM) */
#define USB_CDC_SUBCLASS_ACM 0x02

/** ATコマンドのプロトコルを使用しない */
#define USB_CDC_PROTOCOL_NONE 0x00

/** Line Coding、Control Line Stateの要求とSerial State通知に対応する */
#define USB_CDC_ACM_CAPABILITY_LINE_CONTROL 0x02

/** ACMクラス要求と通知 */
#define USB_CDC_REQUEST_SET_LINE_CODING 0x20
#define USB_CDC_REQUEST_GET_LINE_CODING 0x21
#define USB_CDC_REQUEST_SET_CONTROL_LINE_STATE 0x22
#define USB_CDC_NOTIFICATION_SERIAL_STATE 0x20

#define USB_CDC_LINE_CODING_SIZE 7
#define USB_CDC_SERIAL_STATE_SIZE 10

#define USB_CDC_CONTROL_LINE_DTR 0x01
#define USB_CDC_CONTROL_LINE_RTS 0x02
#define USB_CDC_CONTROL_LINE_MASK 0x03

#define USB_CDC_SERIAL_STATE_DCD 0x01
#define USB_CDC_SERIAL_STATE_DSR 0x02
#define USB_CDC_SERIAL_STATE_BREAK 0x04
#define USB_CDC_SERIAL_STATE_RING 0x08
#define USB_CDC_SERIAL_STATE_FRAMING 0x10
#define USB_CDC_SERIAL_STATE_PARITY 0x20
#define USB_CDC_SERIAL_STATE_OVERRUN 0x40
#define USB_CDC_SERIAL_STATE_SIGNAL_MASK 0x03
#define USB_CDC_SERIAL_STATE_EVENT_MASK 0x7C

/** Line Coding。USB上では7バイトのリトルエンディアンとして明示的に符号化する。 */
typedef struct {
    uint32_t dwDTERate;
    uint8_t bCharFormat;
    uint8_t bParityType;
    uint8_t bDataBits;
} usb_cdc_line_coding_t;

/** Header Functional Descriptor */
typedef struct usb_cdc_header_descriptor_t {
    uint8_t bFunctionLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint16_t bcdCDC;
} usb_cdc_header_descriptor_t;

/** Call Management Functional Descriptor */
typedef struct usb_cdc_call_management_descriptor_t {
    uint8_t bFunctionLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint8_t bmCapabilities;
    uint8_t bDataInterface;
} usb_cdc_call_management_descriptor_t;

/** Abstract Control Management Functional Descriptor */
typedef struct usb_cdc_acm_descriptor_t {
    uint8_t bFunctionLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint8_t bmCapabilities;
} usb_cdc_acm_descriptor_t;

/** Data Interfaceを1個持つUnion Functional Descriptor */
typedef struct usb_cdc_union_descriptor_t {
    uint8_t bFunctionLength;
    uint8_t bDescriptorType;
    uint8_t bDescriptorSubtype;
    uint8_t bControlInterface;
    uint8_t bSubordinateInterface0;
} usb_cdc_union_descriptor_t;

#endif /* HARDWARE_USB_CDC_H */
