#include <ch552e/io.h>
#include <hardware/uart1.h>
#include <ch552e/interrupt.h>
#include <hardware/usb/cdc.h>
#include <hardware/usb/hooks.h>

#include "usb_cdc.h"
#include "usb_endpoints.h"

#if USB_CDC_SERIAL_STATE_SIZE > CDC_NOTIFICATION_MAX_PACKET_SIZE
#error "SERIAL_STATE must fit in one notification packet"
#endif

typedef enum {
    CDC_PENDING_NONE,
    CDC_PENDING_LINE_CODING,
    CDC_PENDING_CONTROL_LINES,
} cdc_pending_t;

static __idata usb_cdc_line_coding_t line_coding;
static __idata cdc_pending_t pending;
static __idata union {
    usb_cdc_line_coding_t line_coding;
    uint8_t control_lines;
} candidate;

/* ISRとmainループで共有する状態。main側の複合操作はUSB割り込みを禁止する。 */
static volatile __idata bool configured;
static volatile __idata uint8_t control_lines;
static volatile __idata uint8_t serial_signals;
static volatile __idata uint8_t serial_events;
static volatile __idata bool notification_pending;
// close直後の再openでも、OFFの通知をONで上書きしない。
static volatile __idata bool closed_state_pending;
static volatile __idata bool bridge_zlp_pending;
static volatile __idata uint8_t out_offset;

void usb_configuration_changed(uint8_t configuration) {
    configured = configuration == CDC_CONFIGURATION_VALUE;
    pending = CDC_PENDING_NONE;
    line_coding.dwDTERate = 9600;
    line_coding.bCharFormat = 0;
    line_coding.bParityType = 0;
    line_coding.bDataBits = 8;
    control_lines = 0;
    // 構成完了時は未open。DTRの確定後にDCD/DSRを切り替える。
    serial_signals = 0;
    closed_state_pending = false;
    serial_events = 0;
    notification_pending = configured;
    bridge_zlp_pending = false;
    out_offset = 0;
    uart_discard();
}

usb_control_response_t usb_control_setup(
    const usb_setup_packet_t __idata* packet,
    uint8_t __xdata* buffer,
    uint8_t __idata* length) {
    pending = CDC_PENDING_NONE;
    if (!configured || packet->wIndex != CDC_CONTROL_INTERFACE) {
        return USB_CONTROL_STALL;
    }

    switch (packet->bRequest) {
        case USB_CDC_REQUEST_SET_LINE_CODING:
            if (packet->bmRequestType != 0x21 || packet->wValue != 0 ||
                packet->wLength != USB_CDC_LINE_CODING_SIZE) {
                return USB_CONTROL_STALL;
            }
            pending = CDC_PENDING_LINE_CODING;
            *length = USB_CDC_LINE_CODING_SIZE;
            return USB_CONTROL_OUT;

        case USB_CDC_REQUEST_GET_LINE_CODING:
            if (packet->bmRequestType != 0xA1 || packet->wValue != 0 ||
                packet->wLength != USB_CDC_LINE_CODING_SIZE) {
                return USB_CONTROL_STALL;
            }
            buffer[0] = (uint8_t)line_coding.dwDTERate;
            buffer[1] = (uint8_t)(line_coding.dwDTERate >> 8);
            buffer[2] = (uint8_t)(line_coding.dwDTERate >> 16);
            buffer[3] = (uint8_t)(line_coding.dwDTERate >> 24);
            buffer[4] = line_coding.bCharFormat;
            buffer[5] = line_coding.bParityType;
            buffer[6] = line_coding.bDataBits;
            *length = USB_CDC_LINE_CODING_SIZE;
            return USB_CONTROL_IN;

        case USB_CDC_REQUEST_SET_CONTROL_LINE_STATE:
            if (packet->bmRequestType != 0x21 || packet->wLength != 0 ||
                (packet->wValue & ~USB_CDC_CONTROL_LINE_MASK) != 0) {
                return USB_CONTROL_STALL;
            }
            candidate.control_lines = (uint8_t)packet->wValue;
            pending = CDC_PENDING_CONTROL_LINES;
            return USB_CONTROL_STATUS;

        default:
            return USB_CONTROL_STALL;
    }
}

bool usb_control_out(const uint8_t __xdata* buffer, uint8_t length) {
    if (pending != CDC_PENDING_LINE_CODING || length != USB_CDC_LINE_CODING_SIZE ||
        buffer[4] > 2 || buffer[5] > 4 ||
        !((buffer[6] >= 5 && buffer[6] <= 8) || buffer[6] == 16)) {
        return false;
    }

    candidate.line_coding.dwDTERate = (uint32_t)buffer[0] |
                                      ((uint32_t)buffer[1] << 8) |
                                      ((uint32_t)buffer[2] << 16) |
                                      ((uint32_t)buffer[3] << 24);
    candidate.line_coding.bCharFormat = buffer[4];
    candidate.line_coding.bParityType = buffer[5];
    candidate.line_coding.bDataBits = buffer[6];
    return true;
}

