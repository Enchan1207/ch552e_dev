#include <hardware/usb/hooks.h>

#include "setup_fifo.h"

typedef struct {
    volatile uint8_t head;
    volatile uint8_t tail;
    usb_setup_fifo_item_t entries[USB_SETUP_FIFO_SIZE];
} usb_setup_fifo_t;

static __xdata __at(USB_SETUP_FIFO_ADDRESS)
usb_setup_fifo_t fifo;

void usb_setup_fifo_init(void) {
    fifo.head = 0;
    fifo.tail = 0;
}

bool usb_setup_fifo_push_isr(const usb_setup_fifo_item_t __idata* packet) {
    uint8_t head = fifo.head;
    uint8_t next_head = (head + 1) & (USB_SETUP_FIFO_SIZE - 1);

    if (next_head == fifo.tail) {
        return false;
    }

    fifo.entries[head] = *packet;
    fifo.head = next_head;
    return true;
}

bool usb_setup_fifo_pop(usb_setup_fifo_item_t __idata* packet) {
    uint8_t tail = fifo.tail;

    if (tail == fifo.head) {
        return false;
    }

    // 構造体代入はSDCCの非再入__memcpyを呼ぶ。USB ISR側のコピーと
    // 作業領域を共有しないよう、メモリ空間を限定してバイト単位で転送する。
    uint8_t __idata* dest = (uint8_t __idata*)packet;
    const uint8_t __xdata* src = (const uint8_t __xdata*)&fifo.entries[tail];
    for (uint8_t i = 0; i < sizeof(*packet); i++) {
        dest[i] = src[i];
    }
    fifo.tail = (tail + 1) & (USB_SETUP_FIFO_SIZE - 1);
    return true;
}

void usb_setup_observed(const usb_setup_packet_t __idata* packet) {
    (void)usb_setup_fifo_push_isr(packet);
}
