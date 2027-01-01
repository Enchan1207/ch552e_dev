#include <gtest/gtest.h>

#include <string.h>

extern "C" {
#include <hardware/usb/usb.h>

#include "hardware/usb/device.h"
#include "hardware/usb/ep0/ep0.h"
#include "hardware/usb/ep0/internal.h"
}

// EP0内部ヘッダのマクロをC++標準ライブラリへ持ち込まない。
#undef min
#undef max

extern "C" {

volatile uint8_t UEP0_CTRL, UEP0_T_LEN, USB_RX_LEN, USB_INT_ST, USB_DEV_AD, P1_4;
volatile uint8_t UIF_BUS_RST, UIF_TRANSFER, UIF_SUSPEND;
volatile uint16_t UEP0_DMA;

static usb_control_response_t response;
static uint8_t response_length;
static bool accept_out;
static unsigned setups, outs, completed, aborted, logged;
static unsigned configuration_changes, aborts_at_configuration;
static uint8_t last_configuration;
static uint8_t candidate, committed;
static usb_setup_packet_t last_setup;
static usb_setup_packet_t observed_setup;

usb_control_response_t usb_control_setup(
    const usb_setup_packet_t* packet, uint8_t* buffer, uint8_t* length) {
    setups++;
    last_setup = *packet;
    *length = response_length;
    if (response == USB_CONTROL_IN) {
        for (uint8_t i = 0; i < response_length && i < USB_CONTROL_MAX_DATA_SIZE; i++) {
            buffer[i] = i;
        }
    }
    candidate = (uint8_t)packet->wValue;
    return response;
}

bool usb_control_out(const uint8_t* buffer, uint8_t length) {
    outs++;
    EXPECT_EQ(length, response_length);
    candidate = buffer[0];
    return accept_out;
}

void usb_control_complete(bool success) {
    if (success) {
        completed++;
        committed = candidate;
    } else {
        aborted++;
    }
    candidate = 0;
}

void usb_setup_observed(const usb_setup_packet_t* packet) {
    observed_setup = *packet;
    logged++;
}

void usb_endpoints_reset(void) {}
void usb_endpoints_configure(void) {}
void usb_endpoint_handle_transfer(uint8_t status) { (void)status; }
void usb_configuration_changed(uint8_t configuration) {
    configuration_changes++;
    last_configuration = configuration;
    aborts_at_configuration = aborted;
}

} // extern "C"

static void reset_fixture(void) {
    usb_ep0_reset();
    usb_device_reset();
    response = USB_CONTROL_STALL;
    response_length = 0;
    accept_out = true;
    setups = outs = completed = aborted = logged = 0;
    configuration_changes = aborts_at_configuration = 0;
    candidate = committed = 0;
    P1_4 = UIF_BUS_RST = UIF_TRANSFER = UIF_SUSPEND = 0;
}

/* 実際のISR経由で、トークン・同期状態とDMAの8バイトを入力する。 */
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

static void assert_response(uint8_t rx, uint8_t tx, uint8_t length) {
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_R_RES), rx);
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_T_RES), tx);
    EXPECT_EQ(UEP0_T_LEN, length);
}

static void assert_stall(void) {
    assert_response(UEP_R_RES_STALL, UEP_T_RES_STALL, 0);
    EXPECT_FALSE(usb_ep0_ctx.control_active);
}

class Ep0Test : public ::testing::Test {
protected:
    void SetUp() override { reset_fixture(); }
};

