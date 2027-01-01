#include <gtest/gtest.h>
#include <array>
#include <cstring>
#include <vector>
extern "C" {
#include <hardware/usb/usb.h>
#include <hardware/uart1.h>
#include "hardware/uart1/context.h"
#include "hardware/usb/device.h"
#include "hardware/usb/ep0/ep0.h"
#include "hardware/usb/ep0/internal.h"
#include "usb_cdc.h"
#include "usb_endpoints.h"
volatile uint8_t UEP0_CTRL, UEP0_T_LEN, USB_RX_LEN, USB_INT_ST, USB_DEV_AD, P1_4;
volatile uint8_t UEP1_CTRL, UEP1_T_LEN, UEP2_CTRL, UEP2_T_LEN;
volatile uint8_t UEP3_CTRL, UEP3_T_LEN, UEP4_CTRL, UEP4_T_LEN;
volatile uint8_t UEP4_1_MOD, UEP2_3_MOD, IE_USB;
volatile uint8_t UIF_BUS_RST, UIF_TRANSFER, UIF_SUSPEND;
volatile uint16_t UEP0_DMA, UEP1_DMA, UEP2_DMA, UEP3_DMA;
volatile uint8_t SBAUD1, U1SM0, U1SMOD, U1REN, U1RI, U1TI, SBUF1;
volatile uint8_t P1_MOD_OC, P1_DIR_PU, IE_UART1;
}

#undef min
#undef max

class BridgeTest : public ::testing::Test {
protected:
    void SetUp() override {
        UIF_BUS_RST = UIF_TRANSFER = UIF_SUSPEND = 0;
        IE_USB = 1;
        uart_begin();
        usb_ep0_reset();
        usb_device_reset();
        configuration(1);
    }
    void transfer(uint8_t status, uint8_t length = 0) {
        USB_INT_ST = status;
        USB_RX_LEN = length;
        UIF_TRANSFER = 1;
        __isr_INT_NO_USB();
    }
    void setup(uint8_t type, uint8_t request, uint16_t value, uint16_t length = 0) {
        const uint8_t bytes[] = {type, request, static_cast<uint8_t>(value),
            static_cast<uint8_t>(value >> 8), 0, 0, static_cast<uint8_t>(length), 0};
        std::memcpy(ep0_buffer, bytes, sizeof(bytes));
        transfer(UIS_TOKEN_SETUP, 8);
    }
    void configuration(uint8_t value) {
        setup(0, 9, value);
        transfer(UIS_TOKEN_IN);
        ASSERT_EQ(usb_device_get_configuration(), value);
    }
    void receive_usb(uint8_t length, uint8_t seed) {
        ASSERT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_ACK);
        for (uint8_t i = 0; i < length; i++) ep2_out_buffer[i] = seed + i;
        transfer(UIS_TOKEN_OUT | bUIS_TOG_OK | 2, length);
    }
    void receive_uart(uint8_t value) {
        SBUF1 = value;
        U1RI = 1;
        __isr_INT_NO_UART1();
    }
    std::vector<uint8_t> drain_uart() {
        std::vector<uint8_t> sent;
        while (uart1.tx_busy) {
            sent.push_back(static_cast<uint8_t>(SBUF1));
            U1TI = 1;
            __isr_INT_NO_UART1();
        }
        return sent;
    }
    void assert_in(uint8_t length, uint8_t seed) {
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_ACK);
        EXPECT_EQ(UEP2_T_LEN, length);
        for (uint8_t i = 0; i < length; i++) EXPECT_EQ(ep2_in_buffer[i], static_cast<uint8_t>(seed + i));
    }
};

TEST_F(BridgeTest, Fixed9600DefaultAndUsbSettingDoesNotChangeUart) {
    setup(0xA1, 0x21, 0, 7);
    const uint8_t expected[] = {0x80, 0x25, 0, 0, 0, 0, 8};
    EXPECT_EQ(std::memcmp(ep0_buffer, expected, sizeof(expected)), 0);
    transfer(UIS_TOKEN_IN);
    transfer(UIS_TOKEN_OUT | bUIS_TOG_OK);
    setup(0x21, 0x20, 0, 7);
    const uint8_t other[] = {0, 0xC2, 1, 0, 0, 0, 8};
    std::memcpy(ep0_buffer, other, sizeof(other));
    transfer(UIS_TOKEN_OUT | bUIS_TOG_OK, 7);
    transfer(UIS_TOKEN_IN);
    EXPECT_EQ(SBAUD1, 217);
    EXPECT_EQ(U1SM0, 0);
}

