#include <gtest/gtest.h>

#include <string.h>

extern "C" {
#include <hardware/usb/usb.h>

#include "hardware/usb/device.h"
#include "hardware/usb/ep0/ep0.h"
#include "hardware/usb/ep0/internal.h"
#include "usb_cdc.h"
#include "usb_endpoints.h"
#include "setup_fifo.h"
}

// EP0内部ヘッダのマクロをC++標準ライブラリへ持ち込まない。
#undef min
#undef max

extern "C" {

volatile uint8_t UEP0_CTRL, UEP0_T_LEN, USB_RX_LEN, USB_INT_ST, USB_DEV_AD, P1_4;
volatile uint8_t UEP1_CTRL, UEP1_T_LEN, UEP2_CTRL, UEP2_T_LEN;
volatile uint8_t UEP3_CTRL, UEP3_T_LEN, UEP4_CTRL, UEP4_T_LEN;
volatile uint8_t UEP4_1_MOD, UEP2_3_MOD, IE_USB;
volatile uint8_t UIF_BUS_RST, UIF_TRANSFER, UIF_SUSPEND;
volatile uint16_t UEP0_DMA, UEP1_DMA, UEP2_DMA, UEP3_DMA;

/* CDCフック、データEP、ディスクリプタ、SETUP観測は実装例のコードを使用する。 */

} // extern "C"

static const uint8_t default_coding[7] = {0x00, 0xC2, 0x01, 0x00, 0, 0, 8};
static const uint8_t coding_9600[7] = {0x80, 0x25, 0x00, 0x00, 0, 0, 8};

static void transfer(uint8_t status, uint8_t length) {
    USB_INT_ST = status;
    USB_RX_LEN = length;
    UIF_TRANSFER = 1;
    __isr_INT_NO_USB();
    EXPECT_EQ(UIF_TRANSFER, 0);
}

static void setup(uint8_t type, uint8_t request, uint16_t value, uint16_t index, uint16_t length) {
    const uint8_t bytes[] = {type, request, static_cast<uint8_t>(value), static_cast<uint8_t>(value >> 8),
        static_cast<uint8_t>(index), static_cast<uint8_t>(index >> 8),
        static_cast<uint8_t>(length), static_cast<uint8_t>(length >> 8)};
    memcpy(ep0_buffer, bytes, sizeof(bytes));
    transfer(UIS_TOKEN_SETUP, sizeof(bytes));
}

static void in(void) { transfer(UIS_TOKEN_IN, 0); }
static void out(uint8_t length) { transfer(UIS_TOKEN_OUT | bUIS_TOG_OK, length); }
static void notification_complete(void) { transfer(UIS_TOKEN_IN | 1, 0); }

static void assert_ep0_status_in(void) {
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_T_RES), UEP_T_RES_ACK);
    EXPECT_TRUE(UEP0_CTRL & bUEP_T_TOG);
    EXPECT_EQ(UEP0_T_LEN, 0);
}

static void assert_stall(void) {
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_R_RES), UEP_R_RES_STALL);
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_T_RES), UEP_T_RES_STALL);
    EXPECT_EQ(UEP0_T_LEN, 0);
}

static void reset_fixture(void) {
    usb_setup_fifo_init();
    usb_ep0_reset();
    usb_device_reset();
    UIF_BUS_RST = UIF_TRANSFER = UIF_SUSPEND = 0;
    IE_USB = 1;
    memset(ep1_in_buffer, 0xEE, DMA_BUFFER_SIZE);
}

static void set_configuration(uint8_t configuration) {
    setup(0x00, 0x09, configuration, 0, 0);
    assert_ep0_status_in();
    in();
    EXPECT_EQ(usb_device_get_configuration(), configuration);
}

static void configure(void) {
    reset_fixture();
    set_configuration(1);
}

static void get_coding(const uint8_t expected[7]) {
    setup(0xA1, 0x21, 0, 0, 7);
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_T_RES), UEP_T_RES_ACK);
    EXPECT_EQ(UEP0_T_LEN, 7);
    EXPECT_EQ(memcmp(ep0_buffer, expected, 7), 0);
    in();
    out(0);
}

static void begin_set_coding(const uint8_t coding[7]) {
    setup(0x21, 0x20, 0, 0, 7);
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_R_RES), UEP_R_RES_ACK);
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_T_RES), UEP_T_RES_NAK);
    memcpy(ep0_buffer, coding, 7);
    out(7);
}

