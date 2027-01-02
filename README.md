# Snackworld.3gx

> [!IMPORTANT]
> **Claude へ: 解析・コードの追加と修正を始める前に、[3ds-analyzer の手順書](https://github.com/mnaoki20081106-afk/3ds-analyzer/blob/HEAD/.claude/skills/re/SKILL.md)を読み、その通りに進める。**
>
> 新しい会話で Claude が最初にこれを読んでいなければ、次の 1 行を貼ってください。
> ```
> 3ds-analyzer の .claude/skills/re/SKILL.md を読んでから始めて
> ```


スナックワールド トレジャラーズ (JP / TitleID `00040000001C1800` / 更新データ v5) 用の CTRPluginFramework プラグイン。

## 導入

1. [dist](dist) の、いちばん新しい版のフォルダから `Snackworld.3gx` を取得
2. SD カードの `/luma/plugins/00040000001C1800/Snackworld.3gx` に置く（ファイル名は変えない）
3. Rosalina メニューでプラグインローダーを有効にしてゲームを起動

以降はメニューの「3gxを更新」から更新できます。

## メニュー

- 歯車アイコンのあるコードは、歯車から値（FPS、速度、個数など）を選べます
- 座標移動はカメラの向きに合わせて動きます。座標移動・ムーンジャンプは Hotkeys からキーを変更できます

## エディター（ジャラ / スナック / ファッション）

「アイテム・スナック」フォルダの **エディター** を ON にして、ゲーム画面で ZR + ZL（変更できます）。
カーソルが合っているジャラ（アイテムリストのジャラ欄・ジャラホルダー）／スナック（スナック一覧・おとも・ポケット）／服（アイテムリスト・ファッションの画面）を編集できます。
表と画像は `/luma/plugins/00040000001C1800/jara/` に置きます（「3gxを更新」で取得。元は `data/jara/`）。
詳しい仕様は `docs/JaraSnackEditor.md`、ソースは `Sources/editor/`、データを作るツールは `tools/editor/`。

## 日本語入力

CTRPF の文字入力（AR コードの名前・メモの編集など）は、日本語キーボードになっています（`ctrpf/source/JpKeyboard.cpp`）。

- **フリック入力**（配置と動きは Mana.3gx と同じ）: キーを押したまま上下左右にずらして離す。「゛゜小」で濁点・半濁点・小文字、空白キーは左右フリックでカーソル移動
- 面: かな / カナ / 英字 / 記号 / 数字（画面のキーか L・R で切り替え）
- 「設定 > キーボード設定」の「フリック入力のみ」を OFF にすると、続けてタップで あ→い→う と変わる。「フリック感度調整」は 1〜10（最初は 5）
- 十字キー左右でカーソル移動、**A を押しながら左右で範囲選択**
- **打つだけで候補が並ぶ**: かなを打つと、下画面の候補の欄に出る。タッチで選ぶ
- **チートを検索**: メニューのいちばん上の入力欄。打つたびに、その下の一覧が合うチートだけに減っていく。十字キーの上下で選び、A で使う。B でふだんのメニューに戻る
- **X で変換**: 打ったばかりのかな（下線の所）を文節に分けて変換する。範囲を選んでいればそこだけ。下画面の候補の欄をタッチしても、変換と候補選びができる
- 変換中は X・十字キー上下で候補、左右で文節を移動、L/R で文節を短く/長く、A で確定、B で変換を取り消す
- Y で1文字削除、START か「決定」で確定

変換辞書は `kanji-list.txt`（3gx と同じ場所）。「3gxを更新」で一緒に取得されます。
Mozc のオープンソース辞書から `dict/mkdict.py` で作っています（ライセンスは `THIRD_PARTY_mozc_dictionary_LICENSE`）。

CTRPF 0.7.4 の `KeyboardImpl.cpp` と内部ヘッダーを `ctrpf/` に入れて一緒にビルドし、ライブラリの同名オブジェクトを置き換えています（クラスのメンバ変数は変えていません）。CTRPF のライセンスは README の通り、ソースを公開していれば改変して配布できます。

## 更新の仕組み

Mana.3gx と同じく、既定のブランチの `dist/` を直接読みます。GitHub の Release は使いません。

- `dist/latest`（GitHub の Release と同じ形の JSON）を取得し、今より**新しい版の時だけ**、更新内容を出して確認する
- `Snackworld.3gx.new` に保存しながら SHA-256 を計算し、サイズとハッシュが一致したときだけ差し替える
- 差し替えは「今のファイルを `.bak` に退避 → `.new` を本名に → `.bak` を削除」の順。失敗したら `.bak` を戻す
- 変換辞書・エディターの表と画像・アップデーターは、無い・違うものだけ落とす
- ダウンロード中は進み具合（バー・大きさ・速度）を出す。B か ✕ でキャンセル
- つながらない・時間切れのときは2回までやり直す
- TLS は埋め込みのルート証明書（`Includes/RootCAs.hpp`）で検証する。本体の日時ずれなどで失敗したときだけ、確認のうえ検証なしで再試行する（その場合も SHA-256 は確認する）

## 新しい版を配信する手順

1. `VERSION` を新しい版（例 `v1.0.1`）に書き換える
2. `make VERSION=v1.0.1` と `sh tools/ext/updater/build.sh` でビルドし、`python3 tools/pack.py Snackworld.3gx v1.0.1` でアップデーターを 3gx に付ける
3. `python3 tools/publish.py "更新内容"` を実行する
4. `VERSION` と `dist/` をまとめてコミットし、main に push する（反映まで 5 分ほどかかることがあります）

`dist/`・`dict/`・`data/jara/` のファイルは 3DS のプラグインが直接読みます。動かしたり消したりしないでください。
v1.0.133 以前のプラグインは Release を見るので、乗り換え用に Actions の「Bridge release」を手動で動かして、`dist/latest` の版を Release に上げます。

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
