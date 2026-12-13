# ハードウェアと配線

このドキュメントでは、Pico Standalone UPDI Programmerの最終的なハードウェア構成を説明します。

## 1. 必要なもの

| 部品 | 数量 | 備考 |
|---|---:|---|
| Raspberry Pi Pico（RP2040） | 1 | 書き込み器として使用 |
| ATtiny1604基板 | 1 | CH340/CH341によるSerialUPDI書き込みに対応していること |
| CH340/CH341 | 1 | 通常はATtiny1604基板に実装済み |
| SSD1306 OLED 128×64 | 1 | I2C、`0x3C` または `0x3D` |
| SPI microSDカードモジュール | 1 | 3.3V対応品 |
| microSDカード | 1 | FAT32を推奨 |
| 押しボタン | 4 | PREV、NEXT、WRITE、BACK |
| USB OTGアダプタ・ケーブル | 1組 | PicoをUSBホストとして接続 |
| 5V電源 | 1 | 十分な供給能力のあるもの |

## 2. OLED

OLEDは **I2C0、100kHz** で動作します。起動時に `0x3C` と `0x3D` を自動検出します。

| OLED信号 | Pico GPIO | 備考 |
|---|---:|---|
| SDA | **GP4** | I2C0 SDA |
| SCL | **GP5** | I2C0 SCL |
| VCC | モジュールの仕様に従う | 3.3V対応品を推奨 |
| GND | GND | 電源と共通 |

Picoの内部プルアップを使用します。配線が長い場合や動作が不安定な場合は、モジュールの仕様に合わせた外部プルアップ抵抗を使用してください。

OLEDが検出されない場合、Pico内蔵LEDは100ms間隔で点滅します。

## 3. microSDカード

SDカードは **SPI1** で動作します。

| SD信号 | Pico GPIO | 備考 |
|---|---:|---|
| CS / DAT3 | **GP6** | チップセレクト |
| Card Detect | **GP7** | LOW=カード挿入、内部プルアップ有効 |
| MISO / DAT0 | **GP8** | SPI1 RX |
| CLK | **GP10** | SPI1 SCK |
| MOSI / CMD | **GP11** | SPI1 TX |
| VCC | モジュールの仕様に従う | 3.3V対応品を推奨 |
| GND | GND | 電源と共通 |

SDカード側のOUT2は使用しません。GP9はBACKボタンに使用します。

安価な5V Arduino向けSDモジュールには、Picoの3.3V信号で正常に動作しないものがあります。レベル変換回路を確認し、3.3V対応品を使用してください。

## 4. ボタン

| ボタン | Pico GPIO | 機能 |
|---|---:|---|
| PREV | **GP26** | 前のHEXファイル |
| NEXT | **GP27** | 次のHEXファイル |
| WRITE | **GP28** | 1.5秒以上長押しで書き込み |
| BACK | **GP9** | 戻る、SD再読み込み、結果画面から復帰 |

各ボタンは **GPIOとGNDの間** に接続します。

- 内部プルアップ有効
- Active LOW（押すとLOW）
- 外付け抵抗不要

## 5. PicoとATtiny1604基板の接続

1. PicoのUSBポートにUSB OTGアダプタを取り付けます。
2. ATtiny1604基板上のCH340/CH341へUSBケーブルで接続します。
3. Picoの **VBUS（40番ピン）とGNDへ5V** を供給します。
4. ATtiny1604基板側も、基板の設計に従ってUSB VBUSまたは別電源から給電します。

CH340とATtiny1604のUPDI端子の間は、PCからSerialUPDIで書き込める既存の基板配線をそのまま使用します。PicoからATtiny1604へ直接UPDI配線を追加する必要はありません。

### 給電上の注意

- Picoとターゲットを十分に駆動できる電源を使用してください。
- ターゲットを別電源で駆動する場合は、USB VBUSとの二重給電を避けてください。
- PicoのUSBポートをPCへ接続した状態と、USBホスト運用を混在させないでください。
- USB OTGアダプタとケーブルがデータ通信に対応していることを確認してください。充電専用ケーブルは使用できません。

## 6. ターゲット側の要件

ターゲット基板は、以下を満たしている必要があります。

- ATtiny1604を搭載
- CH340またはCH341を搭載
- CH340/CH341とATtiny1604のUPDI端子がSerialUPDI用に接続済み
- PCのSerialUPDI対応ツールで書き込み実績がある配線
- CH340がBREAK制御をサポート
- 書き込み中もターゲット電圧が安定

`CH340 READY` はUSBシリアル変換ICの検出だけを意味します。ATtiny1604本体の応答とデバイスIDは、WRITE後に確認します。

## 7. 配線確認リスト

書き込み前に以下を確認してください。

- OLED SDA=GP4、SCL=GP5
- SD CS=GP6、CD=GP7、MISO=GP8、CLK=GP10、MOSI=GP11
- PREV=GP26、NEXT=GP27、WRITE=GP28、BACK=GP9
- 各ボタンのもう一端はGND
- Pico VBUSに5Vが供給されている
- PicoとCH340がUSB OTG経由で接続されている
- ターゲットへの二重給電がない
- 書き込み中に緩みや接触不良が起きない配線になっている
