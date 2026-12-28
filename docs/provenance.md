# モデルとデータの由来

kona-ttsは独自に開発した小型の日本語音声合成です。ここでは、配布物、学習時に使ったもの、出典を分けて記載します。各プロジェクトの公式版ではありません。

## このリポジトリで配布するもの

- 新たに作成したコードと音声モデル、読みの表には [Apache License 2.0](../LICENSE) を適用します。再配布するときは [NOTICE](../NOTICE) も確認してください。
- [Web版の重み](../web/voice.bin) は6ビットの音響モデルです。E・F・Gの声は同じ重みに異なる発声設定を組み合わせています。ARM版ではこの重みをCの表に変換し、M0+用には演算を整数化しました。
- AVR版の `net.h` は、Gの音響出力を手本に別の小型ネットワークを学習したものです。小型版は前後を含む3音素、標準版は5音素を見て音声を生成します。
- [試聴用WAV](../samples/) は、このプロジェクトで用意した短文をkona-ttsで合成したものです。上流の学習済みモデル、教師の録音や合成音声、他社の音声素材は同梱していません。

## 音響モデル

[Simulacra Inc. のchibi-tts INT4](https://huggingface.co/simulacra-inc/chibi-tts/tree/f1d97065f3bd87586e2af41aef24e9acc8569c95) の合成話者mioを教師にしました。[chibi-runtime](https://github.com/simulacra-inc/chibi-runtime/tree/5108208f8384fe90f5bcc4cec58a6d9a9b08fb5d) の一時コピーを変更し、波形を生成する手前の音響パラメーターを取り出しました。教師の重みを切り出す方法は使っていません。変更したランタイムは配布物に含みません。

入力は独自に作成した疑似音素列360件と、chibi-ttsのCC0コーパスから選んだ470文の音素列です。自然文の変換には [chibi-yomi](https://huggingface.co/simulacra-inc/chibi-yomi/tree/d76d99c3c193db5bdd3086cb1723e80fb70749fd) とchibi-runtimeを使いました。音響モデルの学習に330件と432文、内部検証に30件と38文を割り当てました。AVR版はGから生成した全830件分の入力を使います。[音素列と原文の識別子](../tools/learn/inputs/) と [AVR向けの学習手順](build.md) を収録しています。

[音素変換](../web/phonemes.mjs) はchibi-ttsの音素体系とmame-ttsの対応表を参考に、カナの分割やアクセント処理を小型化して書き直しました。chibi-ttsの源流には [tiny-voca](https://github.com/n4ze3m/tiny-voca) があります。各作者の表示は [NOTICE](../NOTICE) にあります。

[上流のモデルカード](https://huggingface.co/simulacra-inc/chibi-tts) によると、chibi-ttsの学習用音声はAratakoのIrodori-TTS v4.1-SmallとSemantic-DACVAE-Japanese-32dimで合成されています。[Irodoriのモデルカード](https://huggingface.co/Aratako/Irodori-TTS-v4.1-Small#-license--ethical-restrictions) には、無断のなりすましや人を欺く目的での合成に関する注意と制限があります。音声を公開する際は、読み上げる原稿や第三者の権利にも配慮してください。

Chihiro Arata (2026), [Irodori-TTS: A Flow Matching-based Text-to-Speech Model with Emoji-driven Style Control](https://huggingface.co/Aratako/Irodori-TTS-v4.1-Small), Hugging Face.

## 読みの表

次のCC0テキスト計32,657文と独自の用例を使い、[mame-ttsのmame-yomi](https://github.com/shunmoridev/mame-tts/tree/f44c29d238e4d8ee122990a276c34e3d9fbbbfb8) が付けた読みとアクセントを集計しました。単独の読み、複合語の読み、前後の文字で変わる読みを表にまとめ、機器向けの語彙を補いました。機種ごとに登録字数、例外、圧縮方法が異なります。

| テキスト | 使用した文数 |
|---|---:|
| [chibi-tts corpus](https://github.com/simulacra-inc/chibi-tts/tree/3434ee5d6ce0ce844a524ae7e73387c321b34867/src/chibi_tts/corpus) | 17,013 |
| [Common Voice 日本語テキスト](https://github.com/common-voice/common-voice/tree/b5b5967a2acfd6c7d206f24b635af395c6e6ff1e/server/data) の重複除去後 | 11,044 |
| [ROHAN4600](https://github.com/mmorise/rohan4600/tree/98082649e1e0d36e950fda1dbc862705acdee6f2) の読み仮名を除いた文 | 4,600 |

[CC0 1.0本文](../licenses/CC0-1.0.txt) · [mame-ttsのデータ資料](https://github.com/shunmoridev/mame-tts/blob/f44c29d238e4d8ee122990a276c34e3d9fbbbfb8/docs/DATA.md) · [mame-ttsの権利表示](https://github.com/shunmoridev/mame-tts/blob/f44c29d238e4d8ee122990a276c34e3d9fbbbfb8/NOTICE)

上流のmame-yomiの開発にはHaqumeiやIPA辞書が使われています。これらの辞書や教師のモデル自体は収録していません。別に試したNAIST-jdicの補助統計は採用せず、評価用のJSUTの正解読みも学習には使っていません。

## Arduinoとブラウザの試聴版

Arduino IDE用はソースで配布します。Arduinoコアやブートローダー、コンパイラ本体をスケッチに同梱していません。

Nano試聴用のHTMLには、Arduinoコアを外してAVR-GCCでビルドしたアプリと、[AVR8js](https://github.com/wokwi/avr8js) の必要な部分を収録しています。各HTML末尾の「動作の仕組み・出典」から権利表示を読めます。

| 対象 | 参照先 |
|---|---|
| AVR8js 0.21.2 | [MIT](../licenses/avr8js-MIT.txt) |
| avr-libcの起動処理とヘッダー | [Modified BSD](../licenses/avr-libc.txt) と [クレジット](../demos/credits.txt) |
| GCCの実行時補助コード | [GCC Runtime Library Exception 3.1](../licenses/GCC-exception.txt) |

ブラウザ版Gは独立したJavaScript実装です。出典とApache License 2.0の本文は「読みの直し方・出典」に収録しています。