TEST_F(Ep0Test, SetupObservationIncludesStandardAndRejectedRequests) {
    setup(0x80, 0x06, 0x0100, 0, 18); // GET_DESCRIPTORはクラス要求フックに渡らない。
    EXPECT_EQ(logged, 1);
    EXPECT_EQ(setups, 0);
    EXPECT_EQ(observed_setup.bmRequestType, 0x80);
    EXPECT_EQ(observed_setup.bRequest, 0x06);
    EXPECT_EQ(observed_setup.wLength, 18);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 18);

    setup(0x41, 0xFE, 0x1234, 0x5678, 0); // 未対応のベンダー要求も観測する。
    EXPECT_EQ(logged, 2);
    EXPECT_EQ(setups, 1);
    EXPECT_EQ(observed_setup.bRequest, 0xFE);
    EXPECT_EQ(observed_setup.wValue, 0x1234);
    EXPECT_EQ(observed_setup.wIndex, 0x5678);
    assert_stall();

    transfer(UIS_TOKEN_SETUP, 7); // 不正長では観測しない。
    EXPECT_EQ(logged, 2);
    EXPECT_EQ(setups, 1);
    assert_stall();
}

TEST_F(Ep0Test, StatusAndDispatch) {
    response = USB_CONTROL_STATUS;
    setup(0x41, 0x91, 0x1234, 0x5678, 0);
    EXPECT_EQ(setups, 1);
    EXPECT_EQ(logged, 1);
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(last_setup.wValue, 0x1234);
    EXPECT_EQ(last_setup.wIndex, 0x5678);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 0);
    EXPECT_TRUE(UEP0_CTRL & bUEP_T_TOG);
    transfer(UIS_TOKEN_IN | bUIS_IS_NAK, 0);
    EXPECT_EQ(completed, 0);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(aborted, 0);
    EXPECT_EQ(committed, 0x34);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 0);
    in();
    EXPECT_EQ(completed, 1);

    // wLength=0なら方向ビットにかかわらずStatus IN。
    setup(0xA1, 0x91, 0, 0, 0);
    in();
    EXPECT_EQ(completed, 2);

    // 未対応の標準要求・予約タイプはフックへ渡さない。
    setup(0x01, 0x91, 0, 0, 0);
    assert_stall();
    setup(0x61, 0x91, 0, 0, 0);
    assert_stall();
    EXPECT_EQ(setups, 2);
    EXPECT_EQ(aborted, 0);
}

TEST_F(Ep0Test, InData) {
    const struct { uint8_t available; uint16_t requested; uint8_t sent; bool zlp; } cases[] = {
        {7, 7, 7, false}, {7, 4, 4, false}, {7, 255, 7, false},
        {0, 7, 0, false}, {64, 64, 64, false}, {64, 65, 64, true}, {64, 0x100, 64, true},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        SCOPED_TRACE(i);
        reset_fixture();
        response = USB_CONTROL_IN;
        response_length = cases[i].available;
        setup(0xC0, 0x92, 0, 0, cases[i].requested);
        EXPECT_EQ(last_setup.wLength, cases[i].requested);
        assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, cases[i].sent);
        EXPECT_TRUE(UEP0_CTRL & bUEP_T_TOG);
        for (uint8_t j = 0; j < cases[i].sent; j++) {
            EXPECT_EQ(ep0_buffer[j], j);
        }
        in();
        EXPECT_EQ(completed, 0);
        if (cases[i].zlp) {
            assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 0);
            EXPECT_FALSE((UEP0_CTRL & bUEP_T_TOG));
            in();
        }
        assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);
        EXPECT_TRUE(UEP0_CTRL & bUEP_R_TOG);
        transfer(UIS_TOKEN_OUT, 0); // DATA同期不一致は完了させない。
        EXPECT_EQ(completed, 0);
        out(0);
        EXPECT_EQ(completed, 1);
        EXPECT_EQ(aborted, 0);
        out(0);
        EXPECT_EQ(completed, 1);
    }
}

TEST_F(Ep0Test, ControlStatusReplay) {
    response = USB_CONTROL_OUT;
    response_length = 7;
    setup(0x21, 0x93, 0, 0, 7);
    ep0_buffer[0] = 0x55;
    out(7);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(committed, 0x55);

    // 実機で観測したStatus IN後のDATA1再送と、続くStatusの再取得。
    transfer(UIS_TOKEN_OUT, 7);
    EXPECT_EQ(outs, 1);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 0);
    EXPECT_TRUE(UEP0_CTRL & bUEP_T_TOG);
    in();
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(aborted, 0);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 0);

    // 新しいSETUPでは古いStatusの再送を終了する。
    setup(0x21, 0x93, 0, 0, 7);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);
    EXPECT_TRUE(usb_ep0_ctx.control_active);
    EXPECT_EQ(aborted, 0);

    // 同期した追加DATA0は完了後でも受理せず、設定も再適用しない。
    out(7);
    in();
    out(1);
    assert_stall();
    EXPECT_EQ(outs, 2);
    EXPECT_EQ(completed, 2);
    EXPECT_EQ(aborted, 0);
}

