# Snackworld.3gx

スナックワールド トレジャラーズ (JP / TitleID `00040000001C1800` / 更新データ v5) 用の CTRPluginFramework プラグイン。

## 導入

1. [Releases](https://github.com/mnaoki20081106-afk/Snackworld.3gx/releases/latest) から `Snackworld.3gx` を取得
2. SD カードの `/luma/plugins/00040000001C1800/Snackworld.3gx` に置く（ファイル名は変えない）
3. Rosalina メニューでプラグインローダーを有効にしてゲームを起動

以降はメニューの「3gxを更新」から更新できます。

## メニュー

- 歯車アイコンのあるコードは、歯車から値（FPS、速度、個数など）を選べます
- 座標移動はカメラの向きに合わせて動きます。座標移動・ムーンジャンプは Hotkeys からキーを変更できます

## ジャラ / スナックエディター

「ジャラ」フォルダの **Jara Editor**、「スナック」フォルダの **Snack Editor** を ON にして、ゲーム画面で L + Y。
カーソルが合っているジャラ（アイテムリストのジャラ欄・ジャラホルダー）／スナック（スナック一覧・おとも・ポケット）を編集できます。
表と画像は `/luma/plugins/00040000001C1800/jara/` に置きます（「3gxを更新」で取得。元は `data/jara/`）。
詳しい仕様は `docs/JaraSnackEditor.md`、ソースは `Sources/editor/`、データを作るツールは `tools/editor/`。

## 日本語入力

CTRPF の文字入力（AR コードの名前・メモの編集など）は、日本語キーボードになっています（`ctrpf/source/JpKeyboard.cpp`）。

- タブ: かな / カナ / 英数 / 記号（L・R でも切り替え）
- 十字キー左右でカーソル移動、**A を押しながら左右で範囲選択**
- **X で変換**: 選んだ範囲（選んでいなければカーソルの前のかな）を候補1にし、押すたびに次の候補へ。下画面の候補をタッチしても選べる
- 変換中は L/R・十字キー上下で前/次の候補、B で変換を取り消す
- Y で1文字削除、START か「決定」で確定

変換辞書は `kanji-list.txt`（3gx と同じ場所）。「3gxを更新」で一緒に取得されます。
Mozc のオープンソース辞書から `dict/mkdict.py` で作っています（ライセンスは `THIRD_PARTY_mozc_dictionary_LICENSE`）。

CTRPF 0.7.4 の `KeyboardImpl.cpp` と内部ヘッダーを `ctrpf/` に入れて一緒にビルドし、ライブラリの同名オブジェクトを置き換えています（クラスのメンバ変数は変えていません）。CTRPF のライセンスは README の通り、ソースを公開していれば改変して配布できます。

## 更新の仕組み

- `releases/latest/download/latest.txt`（1行目=バージョン、2行目=SHA-256、3行目=サイズ、4・5行目=kanji-list.txt の SHA-256 とサイズ）を取得し、今のバージョンと違うときだけ本体を落とす。kanji-list.txt が無い・違うときはそれも落とす
- つながらない・時間切れのときは2回までやり直す
- `data-manifest.txt`（置き場所・SHA-256・サイズ）に載っている追加データ（エディターの表と画像）も、無い・違うものだけ落とす
- `Snackworld.3gx.new` に保存しながら SHA-256 を計算し、サイズとハッシュが一致したときだけ差し替える
- 差し替えは「今のファイルを `.bak` に退避 → `.new` を本名に → `.bak` を削除」の順。失敗したら `.bak` を戻す
- TLS は GitHub 用のルート証明書（`Includes/RootCAs.hpp`）で検証する。本体の日時ずれなどで失敗したときだけ、確認のうえ検証なしで再試行する（その場合も SHA-256 は確認する）

## リリース手順

`VERSION` ファイルを新しいバージョン（例 `v1.0.1`）に書き換えて main に push するだけです。
`release.yml` がビルドして、そのバージョンのタグで Release を作り、`Snackworld.3gx` と `latest.txt` を上げます。
（タグ `v*` の push や、Actions 画面からの手動実行でも動きます）

## ビルド

GitHub Actions（`pablomk7/libctrpf:0.7.4`）でビルドします。ローカルでは devkitARM + libctrpf 0.7.4 + 3ds-mbedtls が必要です。

```sh
make VERSION=dev
```

ケーブ（`tools/*.s`）を変えたら、`ld.lld -Ttext=<アドレス>` でリンクし直して `Includes/Caves.hpp` を作り直してください。

## 資料

- `docs/SnackWorld_RE_notes.md` … 解析メモ
- `docs/BossSnackAI_status.md` … ボススナックをボスの AI で動かす件の解析状況（中断）
- `docs/ARcodes_00040000001C1800.txt` … 元の AR コード

## クレジット

- `Makefile`・`3gx.ld`・`lib/libcurl.a`・`Includes/curl/` は [salmarine469/ideaCTRPF](https://github.com/salmarine469/ideaCTRPF)（MIT License, Copyright (c) 2024 salmarine469）から流用
- libcurl: curl license（https://curl.se/docs/copyright.html）
- CTRPluginFramework