static void set_coding(const uint8_t coding[7]) {
    begin_set_coding(coding);
    assert_ep0_status_in();
    in();
}

static void set_control_lines(uint8_t state) {
    setup(0x21, 0x22, state, 0, 0);
    assert_ep0_status_in();
    in();
    EXPECT_EQ(usb_cdc_get_control_line_state(), state);
}

static void assert_notification(uint8_t state) {
    const uint8_t expected[] = {0xA1, 0x20, 0, 0, 0, 0, 2, 0, state, 0};
    EXPECT_EQ(UEP1_T_LEN, sizeof(expected));
    EXPECT_EQ((UEP1_CTRL & MASK_UEP_T_RES), UEP_T_RES_ACK);
    EXPECT_EQ(memcmp(ep1_in_buffer, expected, sizeof(expected)), 0);
}

static void bus_reset(void) {
    UIF_BUS_RST = 1;
    UIF_TRANSFER = 1;
    USB_INT_ST = UIS_TOKEN_IN | 1;
    __isr_INT_NO_USB();
    EXPECT_EQ(UIF_BUS_RST, 0);
    EXPECT_EQ(UIF_TRANSFER, 0);
    EXPECT_EQ(usb_device_get_configuration(), 0);
    EXPECT_EQ(UEP4_1_MOD, 0);
    EXPECT_EQ(UEP2_3_MOD, 0);
    EXPECT_EQ(usb_cdc_get_control_line_state(), 0);
}

class CdcTest : public ::testing::Test {
protected:
    void SetUp() override { reset_fixture(); }
};

static void receive_data(uint8_t length, uint8_t seed) {
    ASSERT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_ACK);
    for (uint8_t i = 0; i < length; i++) {
        ep2_out_buffer[i] = seed + i;
    }
    transfer(UIS_TOKEN_OUT | bUIS_TOG_OK | 2, length);
    EXPECT_EQ(usb_endpoint_rx_length(2), length);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_NAK);
}

static void assert_echo(uint8_t length, uint8_t seed) {
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_ACK);
    EXPECT_EQ(UEP2_T_LEN, length);
    for (uint8_t i = 0; i < length; i++) {
        EXPECT_EQ(ep2_in_buffer[i], static_cast<uint8_t>(seed + i));
    }
}

TEST_F(CdcTest, EchoPacketLengthsAndFullPacketTermination) {
    configure();
    // DTR未設定でも、バイナリをそのまま返す。0は未受信と区別する。
    for (uint8_t length : {0, 1, 63, 64}) {
        SCOPED_TRACE(length);
        memset(ep2_in_buffer, 0xEE, DMA_BUFFER_SIZE);
        receive_data(length, 0xE0);
        usb_cdc_echo_poll();
        assert_echo(length, 0xE0);
        if (length < DMA_BUFFER_SIZE) {
            EXPECT_EQ(ep2_in_buffer[length], 0xEE);
        }
        EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_ACK);
        transfer(UIS_TOKEN_IN | 2, 0);
        usb_cdc_echo_poll();
        if (length == CDC_DATA_MAX_PACKET_SIZE) {
            assert_echo(0, 0);
            transfer(UIS_TOKEN_IN | 2, 0);
            usb_cdc_echo_poll();
        }
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
    }
}

TEST_F(CdcTest, EchoBackpressureAndZlpOrdering) {
    configure();
    receive_data(64, 0);
    usb_cdc_echo_poll();
    receive_data(3, 0xA0); // IN送信中に次のOUTを1パケット保持できる。
    usb_cdc_echo_poll();
    assert_echo(64, 0);
    EXPECT_EQ(usb_endpoint_rx_length(2), 3);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_NAK);
    transfer(UIS_TOKEN_IN | bUIS_IS_NAK | 2, 0);
    usb_cdc_echo_poll();
    assert_echo(64, 0);

    transfer(UIS_TOKEN_IN | 2, 0);
    usb_cdc_echo_poll();
    assert_echo(0, 0); // 次のデータより先に、64バイト転送をZLPで終端。
    EXPECT_EQ(usb_endpoint_rx_length(2), 3);
    usb_cdc_echo_poll();
    assert_echo(0, 0);
    transfer(UIS_TOKEN_IN | 2, 0);
    usb_cdc_echo_poll();
    assert_echo(3, 0xA0);
    EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_ACK);
}

