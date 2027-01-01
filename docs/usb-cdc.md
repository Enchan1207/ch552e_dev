# CDC ACMの制御と状態通知

今回の範囲は、UARTに接続せずにCDC ACMのポートを開閉し、通信設定と状態通知を扱うこと。
UART1は引き続きログ出力に使い、Bulkデータの中継・ループバックは実装しない。

## 構成と要求

`src/usb_cdc.c`がアプリ側の制御要求フックと状態を実装する。
Configuration値・Interface番号・通知EP番号は`src/usb_cdc.h`で共有する。
USB共通層はCDC固有の要求番号・状態を扱わない。

Configuration 1が確定している間だけ、制御Interface 0宛ての次の要求を受理する。

| 要求 | bmRequestType | bRequest | wValue | wLength |
| --- | --- | --- | --- | --- |
| SET_LINE_CODING | 0x21 | 0x20 | 0 | 7 |
| GET_LINE_CODING | 0xA1 | 0x21 | 0 | 7 |
| SET_CONTROL_LINE_STATE | 0x21 | 0x22 | DTR/RTSの2ビット | 0 |

wIndexは16bit全体が0であることを確認する。方向・受信対象・長さ・予約ビットが
不正な要求と未対応要求はSTALLする。`SEND_BREAK`はCapabilityで宣言しておらず未対応。

Line Codingは32bitのビットレートと、ストップビット・パリティ・データビットの計7バイト。
明示的にリトルエンディアンで符号化し、構造体のpaddingには依存しない。
ストップビットは0〜2、パリティは0〜4、データビットは5〜8または16を受理する。
UART未適用のため、ビットレートは0を含む32bit値をそのまま保持し、UART由来の制限を加えない。

SET要求は候補値を保存し、Status IN完了時に確定する。
新しいSETUP・不正転送・バスリセットで中断された候補は破棄する。
GET要求は確定済みのLine Codingを返す。DTR/RTSは
`usb_cdc_get_control_line_state()`でmainループから読み出せる。

## SERIAL_STATE

構成完了時は未openとして、DCD/DSRをともにOFF（0x0000）で初回通知する。
ホストのSET_CONTROL_LINE_STATEがStatus完了で確定した時、DTRがONなら
DCD/DSRをともにON（0x0003）、OFFならともにOFF（0x0000）へ変更して通知する。
これはUART未接続の仮想ポートとしての方針であり、実UARTの入力信号ではない。
同じDTR値の再要求、RTSだけの変更、中断された要求では通知を追加しない。

EP1 INへ次の10バイトを送信する。EP1の最大パケット長は16バイト。

```text
A1 20 00 00 00 00 02 00 SS 00
```

SSはDCD・DSR・BREAK・RING・Framing・Parity・Overrunの下位7ビットで、予約ビットは0。
`usb_cdc_set_serial_state(state)`をmainから呼ぶと、DCD/DSRは現在のレベルとして保持する。
他のビットはイベントとしてラッチし、次の通知の送信予約が成功した時点で消費する。
同じイベントが新たに発生した場合は、再度通知する。

`usb_cdc_poll()`をmainループから呼び、通知が保留されていてEP1が空いた場合だけ送信を予約する。
送信中のDMAバッファは書き換えない。その間の更新は、最新のDCD/DSRとイベントのORへまとめて
次の通知で送る。ただし、DTRのOFFによる通知は、すぐ再openされても
ONで上書きせず、OFF→ONの順で送る。固定の待ち時間は追加しない。
DCD/DSRが変わらず新しいイベントもない場合は通知しない。

mainからの状態更新・送信予約はIE_USBを保存してUSB割り込みを禁止し、処理後に復元する。
バスリセット待ち・未構成時には新しい状態更新と送信を行わない。

## リセット・再構成

初期化、バスリセット、Configuration 0、同じConfigurationを含む再設定では、
CDC状態を初期値に戻す。Line Codingは115200・8N1、DTR/RTSは0とする。
DCD/DSRもOFFへ戻し、古い通知の予約・イベントを持ち越さない。構成解除時は通知せず、
Configuration 1の確定後に新しい初回通知を予約する。

USB共通層の`usb_configuration_changed()`を使用し、EP設定フックにはクラス状態管理を混在させない。

## 検証

`tests/cdc_test.cpp`は実際のCDCフック、EP0、EP1転送処理、ディスクリプタをリンクする。
設定の読み戻し、32bit値の符号化、不正要求・形式、Status前の中断、通知の10バイト、
送信中の更新・イベント保持、割り込み状態の復元、未構成時・再構成時の動作を確認する。
DTRの開閉・再open、Status前の中断、送信中のOFF→ON、リセット時の保留破棄も確認する。
共通EP0のテストでは、制御INの最終ACKが失われてもStatus OUTで完了できることと、
制御OUTの再送で設定を二重適用しないことも確認する。
ホスト側ではUSB上の構造体だけをバイト境界で配置し、内部ポインタの配置はホストABIに従う。

実機では次を別途確認する。ホストテストの成功だけではUSB接続の動作確認にはならない。

1. 実機向けビルドをDFUモードで書き込み、通常起動してCDCポートの出現を確認する。
2. ポート開閉・9600/115200への設定変更・DTR/RTS操作がエラーなく完了することを確認する。
3. EP1通知をホストが受信し、DCD/DSRがassertされることを確認する。
4. 抜き差し・再起動後にもポートを再度開けることを確認する。

macOS/Linuxのポート開閉確認は、対象ポートを指定して次のスクリプトでも行える。
スクリプトはポート設定を変更するが、Bulkデータは送信しない。

```sh
uv run --with pyserial tools/cdc_smoke.py /dev/cu.usbmodemXXXX
```

このスクリプトはホストOS経由の動作確認であり、GET_LINE_CODINGのUSB読み戻しや
通知のバイト列検証までは行わない。必要に応じてUSBキャプチャと照合する。
UART中継が未実装なので、大きなデータ書き込みやエコー受信は今回の確認項目に含めない。

要求・通知形式の基準は[CDC PSTN仕様 Rev.1.2](https://gzuliani.github.io/arduino/files/arduino-android-usb/PSTN120.pdf)の
§6.3.10〜12、§6.5.4とする。

## macOSでの確認結果

診断版の実機試験では、5回の開閉すべてでopen後のDCD/DSRのONを取得できた。
close時にはOFF通知のIN完了をデバイス側で確認した。
ただし、ポートを開いたままDTRをOFFにした追加試験では、3回とも
macOSのTIOCMGETは1秒後もDCD/DSRをONとして返した。
ホスト側での通知受信は直接確認しておらず、OFFの反映は未解決とする。
診断ログ・送信完了カウンタ・比較試験用のビルドオプションは通常版に含めない。
