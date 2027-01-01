#include <gtest/gtest.h>
#include <array>
#include <vector>
extern "C" {
#include <hardware/uart1.h>
#include "hardware/uart1/context.h"
volatile uint8_t SBAUD1, U1SM0, U1SMOD, U1REN, U1RI, U1TI, SBUF1;
volatile uint8_t P1_MOD_OC, P1_DIR_PU, IE_UART1;
}

class UartTest : public ::testing::Test {
protected:
    void SetUp() override { uart_begin(); }
    void receive(uint8_t value) {
        SBUF1 = value;
        U1RI = 1;
        __isr_INT_NO_UART1();
        EXPECT_EQ(U1RI, 0);
    }
    std::vector<uint8_t> drain() {
        std::vector<uint8_t> bytes;
        while (uart1.tx_busy) {
            bytes.push_back(static_cast<uint8_t>(SBUF1));
            U1TI = 1;
            __isr_INT_NO_UART1();
            EXPECT_EQ(U1TI, 0);
        }
        return bytes;
    }
};

TEST_F(UartTest, BeginsAt9600AndNoStartupOutput) {
    EXPECT_EQ(SBAUD1, 217); // 6 MHz / 16 / 39 = 9615.38 baud
    EXPECT_EQ(U1SM0, 0);
    EXPECT_EQ(U1SMOD, 1);
    EXPECT_EQ(U1REN, 1);
    EXPECT_EQ(IE_UART1, 1);
    EXPECT_FALSE(uart1.tx_busy);
    EXPECT_EQ(uart1.tx_head, uart1.tx_tail);
}

TEST_F(UartTest, PartialWritesAndWraparoundPreserveOrder) {
    std::array<uint8_t, 255> input;
    for (unsigned i = 0; i < input.size(); i++) input[i] = i;
    std::vector<uint8_t> sent;
    uint8_t first = uart_write(input.data(), input.size());
    ASSERT_EQ(first, UART1_TX_BUFSIZE - 1);
    // 先頭1バイトはSBUFへ移っているので、その分だけ追加できる。
    ASSERT_EQ(uart_write(input.data() + first, input.size() - first), 1);
    EXPECT_EQ(uart_write(input.data() + first + 1, 1), 0);
    sent = drain();
    EXPECT_EQ(sent, std::vector<uint8_t>(input.begin(), input.begin() + first + 1));
    ASSERT_EQ(uart_write(input.data() + first + 1, input.size() - first - 1), input.size() - first - 1);
    auto rest = drain();
    sent.insert(sent.end(), rest.begin(), rest.end());
    EXPECT_EQ(sent, std::vector<uint8_t>(input.begin(), input.end()));
}

TEST_F(UartTest, EmptyAndZeroLengthOperationsDoNotTransmit) {
    uint8_t data = 0x42;
    EXPECT_EQ(uart_write(&data, 0), 0);
    EXPECT_FALSE(uart1.tx_busy);
    EXPECT_EQ(uart_read(&data, 1), 0);
    EXPECT_EQ(data, 0x42);
    receive(0xFF);
    EXPECT_EQ(uart_read(&data, 0), 0);
    EXPECT_EQ(uart_read(&data, 1), 1);
    EXPECT_EQ(data, 0xFF);
}

TEST_F(UartTest, RxOverflowLatchesAndRetainsOldestBytes) {
    for (unsigned i = 0; i < UART1_RX_BUFSIZE + 3; i++) receive(i);
    EXPECT_TRUE(uart_take_rx_overrun());
    EXPECT_FALSE(uart_take_rx_overrun());
    std::array<uint8_t, 255> output{};
    ASSERT_EQ(uart_read(output.data(), output.size()), UART1_RX_BUFSIZE - 1);
    for (unsigned i = 0; i < UART1_RX_BUFSIZE - 1; i++) EXPECT_EQ(output[i], i);
    EXPECT_EQ(uart_read(output.data(), output.size()), 0);
    // wrap後にも受信・読み出しを繰り返せる。
    for (unsigned i = 0; i < 200; i++) {
        receive(i);
        ASSERT_EQ(uart_read(output.data(), 1), 1);
        EXPECT_EQ(output[0], static_cast<uint8_t>(i));
    }
}

TEST_F(UartTest, DiscardKeepsInFlightByteAndDropsQueuedData) {
    const uint8_t old[] = {1, 2, 3};
    ASSERT_EQ(uart_write(old, sizeof(old)), sizeof(old));
    receive(4);
    uart_discard();
    EXPECT_TRUE(uart1.tx_busy);
    const uint8_t next[] = {5, 6};
    ASSERT_EQ(uart_write(next, sizeof(next)), sizeof(next));
    // 受信テストでSBUF変数を変更したので、物理送信中の先頭を再現する。
    SBUF1 = 1;
    EXPECT_EQ(drain(), (std::vector<uint8_t>{1, 5, 6}));
    uint8_t output;
    EXPECT_EQ(uart_read(&output, 1), 0);
    EXPECT_FALSE(uart_take_rx_overrun());
}

TEST_F(UartTest, MainApisPreserveUartIrqState) {
    uint8_t data = 0x41;
    for (uint8_t enabled : {0, 1}) {
        IE_UART1 = enabled;
        uart_write(&data, 1);
        EXPECT_EQ(IE_UART1, enabled);
        uart_read(&data, 1);
        EXPECT_EQ(IE_UART1, enabled);
        uart_take_rx_overrun();
        EXPECT_EQ(IE_UART1, enabled);
        uart_discard();
        EXPECT_EQ(IE_UART1, enabled);
    }
}