TEST_F(CdcTest, EchoIgnoresDuplicateOut) {
    configure();
    transfer(UIS_TOKEN_OUT | 2, 5); // TOG不一致の再送は受信扱いにしない。
    usb_cdc_echo_poll();
    EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
    EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
    receive_data(5, 0x10);
    usb_cdc_echo_poll();
    assert_echo(5, 0x10);
}

TEST_F(CdcTest, EchoPreservesIrqAndStopsWhileResetPending) {
    configure();
    receive_data(3, 0x20);
    UIF_BUS_RST = 1;
    for (uint8_t enabled : {0, 1}) {
        IE_USB = enabled;
        usb_cdc_echo_poll();
        EXPECT_EQ(IE_USB, enabled);
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_R_RES, UEP_R_RES_NAK);
    }
    UIF_BUS_RST = 0;
    IE_USB = 0;
    usb_cdc_echo_poll();
    EXPECT_EQ(IE_USB, 0);
    assert_echo(3, 0x20);
    IE_USB = 1;
    usb_cdc_echo_poll();
    EXPECT_EQ(IE_USB, 1);
}

TEST_F(CdcTest, EchoDropsOldDataAndZlpOnReconfiguration) {
    for (unsigned reset_kind = 0; reset_kind < 3; reset_kind++) {
        SCOPED_TRACE(reset_kind);
        configure();
        receive_data(64, 0);
        usb_cdc_echo_poll();
        receive_data(7, 0x80);
        if (reset_kind == 0) {
            bus_reset();
        } else {
            set_configuration(reset_kind == 1 ? 0 : 1);
        }
        usb_cdc_echo_poll();
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
        if (reset_kind < 2) {
            set_configuration(1);
        }
        usb_cdc_echo_poll();
        EXPECT_EQ(UEP2_CTRL & MASK_UEP_T_RES, UEP_T_RES_NAK);
        EXPECT_EQ(usb_endpoint_rx_length(2), USB_RX_EMPTY);
        receive_data(1, 0x42);
        usb_cdc_echo_poll();
        assert_echo(1, 0x42);
    }
}

TEST_F(CdcTest, ConfigurationAndDefaults) {
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
    EXPECT_EQ(ep1_in_buffer[0], 0xEE);
    setup(0xA1, 0x21, 0, 0, 7);
    assert_stall();
    setup(0x21, 0x20, 0, 0, 7);
    assert_stall();
    setup(0x21, 0x22, 3, 0, 0);
    assert_stall();

    setup(0x00, 0x09, 1, 0, 0);
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0); // Status確定前は未構成。
    in();
    get_coding(default_coding);
    EXPECT_EQ(usb_cdc_get_control_line_state(), 0);
    EXPECT_EQ(UEP1_DMA, 0x0040);
    EXPECT_EQ(UEP2_DMA, 0x0080);
    EXPECT_EQ(UEP4_1_MOD, bUEP1_TX_EN);
    EXPECT_EQ(UEP2_3_MOD, (bUEP2_RX_EN | bUEP2_TX_EN));
    usb_cdc_poll();
    assert_notification(0);
    EXPECT_FALSE((UEP1_CTRL & bUEP_T_TOG));
    notification_complete();
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
}

TEST_F(CdcTest, SetupObserverCopiesRequestsToExampleFifo) {
    configure();
    get_coding(default_coding);
    usb_setup_fifo_item_t packet;
    ASSERT_TRUE(usb_setup_fifo_pop(&packet));
    EXPECT_EQ(packet.bmRequestType, 0x00);
    EXPECT_EQ(packet.bRequest, 0x09); // SET_CONFIGURATIONの標準要求。
    EXPECT_EQ(packet.wValue, 1);
    EXPECT_EQ(packet.wLength, 0);
    ASSERT_TRUE(usb_setup_fifo_pop(&packet));
    EXPECT_EQ(packet.bmRequestType, 0xA1);
    EXPECT_EQ(packet.bRequest, 0x21); // EP0 DMAが上書きされてもコピーは残る。
    EXPECT_EQ(packet.wLength, 7);
    EXPECT_FALSE(usb_setup_fifo_pop(&packet));
}

