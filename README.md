# kona-tts

豆粒、米粒、粟粒、ついに粉に。

**漢字かな交じりの文を受け取って、声を出すまで13,458バイト。**

最軽量版は、[初代Arduino Nano](https://blog.arduino.cc/2008/05/15/arduino-nano-all-in-one-design-for-breadboard-use/) のATmega168向けです。漢字1,050字の読み、アクセント処理、声のモデル、波形生成、シリアル受信、PWM出力が、すべてこの中に入ります。外部辞書もネット接続も要りません。

Offline Japanese text-to-speech for the original Arduino Nano, in 13,458 bytes including the reader, voice and I/O. [English overview](docs/english.md)

> **検証状況**　Arduino CLIでビルドし、AVRエミュレーターで5文の再生を確認しました。実機への書き込みとスピーカーでの試聴はまだです。

## 基板なしで試す

試聴用のHTMLを1つダウンロードし、ChromeやSafariで開いてください。文を打ち替えたり、生成した音声をWAVで保存したりできます。

| 試聴版 | HTML全体 | こんなときに |
|---|---:|---|
| [初代Nano用をダウンロード](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-atmega168.html) | 34,420 B | 最小構成の声を聴く |
| [Nano 3.x・UNO R3用をダウンロード](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-atmega328p.html) | 49,587 B | 同じ文を大きめの辞書と声で聴き比べる |
| [ブラウザ版Gをダウンロード](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts.html) | 48,707 B | 24 kHzで聴く。読み方、速さ、声の高さを調整する |

Nanoの試聴版にはAVRシミュレーターも入っています。実機用と同じソースをArduinoコアなしでビルドし、D3のPWMに送る数値を音声に変換します。ブラウザ版GはJavaScriptで直接合成します。3種類とも、ライセンス表示を含めて1ファイル50,000 B以内です。

**「気温は−3.5℃、湿度は68%です。」をWAVで聴く**

[初代Nano](https://raw.githubusercontent.com/ryoma-1125/kona-tts/main/samples/168/sensor.wav) · [Nano 3.x / UNO R3](https://raw.githubusercontent.com/ryoma-1125/kona-tts/main/samples/328p/sensor.wav) · [ブラウザ版G](https://raw.githubusercontent.com/ryoma-1125/kona-tts/main/samples/web/sensor.wav)

## Arduinoに載せる

| 16 MHzの対象 | 漢字 | アプリのFlash使用量 / 上限 | RAM使用量 / 搭載量 |
|---|---:|---:|---:|
| 初代Nano・ATmega168 | 1,050字 | **13,458 / 14,336 B** | **738 / 1,024 B** |
| Nano 3.x・ATmega328P（小型版） | 1,050字 | 13,458 / 30,720 B | 738 / 2,048 B |
| Nano 3.x・ATmega328P（標準版） | 1,522字 | 28,718 / 30,720 B | 1,149 / 2,048 B |
| UNO R3・ATmega328P（小型版） | 1,050字 | 13,458 / 32,256 B | 738 / 2,048 B |
| UNO R3・ATmega328P（標準版） | 1,522字 | 28,718 / 32,256 B | 1,149 / 2,048 B |

Flashはブートローダーを除いたアプリ全体のサイズです。RAMは静的領域と5文で観測した最大スタックの合計です。初代NanoのFlashの空きは878 Bです。時計やセンサーの値を読み上げるなら、別の機器から文を1行ずつ送り、Nanoを音声出力専用に使えます。

1. [スケッチ一式をダウンロード](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-arduino.zip)して展開します。Arduino IDEで小型版の `KonaTTS168.ino` か、標準版の `KonaTTS.ino` を開きます。初代Nanoでは小型版を使ってください。
2. 音声出力は **D3のPWM** です。適切なフィルターとアンプを通してください。スピーカーやヘッドホンはピンに直結しないでください。
3. 対象のボードとプロセッサを選び、書き込みます。シリアルモニターを **38,400 baud・改行あり** に設定します。
4. `READY` が届いたら「ただいまの時刻は7:05です。」を送ります。次の文は `OK` または `ERR` を待って送ってください。

登録していない漢字、固有名詞、読みが複数ある語はカナで指定してください。音声は8 kHzのモノラルです。発音やアクセントに不自然さが残ります。

[配線・入力の上限・エラー一覧](arduino/README.md) · [5文のWAVと測定結果](docs/measurements.md) · [ビルドとテスト](docs/build.md)

## ほかの端末で使う

- [Cortex-M0+ / M4F用のC99ソース](https://github.com/ryoma-1125/kona-tts/releases/latest/download/kona-tts-arm.zip) には、整数演算の12 kHz版と、辞書を3段階から選べる24 kHz版があります。リンク後のライブラリは36,070〜44,042 Bです。起動コードや音声出力ドライバーは基板に合わせて用意してください。[組み込み方](arm/README.md)
- [ブラウザ版のソース](web/) は漢字2,360字に対応します。標準の声は低めのGで、E・Fにも切り替えられます。[ビルド方法](docs/build.md)

## ライセンスと出典

新たに書いたコード、学習した音声モデル、読みの表は [Apache-2.0](LICENSE) で公開しています。chibi-tts、mame-ttsなどの成果をもとに開発しました。第三者の権利表示と使用範囲は [NOTICE](NOTICE) と [モデルとデータの由来](docs/provenance.md) にまとめました。
