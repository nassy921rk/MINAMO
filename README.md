# MINAMO

Frutiger Aero 風の画面の、ラウンジ / ボサノヴァ向けエレピ+リズム音源(VST3 / Standalone)。

- 会社名 BedroomLab / メーカーコード Blab / プラグインコード Mnmo
- MIDI LEARN の保存先: %APPDATA%\BedroomLab\MINAMO\midi-map.xml

## 使い方(PLAY 画面)
- 左下の丸いボタン: 再生 / 停止(DAW が再生中は、DAW に合わせて鳴ります)
- 一覧: コード進行(27種類) / リズム(18種類。3/4・6/8・5/4 を含む)
- KEY の一覧: コード全体を選んだキーへ移す(Original は進行そのままのキー)。EDIT 画面にもあります
- コードのカード: 押すとそのコードが鳴る。5個以上あるときは < > で切り替え
- 楽器の丸: 自動伴奏の ON/OFF / 楽器の名前: 鍵盤・MIDI・カードで鳴る音を選ぶ
- BUILT-IN SOUND: OFF にすると内蔵の自動演奏を止め、DAW の MIDI だけで鳴らす
- MIDI LEARN: 押す → つまみ・コード・再生ボタンを押す → コントローラーを動かす。右クリックで解除

## 使い方(EDIT 画面)
- コードの帯: 真ん中をドラッグで移動、左右の端で長さ変更、右クリックで削除、空いた所をダブルクリックで追加
- リズムの升目: クリックで ON/OFF(なぞって連続)、Shift+クリックで強さ、右クリックで消す。段の名前でその楽器を ON/OFF
- 上の一覧: 拍子(4/4・3/4・6/8・5/4)、小節数(1・2・4・8)
- CHORD EDIT: 根音と種類を選ぶ。鍵盤で構成音を1つずつ足す/抜く。OCTAVE / INVERSION / SPREAD / BASS NOTE
- OSHARE IDEAS: 押すと置き換え(2つ並びは帯を半分に分ける)。UNDO で戻る
- 進行の一覧を選び直すとコードが、リズムの一覧を選び直すと升目と拍子が入れ替わります(UNDO で戻せます)
- DRAG MIDI: DAW のトラックへドラッグすると、ON の楽器が別々のトラックの MIDI になります

## Windows 版の作り方(GitHub)
1. GitHub で New repository を押し、名前を minamo にして作る
2. uploading an existing file を押し、zip を解凍した中の Source、assets、tests、CMakeLists.txt、README.md をまとめてドラッグして Commit changes
3. Add file → Create new file で、名前の欄に .github/workflows/build.yml と打ち、解凍した中の同じファイルの中身を貼って Commit changes
4. Actions タブで、緑のチェックが付くまで待つ
5. その実行のページの下の MINAMO-Windows をダウンロードする