void usb_control_complete(bool success) {
    if (success) {
        if (pending == CDC_PENDING_LINE_CODING) {
            line_coding = candidate.line_coding;
        } else if (pending == CDC_PENDING_CONTROL_LINES) {
            if ((control_lines ^ candidate.control_lines) & USB_CDC_CONTROL_LINE_DTR) {
                if (candidate.control_lines & USB_CDC_CONTROL_LINE_DTR) {
                    serial_signals = USB_CDC_SERIAL_STATE_DCD | USB_CDC_SERIAL_STATE_DSR;
                } else {
                    serial_signals = 0;
                    closed_state_pending = true;
                }
                notification_pending = true;
            }
            control_lines = candidate.control_lines;
        }
    }
    pending = CDC_PENDING_NONE;
}

uint8_t usb_cdc_get_control_line_state(void) {
    return control_lines;
}

void usb_cdc_set_serial_state(uint8_t state) {
    uint8_t usb_irq_enabled = IE_USB;
    IE_USB = 0;
    if (configured && !UIF_BUS_RST) {
        uint8_t signals = state & USB_CDC_SERIAL_STATE_SIGNAL_MASK;
        if (signals != serial_signals || (state & USB_CDC_SERIAL_STATE_EVENT_MASK)) {
            serial_signals = signals;
            serial_events |= state & USB_CDC_SERIAL_STATE_EVENT_MASK;
            notification_pending = true;
        }
    }
    IE_USB = usb_irq_enabled;
}

void usb_cdc_bridge_poll(void) {
    uint8_t usb_irq_enabled = IE_USB;
    IE_USB = 0;
    if (configured && !UIF_BUS_RST) {
        uint8_t length = usb_endpoint_rx_length(CDC_DATA_ENDPOINT);
        if (length != USB_RX_EMPTY) {
            out_offset += uart_write(ep2_out_buffer + out_offset, length - out_offset);
            if (out_offset == length) {
                usb_endpoint_rx_release(CDC_DATA_ENDPOINT);
                out_offset = 0;
            }
        }
        if (usb_endpoint_tx_ready(CDC_DATA_ENDPOINT)) {
            if (bridge_zlp_pending) {
                if (usb_endpoint_tx_commit(CDC_DATA_ENDPOINT, 0)) {
                    bridge_zlp_pending = false;
                }
            } else {
                uint8_t received = uart_read(ep2_in_buffer, CDC_DATA_MAX_PACKET_SIZE);
                if (received != 0 && usb_endpoint_tx_commit(CDC_DATA_ENDPOINT, received)) {
                    bridge_zlp_pending = received == CDC_DATA_MAX_PACKET_SIZE;
                }
            }
        }
        if (uart_take_rx_overrun()) {
            // DCD/DSRレベルを変えず、欠落イベントを次の通知へまとめる。
            serial_events |= USB_CDC_SERIAL_STATE_OVERRUN;
            notification_pending = true;
        }
    } else if (!configured) {
        // ホスト未構成中のUART受信を次のUSBセッションへ持ち越さない。
        uart_discard();
    }
    IE_USB = usb_irq_enabled;
}

void usb_cdc_poll(void) {
    uint8_t usb_irq_enabled = IE_USB;
    IE_USB = 0;
    if (configured && notification_pending && usb_endpoint_tx_ready(CDC_NOTIFICATION_ENDPOINT)) {
        ep1_in_buffer[0] = 0xA1;
        ep1_in_buffer[1] = USB_CDC_NOTIFICATION_SERIAL_STATE;
        ep1_in_buffer[2] = 0;
        ep1_in_buffer[3] = 0;
        ep1_in_buffer[4] = CDC_CONTROL_INTERFACE;
        ep1_in_buffer[5] = 0;
        ep1_in_buffer[6] = 2;
        ep1_in_buffer[7] = 0;
        uint8_t signals = serial_signals;
        if (closed_state_pending) {
            signals = 0;
        }
        ep1_in_buffer[8] = signals | serial_events;
        ep1_in_buffer[9] = 0;
        if (usb_endpoint_tx_commit(CDC_NOTIFICATION_ENDPOINT, USB_CDC_SERIAL_STATE_SIZE)) {
            serial_events = 0;
            if (closed_state_pending) {
                closed_state_pending = false;
                // OFFの送信中にONへ変わっていれば、その後でONも送る。
                notification_pending = serial_signals != 0;
            } else {
                notification_pending = false;
            }
        }
    }
    IE_USB = usb_irq_enabled;
}

void usb_setup_observed(const usb_setup_packet_t __idata* packet) {
    (void)packet;
}
