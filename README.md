# MINAMO

Frutiger Aero 風の画面の、ラウンジ / ボサノヴァ向けエレピ+リズム音源(VST3 / Standalone)。

- 会社名 BedroomLab / メーカーコード Blab / プラグインコード Mnmo
- MIDI LEARN の保存先: %APPDATA%\BedroomLab\MINAMO\midi-map.xml

## 使い方
- 左下の丸いボタン: 再生 / 停止(DAW が再生中は、DAW に合わせて鳴ります)
- 窓の左上の一覧: コード進行(9種類) / 右の一覧: リズム(6種類)
- コードのカード: 押すとそのコードが鳴る
- E.PIANO / PERC の丸: 自動伴奏・打楽器の ON/OFF
- BUILT-IN SOUND: OFF にすると内蔵の自動演奏を止め、DAW の MIDI だけで鳴らす
- MIDI LEARN: 押す → つまみ・コード・再生ボタンを押す → コントローラーを動かす。右クリックで解除

## Windows 版の作り方(GitHub)
1. GitHub で New repository を押し、名前を minamo にして作る
2. uploading an existing file を押し、zip を解凍した中の Source、assets、tests、CMakeLists.txt、README.md をまとめてドラッグして Commit changes
3. Add file → Create new file で、名前の欄に .github/workflows/build.yml と打ち、解凍した中の同じファイルの中身を貼って Commit changes
4. Actions タブで、緑のチェックが付くまで待つ
5. その実行のページの下の MINAMO-Windows をダウンロードする