TEST_F(Ep0Test, ControlStatusReplayReset) {
    response = USB_CONTROL_STATUS;
    setup(0x41, 0x91, 0x1234, 0, 0);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_TRUE(UEP0_CTRL & bUEP_R_TOG);
    EXPECT_TRUE(UEP0_CTRL & bUEP_T_TOG);
    in();
    EXPECT_EQ(completed, 1);

    UIF_BUS_RST = 1;
    __isr_INT_NO_USB();
    assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);
    EXPECT_FALSE(usb_ep0_ctx.control_active);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(aborted, 0);
}

TEST_F(Ep0Test, OutData) {
    response = USB_CONTROL_OUT;
    response_length = 7;
    setup(0x21, 0x93, 0, 0, 7);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);
    EXPECT_TRUE(UEP0_CTRL & bUEP_R_TOG);
    ep0_buffer[0] = 0x55;
    transfer(UIS_TOKEN_OUT, 7);
    EXPECT_EQ(outs, 0);
    transfer(UIS_TOKEN_OUT | bUIS_TOG_OK | bUIS_IS_NAK, 7);
    EXPECT_EQ(outs, 0);
    out(7);
    EXPECT_EQ(outs, 1);
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(committed, 0);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_ACK, 0);
    EXPECT_TRUE(UEP0_CTRL & bUEP_T_TOG);
    transfer(UIS_TOKEN_OUT, 7); // DATA同期不一致の再送でフックを再実行しない。
    EXPECT_EQ(outs, 1);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(committed, 0x55);
    EXPECT_EQ(aborted, 0);

    reset_fixture();
    response = USB_CONTROL_OUT;
    response_length = 64;
    setup(0x40, 0x94, 0, 0, 64);
    memset(ep0_buffer, 0x66, 64);
    out(64);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(committed, 0x66);
}

TEST_F(Ep0Test, Rejections) {
    const struct { usb_control_response_t action; uint8_t type, size; uint16_t length; } cases[] = {
        {USB_CONTROL_STATUS, 0x21, 0, 1},
        {USB_CONTROL_IN, 0x21, 7, 7}, {USB_CONTROL_IN, 0xA1, 7, 0},
        {USB_CONTROL_IN, 0xA1, 65, 65},
        {USB_CONTROL_OUT, 0xA1, 7, 7}, {USB_CONTROL_OUT, 0x21, 0, 0},
        {USB_CONTROL_OUT, 0x21, 7, 6}, {USB_CONTROL_OUT, 0x21, 65, 65},
        {USB_CONTROL_OUT, 0x21, 7, 0x107}, {(usb_control_response_t)99, 0x21, 0, 0},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        SCOPED_TRACE(i);
        reset_fixture();
        response = cases[i].action;
        response_length = cases[i].size;
        setup(cases[i].type, 0x95, 0, 0, cases[i].length);
        assert_stall();
        EXPECT_EQ(completed, 0);
        EXPECT_EQ(aborted, 1);
    }

    reset_fixture();
    setup(0x21, 0x95, 0, 0, 0);
    assert_stall();
    EXPECT_EQ(aborted, 0); // フック自身が拒否した要求には完了通知なし。

    for (uint8_t bad_length = 0; bad_length <= 8; bad_length++) {
        SCOPED_TRACE(bad_length);
        if (bad_length == 7) { continue; }
        reset_fixture();
        response = USB_CONTROL_OUT;
        response_length = 7;
        setup(0x21, 0x95, 0, 0, 7);
        out(bad_length);
        assert_stall();
        EXPECT_EQ(outs, 0);
        EXPECT_EQ(aborted, 1);
    }

    reset_fixture();
    response = USB_CONTROL_OUT;
    response_length = 7;
    accept_out = false;
    setup(0x21, 0x95, 0, 0, 7);
    out(7);
    assert_stall();
    EXPECT_EQ(outs, 1);
    EXPECT_EQ(aborted, 1);
    EXPECT_EQ(committed, 0);

    reset_fixture();
    response = USB_CONTROL_IN;
    response_length = 7;
    setup(0xA1, 0x95, 0, 0, 7);
    in();
    out(1); // Status OUTはZLPでなければ拒否。
    assert_stall();
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(aborted, 1);
}

