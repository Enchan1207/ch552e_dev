# EP0のクラス・ベンダー要求

USB共通層は制御転送の進行を管理し、要求番号・対象Interface・データ形式は
アプリ側のフックで解釈する。共通層にCDC固有の状態や要求番号は持たせない。

## 対応範囲

- データなし要求（Status IN）
- 最大64バイトのデータIN（必要なら終端ZLP、続いてStatus OUT）
- 1〜64バイトのデータOUT（受信内容の検証後、Status IN）

クラス要求とベンダー要求だけをフックへ渡す。
未対応の標準要求と予約タイプはSTALLする。
既存のDevice/Configuration Descriptor送信、SET_ADDRESS、SET_CONFIGURATIONは
引き続き共通層で処理し、フックには渡さない。Configuration Descriptorの複数パケット送信も維持する。

## フック

型は`include/hardware/usb/control.h`、宣言は`include/hardware/usb/hooks.h`に置く。
`examples/usb_cdc_echo/usb_cdc.c`がアプリ側のフックを実装し、CDCの要求を処理する。
USB共通層はその要求番号やデータ形式に依存しない。

### SETUPの観測

`usb_setup_observed(packet)`は、8バイトのSETUPを受信した時にUSB ISR内で呼ばれる。
標準・クラス・ベンダー・未対応要求を含め、要求の検証・処理前に一度呼ぶ。
不正な長さのSETUPでは呼ばない。観測フックは要求の受理・拒否を変更しない。
全実装例で定義し、観測不要の場合は空の関数にする。
ポインタは呼び出し中のみ有効なので、記録する場合はコピーする。
待機、パケットやEPレジスタの変更、USB APIへの再入は行わない。

エコー例は`setup_fifo.c`がこのフックからFIFOへ記録し、mainがUART1へ出力する。
FIFOの固定RAM配置とログ用の待機処理はエコー例内で管理する。
UART中継例は通信データへログを混ぜないよう、空の観測フックを定義する。
USB共通層はFIFOに依存しない。

### クラス・ベンダー要求の処理

| フック | 責務 |
| --- | --- |
| `usb_control_setup(packet, buffer, length)` | 要求を検証し、応答方法とデータ長を返す。INデータはbufferへ格納する |
| `usb_control_out(buffer, length)` | OUTデータを検証し、必要な候補値を保存する。falseならSTALLする |
| `usb_control_complete(success)` | trueなら候補値を確定し、falseなら破棄する |

SETUPで返す応答方法は以下のとおり。

| 戻り値 | 条件 | lengthの意味 |
| --- | --- | --- |
| `USB_CONTROL_STALL` | 未対応・不正要求 | 使用しない |
| `USB_CONTROL_STATUS` | wLength=0。方向ビットは無視する | 使用しない |
| `USB_CONTROL_IN` | D2H、wLength>0 | 応答データ長（0〜64）。実送信長はwLengthで切り詰める |
| `USB_CONTROL_OUT` | H2D、wLengthがlengthと一致 | 受信するデータ長（1〜64） |

64バイトのINデータを返し、ホストのwLengthがそれより大きい場合は、
共通層がDATA0の終端ZLPを追加する。wLengthに達した場合は追加しない。
OUTは要求した長さと一致する1パケットを受け取る。短いパケットや長すぎるパケットはSTALLする。
NAKやOUTのDATA同期不一致では状態を進めず、フックも呼ばない。

制御INではデータ送信中もStatus OUTを受理する。最後のデータ/ZLPへのACKが失われた場合、
ホストからのStatus OUTをデータ受信成功の確認として扱う（USB 2.0 §8.5.3.3）。
制御OUTではStatus IN待ちの間も受信ACKを有効にし、最後のDATA1の再送を
DATA同期不一致として捨てる。同期した追加データは要求長超過としてSTALLする。
Status INの完了通知後も、次のSETUPまでDATA1 ZLPの送信予約とOUTの同期ビットを保持する。
完了通知済みの専用状態でStatusの再取得に応じ、OUT再送で設定を二重適用しない。
この状態では完了フックを再実行せず、新しいSETUPまたはバスリセットで解除する。

## 候補値と転送の寿命

フックは同期的に呼び出す。通常はUSB ISR内で動作し、USB初期化時にも中断通知が起こり得る。
待機、USB APIへの再入、EP0レジスタの直接操作は行わない。

packet、buffer、lengthポインタはフック呼び出し中だけ有効とする。
bufferはEP0の共用DMA領域であり、書き込み上限は64バイト。
共通層はフックが返す長さを検証するが、フック自身による範囲外書き込みは防げない。

後で必要な要求番号・設定候補は、アプリ側の専用領域へコピーする。
新しいSETUPがDMA領域を上書きするため、中断通知で以前のデータを読み直してはいけない。
USB共通層に要求の意味を持たせず、アプリ側で現在の要求を1件管理する。

SETUPフックがSTALL以外を返した要求には、完了・中断を一度だけ通知する。

- データなし・OUT要求はStatus IN送信完了で`success=true`。
- IN要求はDATA1のStatus OUT ZLPを受信して`success=true`。
- 新しいSETUP、バスリセット、不正な長さ・応答方法、OUT検証失敗では`success=false`。
- SETUPフック自身がSTALLを返した要求と標準要求には通知しない。

SETUPやOUT受信時に設定を確定すると、途中で中断された要求がアプリの状態に残る。
設定の変更は候補として保持し、`usb_control_complete(true)`で確定する。
後続の標準要求へ切り替わった場合も、古いフック要求の候補値は破棄する。

バスリセットは進行中の要求を中断するが、確定済みのクラス状態を初期化する機能は
このフックの役割に含めない。確定済み状態の初期化は別の
`usb_configuration_changed(configuration)`フックで扱う。
初期化・バスリセットでは0、SET_CONFIGURATIONのStatus完了後は確定値を渡す。
同じ値の再設定も対象とし、EP1-4を再構成・無効化した後に通知する。
バスリセットでは、EP0要求の中断通知を先に行い、その後に構成解除を通知する。

## 検証

`tests/ep0_test.cpp`は共通層の実装と実際のディスクリプタを使い、
USB ISRにトークン・DMA内容・同期状態を入力する。
テスト側のフックはクラス・ベンダー要求を受け、CDCのデータ形式に依存しない。

データIN/OUT、Status完了、切り詰めと終端ZLP、NAK・再送、不正要求、
各ステージでのSETUP中断・バスリセット、最終データのACK消失時の進行、
STALLからの復帰、既存の標準要求を確認する。
実際のSIE・DMA・ホストOSとの通信は実機で別途確認する必要がある。

制御転送の基準は[USB 2.0仕様](https://eater.net/downloads/usb_20.pdf)の§8.5.3、§9.3とする。