TEST_F(BridgeTest, UsbToUartPartialPacketsResumeWithoutRepeatingBytes) {
    std::array<uint8_t, 255> fill{};
    EXPECT_EQ(uart_write(fill.data(), fill.size()), 127);
    EXPECT_EQ(uart_write(fill.data(), 1), 1); // TXキューを満杯にする。
    receive_usb(64, 0x80);
    usb_cdc_bridge_poll();
    EXPECT_EQ(usb_endpoint_rx_length(2), 64);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_NAK);
    std::vector<uint8_t> sent;
    for (unsigned i = 0; i < 7; i++) {
        sent.push_back(static_cast<uint8_t>(SBUF1));
        U1TI = 1;
        __isr_INT_NO_UART1();
    }
    usb_cdc_bridge_poll(); // 7バイトだけ進む。
    EXPECT_EQ(usb_endpoint_rx_length(2), 64);
    auto first = drain_uart();
    sent.insert(sent.end(), first.begin(), first.end());
    usb_cdc_bridge_poll(); // 残り57バイト。
    EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
    auto last = drain_uart();
    sent.insert(sent.end(), last.begin(), last.end());
    ASSERT_EQ(sent.size(), 128 + 64);
    for (unsigned i = 0; i < 128; i++) EXPECT_EQ(sent[i], 0);
    for (unsigned i = 0; i < 64; i++) EXPECT_EQ(sent[128 + i], 0x80 + i);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK); // USBへはエコーしない。
}

TEST_F(BridgeTest, EmptyUsbPacketReleasesWithoutTransmitting) {
    receive_usb(0, 0);
    usb_cdc_bridge_poll();
    EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
    EXPECT_FALSE(uart1.tx_busy);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
}

TEST_F(BridgeTest, UartToUsbBackpressureAndZlpOrdering) {
    for (unsigned i = 0; i < 64; i++) receive_uart(i);
    usb_cdc_bridge_poll();
    assert_in(64, 0);
    for (unsigned i = 0; i < 3; i++) receive_uart(0xA0 + i);
    usb_cdc_bridge_poll();
    assert_in(64, 0);
    transfer(UIS_TOKEN_IN | 2);
    usb_cdc_bridge_poll();
    assert_in(0, 0);
    transfer(UIS_TOKEN_IN | 2);
    usb_cdc_bridge_poll();
    assert_in(3, 0xA0);
}

TEST_F(BridgeTest, BusyUartTxDoesNotBlockUartToUsb) {
    std::array<uint8_t, 128> fill{};
    uart_write(fill.data(), fill.size());
    uart_write(fill.data(), 1);
    receive_usb(64, 0x80);
    // ホストモデルのSBUF変数は送受共用だが、実機では読み書きが別レジスタ。
    receive_uart(0x42);
    usb_cdc_bridge_poll();
    EXPECT_EQ(usb_endpoint_rx_length(2), 64);
    assert_in(1, 0x42);
}

TEST_F(BridgeTest, RxOverflowNotifiesWithoutChangingDtrSignals) {
    setup(0x21, 0x22, 3);
    transfer(UIS_TOKEN_IN);
    usb_cdc_poll(); // DCD/DSR ONの通知が送信中。
    for (unsigned i = 0; i < 140; i++) receive_uart(i);
    usb_cdc_bridge_poll();
    transfer(UIS_TOKEN_IN | 1);
    usb_cdc_poll();
    EXPECT_EQ(ep1_in_buffer[8], USB_CDC_SERIAL_STATE_DCD | USB_CDC_SERIAL_STATE_DSR | USB_CDC_SERIAL_STATE_OVERRUN);
    transfer(UIS_TOKEN_IN | 1);
    usb_cdc_poll();
    EXPECT_EQ(UEP1_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
}

TEST_F(BridgeTest, ResetAndReconfigurationDropPendingDataAndZlp) {
    for (unsigned kind = 0; kind < 3; kind++) {
        SCOPED_TRACE(kind);
        configuration(1);
        for (unsigned i = 0; i < 64; i++) receive_uart(i);
        usb_cdc_bridge_poll(); // IN送信とZLPが保留。
        std::array<uint8_t, 128> fill{};
        uart_write(fill.data(), fill.size());
        uart_write(fill.data(), 1);
        receive_usb(64, 0x80);
        usb_cdc_bridge_poll(); // OUTも保留。
        receive_uart(0xEE);
        if (kind == 0) {
            UIF_BUS_RST = 1;
            __isr_INT_NO_USB();
        } else {
            configuration(kind == 1 ? 0 : 1);
        }
        if (kind < 2) configuration(1);
        usb_cdc_bridge_poll();
        EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
        EXPECT_EQ(uart1.tx_head, uart1.tx_tail);
        if (uart1.tx_busy) { U1TI = 1; __isr_INT_NO_UART1(); }
        receive_usb(1, 0x42);
        usb_cdc_bridge_poll();
        EXPECT_EQ(drain_uart(), (std::vector<uint8_t>{0x42}));
    }
}

TEST_F(BridgeTest, UnconfiguredAndResetPendingDoNotForwardAndIrqIsPreserved) {
    receive_usb(1, 0x30);
    receive_uart(0x40);
    UIF_BUS_RST = 1;
    for (uint8_t enabled : {0, 1}) {
        IE_USB = enabled;
        usb_cdc_bridge_poll();
        EXPECT_EQ(IE_USB, enabled);
        EXPECT_FALSE(uart1.tx_busy);
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
    }
    UIF_BUS_RST = 0;
    IE_USB = 0;
    usb_cdc_bridge_poll();
    EXPECT_EQ(IE_USB, 0);
    assert_in(1, 0x40);
    configuration(0);
    receive_uart(0xEE);
    usb_cdc_bridge_poll();
    EXPECT_EQ(uart1.rx_head, uart1.rx_tail);
}