static void prepare_pending(unsigned stage) {
    reset_fixture();
    response = stage < 2 ? USB_CONTROL_OUT : USB_CONTROL_IN;
    response_length = stage == 4 ? 64 : 7;
    setup(stage < 2 ? 0x21 : 0xA1, 0x96, 0x44, 0, stage == 4 ? 65 : 7);
    if (stage == 1) { out(7); }
    if (stage >= 3) { in(); }
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(aborted, 0);
}

TEST_F(Ep0Test, AbortAndRecovery) {
    for (unsigned stage = 0; stage < 5; stage++) {
        SCOPED_TRACE(stage);
        prepare_pending(stage);
        response = USB_CONTROL_STATUS;
        setup(0x40, 0x97, 0x88, 0, 0);
        EXPECT_EQ(aborted, 1);
        EXPECT_EQ(completed, 0);
        EXPECT_EQ(candidate, 0x88);
        in();
        EXPECT_EQ(completed, 1);
        EXPECT_EQ(committed, 0x88);

        prepare_pending(stage);
        UIF_BUS_RST = 1;
        UIF_TRANSFER = 1; // リセットと同時に来た古い転送を処理しない。
        USB_INT_ST = UIS_TOKEN_IN;
        __isr_INT_NO_USB();
        EXPECT_EQ(aborted, 1);
        EXPECT_EQ(completed, 0);
        EXPECT_EQ(committed, 0);
        EXPECT_EQ(configuration_changes, 1);
        EXPECT_EQ(last_configuration, 0);
        EXPECT_EQ(aborts_at_configuration, 1);
        EXPECT_EQ(UIF_BUS_RST, 0);
        EXPECT_EQ(UIF_TRANSFER, 0);
        usb_ep0_reset();
        EXPECT_EQ(aborted, 1);
    }

    prepare_pending(1);
    transfer(UIS_TOKEN_SETUP, 7); // 不正SETUPも古い要求を中断する。
    assert_stall();
    EXPECT_EQ(aborted, 1);
    in();
    EXPECT_EQ(completed, 0);
    response = USB_CONTROL_STATUS;
    setup(0x40, 0x98, 0, 0, 0);
    in();
    EXPECT_EQ(completed, 1);
    EXPECT_EQ(aborted, 1);

    prepare_pending(1);
    setup(0x00, 0x05, 23, 0, 0); // 標準要求への切替も中断する。
    EXPECT_EQ(aborted, 1);
    in();
    EXPECT_EQ(USB_DEV_AD, 23);
    EXPECT_EQ(completed, 0);

    prepare_pending(1);
    response = USB_CONTROL_STALL;
    setup(0x21, 0x99, 0, 0, 0);
    assert_stall();
    EXPECT_EQ(aborted, 1);
    EXPECT_EQ(completed, 0);
    in();
    EXPECT_EQ(aborted, 1);
    EXPECT_EQ(completed, 0);

    reset_fixture();
    setup(0x00, 0x05, 23, 0, 0);
    setup(0x21, 0x99, 0, 0, 0); // 拒否された新要求の後に古いアドレス候補を確定しない。
    assert_stall();
    in();
    EXPECT_EQ(USB_DEV_AD, 0);
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(aborted, 0);
}

