# 使用方法

このドキュメントでは、HEXファイルの準備、書き込み操作、画面表示、エラー対処を説明します。

## 1. 初回セットアップ

初回のみPCを使用します。

1. PicoのBOOTSELボタンを押しながらPCへ接続します。
2. USBマスストレージとして認識されたPicoへ、以下をコピーします。

   `build/pico_standalone_updi_programmer.uf2`

3. PicoをPCから取り外します。
4. USB OTGアダプタと外部5V電源を接続します。

UF2のビルド方法は[DEVELOPMENT.md](DEVELOPMENT.md)を参照してください。配線は[HARDWARE.md](HARDWARE.md)を参照してください。

## 2. microSDとHEXファイル

ATtiny1604用にコンパイルした `.hex` ファイルを、microSDカードの **ルート** または **`attiny/` ディレクトリ** に配置します。

```text
/
├── game.hex
├── clock.hex
└── attiny/
    ├── asteroids.hex
    └── invaders.hex
```

`attiny/` が存在しない場合は、ルートだけを検索します。`attiny/` 内のファイルは `attiny/ファイル名.hex` というパス付きで表示されます。

### 対応条件

- FAT32を推奨
- ルートと `attiny/` の直接配下を検索
- 拡張子 `.hex` は大文字・小文字を区別しない
- 2つの場所を合わせ、ファイル名順に最大32件を表示
- 1ファイル最大200,000バイト
- Intel HEXのタイプ00（データ）と01（EOF）に対応
- LF、CRLF、行末の空白・タブに対応
- データアドレスは `0x0000`～`0x3FFF` の16KB範囲内
- 全レコードのチェックサムを検証
- ファイル名はASCII文字を推奨

タイプ00と01以外のレコードは `UNSUPPORTED RECORD` になります。BIN、UF2、ATtiny1604以外のターゲット用HEXは使用できません。

## 3. 起動画面

正常時は、まず以下のような画面が表示されます。

```text
PICO UPDI WRITER
OLED OK I2C 0X3C
STARTING USB HOST
```

その後、SDとHEXの状態に応じて以下へ移行します。

| 表示 | 意味 |
|---|---|
| `INSERT MICROSD` | SDをマウントできません |
| `NO HEX FILES` | 対象場所にHEXがありません |
| `SELECT HEX` | HEXを選択できます |

## 4. ファイル選択とUSB状態

PREV / NEXTでHEXを選択します。BACKを押すとSDを再読み込みします。

| 表示 | 意味 |
|---|---|
| `NO CH340` | USBシリアル変換ICを検出していません |
| `CH340 READY` | CH340/CH341を検出しています |

USBの挿抜に応じて表示が自動更新されます。

`CH340 READY` は **CH340/CH341の検出** を意味し、ATtiny1604本体の確認完了ではありません。ATtiny1604のSIBとデバイスIDは、WRITE後に確認します。

## 5. 書き込み操作

1. 書き込むHEXを選択します。
2. WRITEを押し続けます。
3. ボタンを認識すると `KEEP HOLDING WRITE` と表示されます。
4. 1.5秒以上長押しすると処理が開始されます。

処理は以下の順で実行されます。

| 表示 | 処理 |
|---|---|
| `CHECK HEX` | ファイル全体の事前検証 |
| `CHECK CH340` | USBシリアル確認、230400bps・8E2への設定 |
| `CONNECT TARGET` | UPDI初期化、SIB確認、プログラムモード移行、デバイスID確認 |
| `ERASE` | フラッシュ全256ページの消去 |
| `WRITE` | 必要なページへの64バイト単位の書き込み |
| `VERIFY` | 全16KBの読み戻し照合 |

成功すると以下が表示され、ATtiny1604が再起動します。

```text
PASS
WRITE + VERIFY OK
TARGET RUNNING
PC NOT REQUIRED
```

BACKを押すとファイル選択へ戻ります。

## 6. フラッシュ処理の仕様

- 対象：ATtiny1604のみ
- デバイスID：`0x1E9425`
- フラッシュサイズ：16,384バイト
- UPDIマップ上の開始アドレス：`0x8000`
- ページサイズ：64バイト
- ページ数：256
- HEXの未使用領域：`0xFF`
- 書き込み前に全ページを消去
- 全バイトが `0xFF` のページは消去状態を利用して書き込みを省略
- 書き込み後に全16KBを照合
- 照合成功後にプログラムモードを終了してターゲットを再起動

ターゲットの従来のアプリケーションは全て消去されます。EEPROM、ヒューズ、USERROW、ロックビットは変更しません。ロック解除には対応していません。

## 7. 電源を切ってはいけないタイミング

`ERASE`、`WRITE`、`VERIFY` の途中で以下を行わないでください。

- Picoまたはターゲットの電源を切る
- USBケーブルを抜く
- microSDを抜く
- ターゲットをリセットする

書き込み中にBACKを押してもキャンセルできません。

`ERASE` または `WRITE` の後に失敗した場合、従来のファームウェアは残っていないことがあります。電源を切らず、配線を確認して同じHEXを再書き込みしてください。

## 8. エラー対処

| 表示・症状 | 原因と対処 |
|---|---|
| OLEDに何も表示されない | GP4=SDA、GP5=SCL、GND、OLED電源を確認。LEDが100ms間隔で点滅する場合はOLED未検出 |
| `STARTING USB HOST` が残る | USBホスト初期化に失敗している可能性。Picoを再給電して確認 |
| `INSERT MICROSD` | SD配線、FAT32、カード検出GP7、CS=GP6、SPI1配線を確認 |
| `NO HEX FILES` | ルートまたは `attiny/` にHEXがあるか、200,000バイト以下かを確認 |
| `NO CH340` | OTGアダプタ、USBケーブル、VBUS給電、CH340を確認 |
| `KEEP HOLDING WRITE` が出ない | WRITEがGP28とGNDの間に接続されているか確認 |
| `BAD HEX DIGIT` / `BAD CHECKSUM` | HEXが破損していないか確認。正常なLF/CRLF改行は使用可能 |
| `UNSUPPORTED RECORD` | タイプ00と01のみのATtiny1604用HEXを使用 |
| `OVER 16KB FLASH` | HEXのアドレスまたはデータが16KBを超えている |
| `CH340 BREAK ERROR` / `CH340 CONTROL ERROR` | CH340のBREAK制御対応とUSB接続を確認 |
| `UPDI READ TIMEOUT` / `UPDI ACK ERROR` | ターゲット給電、CH340～UPDI配線、共通GND、USBケーブルを確認 |
| `NOT ATTINY1604` | 対象がATtiny1604ではない、またはシグネチャを読み出せない |
| `NVM TIMEOUT` / `NVM WRITE ERROR` | ターゲット電圧と状態を確認して再試行 |
| `VERIFY MISMATCH` | 電源とUPDI接続を保ったまま、同じHEXを再書き込み |

## 9. 制限事項

- ATtiny1604のみに対応
- CH340/CH341のみに対応し、BREAK制御が必要
- Intel HEXのタイプ00と01のみに対応
- EEPROM、ヒューズ、USERROWの書き込み、ロック解除には非対応
- 消去・書き込み中のキャンセルには非対応
- SDの `attiny/` より深い階層や、その他のサブディレクトリは検索しません
