# ビルドとテスト

各コマンドはリポジトリのルートから実行します。動作確認はPCだけで行えます。ビルドやテストが基板に書き込むことはありません。生成物は `build/`、`dist/`、`arm/out/` に分けて保存します。

## Arduinoのスケッチ

[Arduino IDEで使う手順](../arduino/README.md) もあります。CLIでの検証環境はArduino CLI 1.6.1、Arduino AVR Boards 1.8.8、AVR-GCC 7.3.0です。

```sh
arduino-cli core update-index
arduino-cli core install arduino:avr@1.8.8
./tools/arduino.sh
```

小型版はNanoのATmega168、ATmega328P、ATmega328P (Old Bootloader)、UNO R3の4設定、標準版はATmega168を除く3設定をビルドします。328Pの3設定は同じ版のHEXが一致することも確認します。`ARDUINO_CLI` 環境変数にCLIのパスを指定できます。

## AVRの音声とメモリを測る

Node.js 22以降、npm、shを使います。Arduino AVR BoardsがインストールしたAVR-GCC 7.3.0の `bin` をPATHに追加し、`avr-gcc`、`avr-size`、`avr-objcopy`、`avr-nm` が呼べることを確認してください。macOSとLinux用のコマンドです。

```sh
npm ci --ignore-scripts
./tools/measure.sh
```

`measure.sh` はスケッチ、音素を出力する検査版、時間制限なしで音声を生成する検査版をビルドします。AVR8jsで実行した結果とWAVを `build/measurements/` に書き出します。各WAVのハッシュを [測定記録](measurements/) と照合します。コンパイラの版が違う場合、サイズやタイミングは変わり得ます。

自分の文を実行する例です。

```sh
MCU=atmega168 node tools/avr/emu.mjs build/ide/first/KonaTTS168.ino.elf build/timer.wav '残り5分です。'
node tools/avr/emu.mjs build/ide/nano/KonaTTS.ino.elf build/clock.wav 'ただいまの時刻は7:05です。'
```

Clangがある環境では `./tools/check_readers.sh` で、両版の全登録漢字、数詞と時刻、異常な入力、出力領域の境界を検証できます。

## 単体HTMLを作る

Node.jsとnpmに加え、Python 3.12、zopfli 0.4.3を使いました。Nano試聴版にはAVR-GCCも必要です。ビルド後はHTMLだけで動きます。

```sh
python3 -m venv .venv
. .venv/bin/activate
python3 -m pip install -r tools/requirements.txt
npm ci --ignore-scripts
./tools/firmware.sh
npm run demos
npm test
wc -c dist/*.html
```

`firmware.sh` はArduinoコアをリンクせず、シミュレーターに入れるROMを生成します。`npm run demos` は圧縮と符号化の後で、各ファイルが50,000 B以内か確認します。`npm test` は標準の声G、読みの一部、AVRの出力、受信エラーの処理を検証します。

ブラウザ版Gだけを作る場合は、依存関係を準備した後に `ESBUILD=./node_modules/.bin/esbuild python3 tools/build_web.py` を実行します。AVR-GCCは不要です。

## ARMのビルドと検証

[構成と使い方](../arm/README.md) を参照してください。Arm GNU Toolchain 16.2.0、Unicorn 2.1.4、pyelftools 0.33を使いました。

```sh
./arm/build.sh
python3 tools/test_arm.py
python3 -m pip install -r tools/arm/requirements.txt
python3 tools/arm/emulate.py
```

`test_arm.py` はPC用の実行ファイルを作り、PCMとWAVを確認します。PCでの平方根には `sqrtf` を使い、M4Fの命令に合わせています。`emulate.py` はリンクしたArmのELFを実行し、入力に対する音声の一致と作業領域の前後を確認します。サイクル推定は[過去の測定記録](measurements/arm.json) に含まれます。ここでのテストは音声を照合するもので、処理時間は測り直しません。

## モデルから表を作り直す場合

通常のビルドでは不要です。ARM用の変換表は以下で再生成できます。出力は `arm/` 以下の既存ファイルに上書きします。

```sh
python3 tools/arm/gen_tables.py
python3 tools/arm/gen_dsp.py
python3 tools/arm/weights.py
```

AVR向けに、同梱のGから2種類の小型モデルを学習することもできます。検証時はPython 3.12、NumPy 2.5.5、PyTorch 2.16.0のCPU版、Node.js 25.8.1を使いました。

```sh
python3 -m pip install numpy==2.5.5 torch==2.16.0
python3 tools/learn/build.py
```

生成物は `tools/learn/tmp/` に書き出し、スケッチの `net.h` とバイト単位で照合します。CPUやライブラリによる数値演算の違いで一致しない場合があります。Gの再学習環境や読みの表を作る元のコーパスは同梱していません。[モデルとデータの由来](provenance.md) に出典を記載しています。