TEST_F(CdcTest, FullSetupLogDoesNotBlockControlRequests) {
    configure();
    for (unsigned i = 0; i < USB_SETUP_FIFO_SIZE * 2; i++) {
        get_coding(default_coding);
    }
    usb_setup_fifo_item_t packet;
    unsigned count = 0;
    while (usb_setup_fifo_pop(&packet)) {
        count++;
    }
    EXPECT_EQ(count, USB_SETUP_FIFO_SIZE - 1);
    get_coding(default_coding); // 消費後に再び記録できる。
    EXPECT_TRUE(usb_setup_fifo_pop(&packet));
    EXPECT_FALSE(usb_setup_fifo_pop(&packet));
}

TEST_F(CdcTest, DtrLifecycleCommitsAfterStatus) {
    configure();
    usb_cdc_poll();
    assert_notification(0);
    notification_complete();
    usb_cdc_poll();
    for (unsigned cycle = 0; cycle < 2; cycle++) {
        SCOPED_TRACE(cycle);
        setup(0x21, 0x22, 3, 0, 0);
        usb_cdc_poll();
        EXPECT_EQ(UEP1_T_LEN, 0);
        EXPECT_EQ(usb_cdc_get_control_line_state() & 1, 0);
        in();
        usb_cdc_poll();
        assert_notification(3);
        notification_complete();
        usb_cdc_poll();
        in(); // Status再取得では二重通知しない。
        set_control_lines(3);
        set_control_lines(1); // RTSだけの変更。
        usb_cdc_poll();
        EXPECT_EQ(UEP1_T_LEN, 0);
        setup(0x21, 0x22, 2, 0, 0);
        usb_cdc_poll();
        EXPECT_EQ(UEP1_T_LEN, 0);
        in();
        usb_cdc_poll();
        assert_notification(0); // RTSがONでもDTRがOFFならOFF。
        notification_complete();
        usb_cdc_poll();
        set_control_lines(0);
        usb_cdc_poll();
        EXPECT_EQ(UEP1_T_LEN, 0);
    }
}

TEST_F(CdcTest, DtrAbortedTransitionsDoNotNotify) {
    configure();
    usb_cdc_poll();
    notification_complete();
    usb_cdc_poll();
    setup(0x21, 0x22, 3, 0, 0);
    get_coding(default_coding);
    usb_cdc_poll();
    EXPECT_EQ(usb_cdc_get_control_line_state(), 0);
    EXPECT_EQ(UEP1_T_LEN, 0);
    set_control_lines(3);
    usb_cdc_poll();
    assert_notification(3);
    notification_complete();
    usb_cdc_poll();
    setup(0x21, 0x22, 0, 0, 0);
    get_coding(default_coding);
    usb_cdc_poll();
    EXPECT_EQ(usb_cdc_get_control_line_state(), 3);
    EXPECT_EQ(UEP1_T_LEN, 0);
}

TEST_F(CdcTest, DtrRapidReopenPreservesOffBeforeOn) {
    configure();
    usb_cdc_poll();
    assert_notification(0);
    set_control_lines(3);
    usb_cdc_poll();
    assert_notification(0); // 送信中のDMAを書き換えない。
    notification_complete();
    usb_cdc_poll();
    assert_notification(3);
    set_control_lines(0);
    set_control_lines(3); // poll前に再openしてもOFFを残す。
    usb_cdc_poll();
    assert_notification(3);
    notification_complete();
    usb_cdc_poll();
    assert_notification(0);
    notification_complete();
    usb_cdc_poll();
    assert_notification(3);
    notification_complete();
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
}

TEST_F(CdcTest, DtrResetDropsPendingTransitions) {
    configure();
    usb_cdc_poll();
    set_control_lines(3);
    set_control_lines(0);
    set_control_lines(3);
    bus_reset();
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
    set_configuration(1);
    usb_cdc_poll();
    assert_notification(0);
    notification_complete();
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
}

