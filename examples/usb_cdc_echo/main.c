#include <ch552e/interrupt.h>
#include <ch552e/io.h>
#include <stdint.h>

#include "bit_util.h"
#include "hardware/uart1.h"
#include "hardware/usb/usb.h"
#include "usb_cdc.h"
#include "setup_fifo.h"

// 診断ログの待機はエコー例に閉じ込め、共通UART APIは非ブロッキングに保つ。
// FIFO (head/tail各1バイト + SETUP列) の直後に1バイトの送信用領域を置く。
static __xdata __at(USB_SETUP_FIFO_ADDRESS + 2 + USB_SETUP_FIFO_SIZE * sizeof(usb_setup_fifo_item_t))
uint8_t log_byte;

static void log_write(uint8_t byte) {
    log_byte = byte;
    while (uart_write(&log_byte, 1) == 0) {
        // UART割り込みがキューを進めるまで待つ。USB割り込みも有効のまま。
    }
}

static void uart_print(const char* text) {
    while (*text) {
        log_write(*text++);
    }
}

static void uart_print_hex(uint8_t value) {
    static const __code char hex[] = "0123456789ABCDEF";
    log_write(hex[value >> 4]);
    log_write(hex[value & 0x0F]);
}

int main(void) {
    irq_disable();

    __idata usb_setup_fifo_item_t setup_packet;

    // クロック設定 (内蔵オシレータ, 6MHz)
    SAFE_MOD = 0x55;
    SAFE_MOD = 0xAA;
    CLOCK_CFG = 0b10000011;
    SAFE_MOD = 0x00;

    // P1.4 (インジケータ) を出力にする
    P1_4 = 0;
    reset(P1_MOD_OC, 4);
    set(P1_DIR_PU, 4);

    uart_begin();

    usb_setup_fifo_init();

    usb_init();

    irq_enable();

    uart_print("Initialized.\r\n");

    while (1) {
        usb_cdc_poll();
        usb_cdc_echo_poll();
        if (usb_setup_fifo_pop(&setup_packet)) {
            uart_print("SETUP bmRequestType:0x");
            uart_print_hex(setup_packet.bmRequestType);
            uart_print(" bRequest:0x");
            uart_print_hex(setup_packet.bRequest);
            uart_print(" wValue:0x");
            uart_print_hex((uint8_t)(setup_packet.wValue >> 8));
            uart_print_hex((uint8_t)setup_packet.wValue);
            uart_print(" wIndex:0x");
            uart_print_hex((uint8_t)(setup_packet.wIndex >> 8));
            uart_print_hex((uint8_t)setup_packet.wIndex);
            uart_print(" wLength:0x");
            uart_print_hex((uint8_t)(setup_packet.wLength >> 8));
            uart_print_hex((uint8_t)setup_packet.wLength);
            uart_print("\r\n");
        }
    }
}
