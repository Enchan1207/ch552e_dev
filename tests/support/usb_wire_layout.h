#ifndef TEST_USB_WIRE_LAYOUT_H
#define TEST_USB_WIRE_LAYOUT_H

#include <stdint.h>

/* USB上の構造体だけをSDCCと同じバイト境界で配置する。
 * ホストのポインタを含む内部構造体には、ホスト本来のアラインメントを使う。 */
#pragma pack(push, 1)
#include <hardware/usb/descriptor.h>
#include <hardware/usb/cdc.h>
#pragma pack(pop)

#endif