TEST_F(CdcTest, LineCoding) {
    const uint8_t examples[][7] = {
        {0x80, 0x25, 0, 0, 0, 0, 8},
        {0xEF, 0xCD, 0xAB, 0x89, 2, 2, 7},
        {0, 0, 0, 0, 1, 1, 5},
        {0xFF, 0xFF, 0xFF, 0xFF, 2, 4, 16},
        {0x00, 0xC2, 0x01, 0, 0, 3, 6},
    };
    configure();
    for (unsigned i = 0; i < sizeof(examples) / sizeof(examples[0]); i++) {
        SCOPED_TRACE(i);
        set_coding(examples[i]);
        get_coding(examples[i]);
    }

    set_coding(coding_9600);
    begin_set_coding(default_coding);
    assert_ep0_status_in();
    // Status前のGETはSETを中断し、確定済みの9600bpsを返す。
    get_coding(coding_9600);
    setup(0x21, 0x20, 0, 0, 7); // データ受信前の中断。
    get_coding(coding_9600);

    uint8_t invalid[7];
    const struct { uint8_t offset, value; } bad_fields[] = {
        {4, 3}, {4, 255}, {5, 5}, {5, 255},
        {6, 0}, {6, 4}, {6, 9}, {6, 15}, {6, 17}, {6, 255},
    };
    for (unsigned i = 0; i < sizeof(bad_fields) / sizeof(bad_fields[0]); i++) {
        SCOPED_TRACE(i);
        memcpy(invalid, coding_9600, 7);
        invalid[bad_fields[i].offset] = bad_fields[i].value;
        begin_set_coding(invalid);
        assert_stall();
        in();
        get_coding(coding_9600);
    }

    setup(0x21, 0x20, 0, 0, 7);
    memcpy(ep0_buffer, default_coding, 7);
    out(6);
    assert_stall();
    get_coding(coding_9600);
}

TEST_F(CdcTest, ControlLines) {
    configure();
    for (uint8_t state = 0; state < 4; state++) {
        SCOPED_TRACE(state);
        uint8_t previous = usb_cdc_get_control_line_state();
        setup(0x21, 0x22, state, 0, 0);
        EXPECT_EQ(usb_cdc_get_control_line_state(), previous);
        in();
        EXPECT_EQ(usb_cdc_get_control_line_state(), state);
    }

    setup(0x21, 0x22, 0, 0, 0);
    get_coding(default_coding); // Status前の切替ではDTR/RTSを変えない。
    EXPECT_EQ(usb_cdc_get_control_line_state(), 3);

    usb_cdc_poll();
    assert_notification(0); // ループ内のcloseを先に通知する。
    notification_complete();
    usb_cdc_poll();
    assert_notification(3);
    notification_complete();
    set_control_lines(0);
    usb_cdc_poll();
    assert_notification(0);
}

TEST_F(CdcTest, BadRequests) {
    const struct { uint8_t type, request; uint16_t value, index, length; } cases[] = {
        {0xA1, 0x20, 0, 0, 7}, {0x20, 0x20, 0, 0, 7}, {0x41, 0x20, 0, 0, 7},
        {0x21, 0x20, 1, 0, 7}, {0x21, 0x20, 0, 1, 7}, {0x21, 0x20, 0, 0x100, 7},
        {0x21, 0x20, 0, 0, 0}, {0x21, 0x20, 0, 0, 6}, {0x21, 0x20, 0, 0, 0x107},
        {0x21, 0x21, 0, 0, 7}, {0xA0, 0x21, 0, 0, 7}, {0xA1, 0x21, 1, 0, 7},
        {0xA1, 0x21, 0, 1, 7}, {0xA1, 0x21, 0, 0, 0}, {0xA1, 0x21, 0, 0, 6},
        {0xA1, 0x21, 0, 0, 8}, {0xA1, 0x21, 0, 0, 0x107},
        {0xA1, 0x22, 0, 0, 0}, {0x20, 0x22, 0, 0, 0}, {0x21, 0x22, 0, 1, 0},
        {0x21, 0x22, 0, 0, 1}, {0x21, 0x22, 4, 0, 0}, {0x21, 0x22, 0x103, 0, 0},
        {0x21, 0x23, 0, 0, 0}, // SEND_BREAKは宣言していない。
        {0x21, 0xFF, 0, 0, 0},
    };
    configure();
    set_coding(coding_9600);
    set_control_lines(3);
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        SCOPED_TRACE(i);
        setup(cases[i].type, cases[i].request, cases[i].value, cases[i].index, cases[i].length);
        assert_stall();
        in();
        EXPECT_EQ(usb_cdc_get_control_line_state(), 3);
        get_coding(coding_9600);
    }
}

