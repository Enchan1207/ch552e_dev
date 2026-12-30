#include <stddef.h>

#include "hardware/usb/cdc.h"
#include "hardware/usb/hooks.h"
#include "usb_endpoints.h"

#define USB_TEST_VENDOR_ID 0x1209
#define USB_TEST_PRODUCT_ID 0x0001

#define CDC_CONTROL_INTERFACE 0
#define CDC_DATA_INTERFACE 1

// Entryの列挙位置はbInterfaceNumberとは独立している。
#define CDC_IAD_ENTRY 0
#define CDC_CONTROL_ENTRY 1
#define CDC_DATA_ENTRY 2

#define CDC_CONFIGURATION_LENGTH (                        \
    sizeof(usb_configuration_descriptor_t) +              \
    sizeof(usb_interface_association_descriptor_t) +      \
    2 * sizeof(usb_interface_descriptor_t) +              \
    sizeof(usb_cdc_header_descriptor_t) +                 \
    sizeof(usb_cdc_call_management_descriptor_t) +        \
    sizeof(usb_cdc_acm_descriptor_t) +                    \
    sizeof(usb_cdc_union_descriptor_t) +                  \
    3 * sizeof(usb_endpoint_descriptor_t))

static const __code usb_device_descriptor_t device_descriptor = {
    .bLength = sizeof(usb_device_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_DEVICE,
    .bcdUSB = 0x0200,
    .bDeviceClass = USB_DEVICE_CLASS_MISCELLANEOUS,
    .bDeviceSubClass = USB_DEVICE_SUBCLASS_COMMON,
    .bDeviceProtocol = USB_DEVICE_PROTOCOL_IAD,
    .bMaxPacketSize0 = 64,
    .idVendor = USB_TEST_VENDOR_ID,
    .idProduct = USB_TEST_PRODUCT_ID,
    .bcdDevice = 0x0100,
    .iManufacturer = 0,
    .iProduct = 0,
    .iSerialNumber = 0,
    .bNumConfigurations = 1,
};

static const __code usb_configuration_descriptor_t configuration_descriptor = {
    .bLength = sizeof(usb_configuration_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_CONFIGURATION,
    .wTotalLength = CDC_CONFIGURATION_LENGTH,
    .bNumInterface = 2,
    .bConfigurationValue = 1,
    .iConfiguration = 0,
    .bmAttributes = 0x80,
    .bMaxPower = USB_MAX_POWER(100),
};

static const __code usb_interface_association_descriptor_t cdc_iad = {
    .bLength = sizeof(usb_interface_association_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_INTERFACE_ASSOCIATION,
    .bFirstInterface = CDC_CONTROL_INTERFACE,
    .bInterfaceCount = 2,
    .bFunctionClass = USB_INTERFACE_CLASS_CDC,
    .bFunctionSubClass = USB_CDC_SUBCLASS_ACM,
    .bFunctionProtocol = USB_CDC_PROTOCOL_NONE,
    .iFunction = 0,
};

static const __code usb_interface_descriptor_t cdc_control_interface = {
    .bLength = sizeof(usb_interface_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_INTERFACE,
    .bInterfaceNumber = CDC_CONTROL_INTERFACE,
    .bAlternateSetting = 0,
    .bNumEndpoints = 1,
    .bInterfaceClass = USB_INTERFACE_CLASS_CDC,
    .bInterfaceSubClass = USB_CDC_SUBCLASS_ACM,
    .bInterfaceProtocol = USB_CDC_PROTOCOL_NONE,
    .iInterface = 0,
};

static const __code usb_cdc_header_descriptor_t cdc_header = {
    .bFunctionLength = sizeof(usb_cdc_header_descriptor_t),
    .bDescriptorType = USB_CDC_DESCRIPTOR_TYPE_CS_INTERFACE,
    .bDescriptorSubtype = USB_CDC_DESCRIPTOR_SUBTYPE_HEADER,
    .bcdCDC = 0x0120,
};

static const __code usb_cdc_call_management_descriptor_t cdc_call_management = {
    .bFunctionLength = sizeof(usb_cdc_call_management_descriptor_t),
    .bDescriptorType = USB_CDC_DESCRIPTOR_TYPE_CS_INTERFACE,
    .bDescriptorSubtype = USB_CDC_DESCRIPTOR_SUBTYPE_CALL_MANAGEMENT,
    .bmCapabilities = 0,  // 呼制御は行わない。
    .bDataInterface = CDC_DATA_INTERFACE,
};

static const __code usb_cdc_acm_descriptor_t cdc_acm = {
    .bFunctionLength = sizeof(usb_cdc_acm_descriptor_t),
    .bDescriptorType = USB_CDC_DESCRIPTOR_TYPE_CS_INTERFACE,
    .bDescriptorSubtype = USB_CDC_DESCRIPTOR_SUBTYPE_ACM,
    // TODO: 宣言する制御要求とSERIAL_STATE通知の処理は後続で実装する。
    .bmCapabilities = USB_CDC_ACM_CAPABILITY_LINE_CONTROL,
};

static const __code usb_cdc_union_descriptor_t cdc_union = {
    .bFunctionLength = sizeof(usb_cdc_union_descriptor_t),
    .bDescriptorType = USB_CDC_DESCRIPTOR_TYPE_CS_INTERFACE,
    .bDescriptorSubtype = USB_CDC_DESCRIPTOR_SUBTYPE_UNION,
    .bControlInterface = CDC_CONTROL_INTERFACE,
    .bSubordinateInterface0 = CDC_DATA_INTERFACE,
};

// DMA・転送構成と最大パケット長を共有する。
static const __code usb_endpoint_descriptor_t cdc_notification_endpoint = {
    .bLength = sizeof(usb_endpoint_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_ENDPOINT,
    .bEndpointAddress = USB_ENDPOINT_DIRECTION_IN | 1,
    .bmAttributes = USB_ENDPOINT_DESCRIPTOR_ATTRIBUTE_INTERRUPT,
    .wMaxPacketSize = CDC_NOTIFICATION_MAX_PACKET_SIZE,
    .bInterval = 16,  // Full-Speedで16ms。
};

static const __code usb_interface_descriptor_t cdc_data_interface = {
    .bLength = sizeof(usb_interface_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_INTERFACE,
    .bInterfaceNumber = CDC_DATA_INTERFACE,
    .bAlternateSetting = 0,
    .bNumEndpoints = 2,
    .bInterfaceClass = USB_INTERFACE_CLASS_CDC_DATA,
    .bInterfaceSubClass = 0,
    .bInterfaceProtocol = 0,
    .iInterface = 0,
};

static const __code usb_endpoint_descriptor_t cdc_data_out_endpoint = {
    .bLength = sizeof(usb_endpoint_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_ENDPOINT,
    .bEndpointAddress = USB_ENDPOINT_DIRECTION_OUT | 2,
    .bmAttributes = USB_ENDPOINT_DESCRIPTOR_ATTRIBUTE_BULK,
    .wMaxPacketSize = CDC_DATA_MAX_PACKET_SIZE,
    .bInterval = 0,
};

static const __code usb_endpoint_descriptor_t cdc_data_in_endpoint = {
    .bLength = sizeof(usb_endpoint_descriptor_t),
    .bDescriptorType = USB_DESCRIPTOR_TYPE_ENDPOINT,
    .bEndpointAddress = USB_ENDPOINT_DIRECTION_IN | 2,
    .bmAttributes = USB_ENDPOINT_DESCRIPTOR_ATTRIBUTE_BULK,
    .wMaxPacketSize = CDC_DATA_MAX_PACKET_SIZE,
    .bInterval = 0,
};

usb_device_descriptor_ptr usb_get_device_descriptor(void) {
    return &device_descriptor;
}

usb_configuration_descriptor_ptr usb_get_configuration_descriptor(void) {
    return &configuration_descriptor;
}

usb_descriptor_ptr usb_get_configuration_entry(uint8_t entry_index) {
    switch (entry_index) {
        case CDC_IAD_ENTRY:
            return (usb_descriptor_ptr)&cdc_iad;
        case CDC_CONTROL_ENTRY:
            return (usb_descriptor_ptr)&cdc_control_interface;
        case CDC_DATA_ENTRY:
            return (usb_descriptor_ptr)&cdc_data_interface;
        default:
            return NULL;
    }
}

usb_descriptor_ptr usb_get_configuration_entry_child(uint8_t entry_index, uint8_t child_index) {
    if (entry_index == CDC_CONTROL_ENTRY) {
        switch (child_index) {
            case 0:
                return (usb_descriptor_ptr)&cdc_header;
            case 1:
                return (usb_descriptor_ptr)&cdc_call_management;
            case 2:
                return (usb_descriptor_ptr)&cdc_acm;
            case 3:
                return (usb_descriptor_ptr)&cdc_union;
            case 4:
                return (usb_descriptor_ptr)&cdc_notification_endpoint;
            default:
                return NULL;
        }
    }

    if (entry_index == CDC_DATA_ENTRY) {
        switch (child_index) {
            case 0:
                return (usb_descriptor_ptr)&cdc_data_out_endpoint;
            case 1:
                return (usb_descriptor_ptr)&cdc_data_in_endpoint;
            default:
                return NULL;
        }
    }

    return NULL;
}