TEST_F(Ep0Test, StandardRequests) {
    setup(0x00, 0x05, 17, 0, 0);
    EXPECT_EQ(USB_DEV_AD, 0);
    in();
    EXPECT_EQ(USB_DEV_AD, 17);

    setup(0x00, 0x09, 1, 0, 0);
    EXPECT_EQ(usb_device_get_configuration(), 0);
    EXPECT_EQ(configuration_changes, 0);
    in();
    EXPECT_EQ(usb_device_get_configuration(), 1);
    EXPECT_EQ(configuration_changes, 1);
    EXPECT_EQ(last_configuration, 1);

    setup(0x80, 0x06, 0x0100, 0, 18);
    EXPECT_EQ(UEP0_T_LEN, 18);
    EXPECT_EQ(ep0_buffer[1], USB_DESCRIPTOR_TYPE_DEVICE);
    in();
    out(0);

    uint8_t configuration[75];
    setup(0x80, 0x06, 0x0200, 0, 255);
    EXPECT_EQ(UEP0_T_LEN, 64);
    memcpy(configuration, ep0_buffer, 64);
    in();
    EXPECT_EQ(UEP0_T_LEN, 11);
    memcpy(configuration + 64, ep0_buffer, 11);
    in();
    out(0);
    EXPECT_EQ(configuration[1], USB_DESCRIPTOR_TYPE_CONFIGURATION);
    EXPECT_EQ(configuration[2], 75);
    unsigned offset = 0, count = 0;
    while (offset < sizeof(configuration)) {
        ASSERT_GE(configuration[offset], 2);
        offset += configuration[offset];
        count++;
    }
    EXPECT_EQ(offset, sizeof(configuration));
    EXPECT_EQ(count, 11);
    EXPECT_EQ(setups, 0);
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(aborted, 0);
}

TEST_F(Ep0Test, LastDataAckLoss) {
    const struct { uint8_t available; uint16_t requested; bool acknowledge_data; } cases[] = {
        {7, 7, false}, {64, 64, false}, {64, 65, true},
    };
    for (unsigned i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        SCOPED_TRACE(i);
        reset_fixture();
        response = USB_CONTROL_IN;
        response_length = cases[i].available;
        setup(0xA1, 0x92, 0, 0, cases[i].requested);
        if (cases[i].acknowledge_data) { in(); }
        // 最終データ/ZLPのACKが届かず、IN完了割り込みなしでStatus OUTが来る。
        out(0);
        EXPECT_EQ(completed, 1);
        EXPECT_EQ(aborted, 0);
        assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);
    }

    reset_fixture();
    setup(0x80, 0x06, 0x0100, 0, 18);
    out(0);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);
    setup(0x80, 0x06, 0x0200, 0, 255);
    in(); // 次の11バイトを準備し、そのACKは届かない。
    out(0);
    assert_response(UEP_R_RES_ACK, UEP_T_RES_NAK, 0);

    reset_fixture();
    response = USB_CONTROL_OUT;
    response_length = 7;
    setup(0x21, 0x93, 0, 0, 7);
    out(7);
    // OUTのACKが失われた場合はDATA1を再送する。受信側はDATA0を期待し、ACKして捨てる。
    EXPECT_EQ((UEP0_CTRL & MASK_UEP_R_RES), UEP_R_RES_ACK);
    EXPECT_FALSE((UEP0_CTRL & bUEP_R_TOG));
    transfer(UIS_TOKEN_OUT, 7);
    EXPECT_EQ(outs, 1);
    EXPECT_EQ(completed, 0);
    EXPECT_EQ(aborted, 0);
    in();
    EXPECT_EQ(completed, 1);

    setup(0x21, 0x93, 0, 0, 7);
    out(7);
    out(1); // 同期した新しいDATA0は要求長超過なので拒否する。
    assert_stall();
    EXPECT_EQ(aborted, 1);
    EXPECT_EQ(completed, 1);
}

static_assert(sizeof(usb_setup_packet_t) == 8, "SETUP must be 8 bytes");