TEST_F(CdcTest, NotificationBackpressure) {
    configure();
    usb_cdc_poll();
    assert_notification(0);
    usb_cdc_set_serial_state(2);
    usb_cdc_set_serial_state(0x42); // DSR + overrunイベント。
    usb_cdc_set_serial_state(1); // 最新のレベルはDCDのみ。イベントは残す。
    usb_cdc_poll();
    assert_notification(0); // 送信中のDMA内容は変更しない。
    transfer(UIS_TOKEN_IN | bUIS_IS_NAK | 1, 0);
    usb_cdc_poll();
    assert_notification(0);
    notification_complete();
    usb_cdc_poll();
    assert_notification(0x41);
    EXPECT_TRUE(UEP1_CTRL & bUEP_T_TOG);

    usb_cdc_set_serial_state(0x21); // 送信予約後の新しいparityイベントを保持。
    usb_cdc_poll();
    assert_notification(0x41);
    notification_complete();
    usb_cdc_poll();
    assert_notification(0x21);
    notification_complete();
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0); // 消費済みイベントを再通知しない。
    usb_cdc_set_serial_state(1);
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0); // 同じレベルのみの更新では通知しない。
    usb_cdc_set_serial_state(0x21);
    usb_cdc_poll();
    assert_notification(0x21); // 同じ種類の新しいイベントは再通知する。
    notification_complete();
    usb_cdc_set_serial_state(0xFF);
    usb_cdc_poll();
    assert_notification(0x7F); // 予約ビットは通知しない。
}

TEST_F(CdcTest, IrqStateAndResetPending) {
    configure();
    IE_USB = 0;
    usb_cdc_set_serial_state(2);
    EXPECT_EQ(IE_USB, 0);
    usb_cdc_poll();
    EXPECT_EQ(IE_USB, 0);
    assert_notification(2);
    IE_USB = 1;
    usb_cdc_set_serial_state(1);
    usb_cdc_poll();
    EXPECT_EQ(IE_USB, 1);
    assert_notification(2);
    notification_complete();

    UIF_BUS_RST = 1;
    usb_cdc_set_serial_state(0x43);
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
    EXPECT_EQ(IE_USB, 1);
    bus_reset();
    usb_cdc_poll();
    EXPECT_EQ(UEP1_T_LEN, 0);
    set_configuration(1);
    usb_cdc_poll();
    assert_notification(0); // 旧セッションの状態・イベントは持ち越さない。
}

TEST_F(CdcTest, ReconfigurationAndReset) {
    for (unsigned reset_kind = 0; reset_kind < 3; reset_kind++) {
        SCOPED_TRACE(reset_kind);
        configure();
        set_coding(coding_9600);
        set_control_lines(3);
        usb_cdc_set_serial_state(0x40);
        usb_cdc_poll();
        assert_notification(0x40);

        if (reset_kind == 0) {
            bus_reset();
        } else if (reset_kind == 1) {
            set_configuration(0);
            EXPECT_EQ(UEP4_1_MOD, 0);
            EXPECT_EQ(UEP2_3_MOD, 0);
            EXPECT_EQ(usb_cdc_get_control_line_state(), 0);
        } else {
            set_configuration(1); // 同じConfigurationの再設定も初期化する。
        }
        usb_cdc_poll();
        if (reset_kind < 2) {
            EXPECT_EQ(UEP1_T_LEN, 0);
            setup(0xA1, 0x21, 0, 0, 7);
            assert_stall();
            usb_cdc_set_serial_state(0x7F); // 未構成中の更新は持ち越さない。
            set_configuration(1);
        }
        get_coding(default_coding);
        EXPECT_EQ(usb_cdc_get_control_line_state(), 0);
        usb_cdc_poll();
        assert_notification(0);
        EXPECT_FALSE((UEP1_CTRL & bUEP_T_TOG));
    }

    configure();
    set_coding(coding_9600);
    set_control_lines(3);
    setup(0x00, 0x09, 0, 0, 0);
    get_coding(coding_9600); // 構成解除自体がStatus前に中断された場合。
    EXPECT_EQ(usb_device_get_configuration(), 1);
    EXPECT_EQ(usb_cdc_get_control_line_state(), 3);
    setup(0x00, 0x09, 2, 0, 0);
    assert_stall(); // 未定義Configurationでクラス状態を初期化しない。
    EXPECT_EQ(usb_device_get_configuration(), 1);
    get_coding(coding_9600);

    begin_set_coding(default_coding);
    bus_reset();
    set_configuration(1);
    get_coding(default_coding);
    setup(0x21, 0x22, 3, 0, 0);
    bus_reset();
    set_configuration(1);
    EXPECT_EQ(usb_cdc_get_control_line_state(), 0);
}
