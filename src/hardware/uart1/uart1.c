#include <ch552e/io.h>
#include <hardware/uart1.h>

#include "context.h"

#ifndef F_SYS
#error F_SYS is not defined.
#endif

/** ボーレート計算マクロ */
#define UART1_BAUD_VALUE(baud)                                   \
    ((uint8_t)(256UL -                                           \
               (((uint32_t)(F_SYS) + (8UL * (uint32_t)(baud))) / \
                (16UL * (uint32_t)(baud)))))

__idata uart1_ctx_t uart1 = {
    .rx_head = 0,
    .rx_tail = 0,

    .rx_overrun = false,
    .tx_busy = false,
    .tx_head = 0,
    .tx_tail = 0,
};

__xdata __at(UART1_RX_BUFFER_ADDRESS)
uint8_t rx_buffer[UART1_RX_BUFSIZE];

__xdata __at(UART1_TX_BUFFER_ADDRESS)
uint8_t tx_buffer[UART1_TX_BUFSIZE];

void uart_begin(void) {
    IE_UART1 = 0;
    uart1.rx_head = uart1.rx_tail = 0;
    uart1.tx_head = uart1.tx_tail = 0;
    uart1.rx_overrun = false;
    uart1.tx_busy = false;
    U1RI = U1TI = 0;
    SBAUD1 = UART1_BAUD_VALUE(UART1_BAUD_RATE);

    // 8/N/1, 倍速, 受信有効, 受信割込み有効
    U1SM0 = 0;
    U1SMOD = 1;
    U1REN = 1;

    // Txピンをpush-pull outputに設定
    P1_MOD_OC &= ~(1u << 7);
    P1_DIR_PU |= (1u << 7);

    IE_UART1 = 1;
}

uint8_t uart_write(const uint8_t __xdata* data, uint8_t length) {
    uint8_t written = 0;
    uint8_t head = uart1.tx_head;
    while (written < length) {
        uint8_t next = (head + 1) & (UART1_TX_BUFSIZE - 1);
        if (next == uart1.tx_tail) {
            break;
        }
        tx_buffer[head] = data[written++];
        head = next;
    }
    // データのコピーが終わってからISRへ公開する。
    uart1.tx_head = head;

    uint8_t uart_irq_enabled = IE_UART1;
    IE_UART1 = 0;
    if (!uart1.tx_busy && uart1.tx_head != uart1.tx_tail) {
        uart1.tx_busy = true;
        SBUF1 = tx_buffer[uart1.tx_tail];
        uart1.tx_tail = (uart1.tx_tail + 1) & (UART1_TX_BUFSIZE - 1);
    }
    IE_UART1 = uart_irq_enabled;
    return written;
}

uint8_t uart_read(uint8_t __xdata* data, uint8_t capacity) {
    uint8_t received = 0;
    while (received < capacity && uart1.rx_head != uart1.rx_tail) {
        data[received++] = rx_buffer[uart1.rx_head];
        uart1.rx_head = (uart1.rx_head + 1) & (UART1_RX_BUFSIZE - 1);
    }
    return received;
}

bool uart_take_rx_overrun(void) {
    uint8_t uart_irq_enabled = IE_UART1;
    IE_UART1 = 0;
    bool overrun = uart1.rx_overrun;
    uart1.rx_overrun = false;
    IE_UART1 = uart_irq_enabled;
    return overrun;
}

void uart_discard(void) {
    uint8_t uart_irq_enabled = IE_UART1;
    IE_UART1 = 0;
    uart1.rx_head = uart1.rx_tail = 0;
    uart1.tx_head = uart1.tx_tail = 0;
    uart1.rx_overrun = false;
    U1RI = 0;
    IE_UART1 = uart_irq_enabled;
}

#undef UART1_BAUD_VALUE
