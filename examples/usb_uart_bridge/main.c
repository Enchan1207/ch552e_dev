#include <ch552e/interrupt.h>
#include <ch552e/io.h>
#include <stdint.h>

#include "bit_util.h"
#include "hardware/usb/usb.h"
#include "hardware/uart1.h"
#include "usb_cdc.h"

int main(void) {
    irq_disable();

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
    usb_init();

    irq_enable();

    while (1) {
        usb_cdc_poll();
        usb_cdc_bridge_poll();
    }
}
