# 火花で学ぶパーティクル（教科書サイト）

DirectXFrameworkVer2 のパーティクルの実装を、全コード付き・中学生にも分かる言葉で解説した教科書です。
章ごとのページに分かれた静的なサイトで、`site/index.html` をブラウザで開けば読めます。

## フォルダの中身

| 場所 | 中身 |
|---|---|
| `chapters.json` | 章の順番・題名・紹介文。章番号はこの並び順で自動的に決まる |
| `src/chapters/<slug>.html` | 各章の本文（ここを書き換える） |
| `src/layout.html` | 章のページの共通の枠（上の帯・目次・前後の章へのリンク） |
| `src/index.html` | 表紙のページ（目次・更新履歴） |
| `src/head.html` | 全ページ共通の `<head>` の中身 |
| `src/svg-defs.html` | 図で使う矢印の形 |
| `src/assets/` | 見た目（style.css）と動き（textbook.js） |
| `build.ps1` | サイトを組み立てるスクリプト |
| `site/` | 組み立てた結果。**直接編集しない**（組み立てるたびに上書きされる） |

## 組み立て方

リポジトリのルートで実行します。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File docs\textbook\build.ps1
```

本文の中のコードは、組み立てるたびにリポジトリの最新のソースから取り込みます。
コードを直したら、組み立て直すだけで教科書のコードも新しくなります（説明の文は手で直してください）。

## 章を追加する

1. `src/chapters/` に本文のファイルを作る（例 `blood-and-glass.html`）。
2. `chapters.json` の入れたい位置に `{ "slug": "blood-and-glass", "title": "…", "summary": "…" }` を足す。
3. `build.ps1` を実行する。

途中に章を入れても、章番号・目次・前後のリンク・参照の番号は自動で振り直されます。
表紙の「更新履歴」（`src/index.html`）に1行足しておくと、読む人に変更が伝わります。

## 本文の書き方

本文は、`<section>` の中身にあたるHTMLだけを書きます。章の番号と題名は枠が自動で付けます。

### よく使う部品

```html
<h3 id="sec-1">{{ch:effect}}-1　見出し</h3>

<div class="box tatoe"><span class="box-label">たとえると</span><p>…</p></div>
<div class="box point"><span class="box-label">ここがポイント</span><p>…</p></div>
<div class="box try"><span class="box-label">やってみよう</span><p>…</p></div>

<div class="explain"><p>コードの解説</p></div>
```

### 章番号と参照

章番号を数字で書くと、章を追加したときにずれるので、次の記法を使います。

| 記法 | 表示 |
|---|---|
| `{{ch:system}}` | その章の番号（例 `6`） |
| `{{ref:system}}` | 「第6章」（その章へのリンク） |
| `{{link:system}}` | 「第6章「飼育係 ParticleSystem」」（リンク） |
| `{{sec:system:15}}` | 「6-15」（その章の `id="sec-15"` の見出しへのリンク） |

### コードの埋め込み

行番号ではなく「目印」でコードを探すので、コードの行がずれても同じ所を取り出せます。

```html
<!--CODE path="DirectXFrameworkVer2/Source/System/Render/Particle/ParticleSystem.cpp" start="void ParticleSystem::Update(" end="block"-->
```

| 属性 | 意味 |
|---|---|
| `path` | リポジトリのルートからのパス（必須） |
| `start` | この文字を含む行から始める。直前に続くコメント（`/** */` や `//`）も一緒に含める。省略するとファイル全体 |
| `nth` | `start` の文字が何回も出てくるとき、何番目を使うか（初期値は1） |
| `end="block"` | 始めの行の `{` と対になる `}` まで（関数・構造体・if文など） |
| `end="eof"` | ファイルの最後まで |
| `end="enclosing"` | 目印を囲む `{ }` を丸ごと（JSONの1つのオブジェクトなど） |
| `until` | この文字で**始まる**行まで。字下げのタブは `\t` と書く（例 `until="\tvoid Draw("`） |
| `before` | この文字を含む行の手前まで。その行の説明コメントと空行は含めない |
| `lines` | 始めの行から何行分か |
| `comment="no"` | 直前のコメントを含めない |
| `lang` | 色付けの言語（`cpp`・`json`・`plaintext`）。省略すると拡張子から決める |

目印が見つからないと、どの章のどの埋め込みかを表示して止まります。そのときは目印を今のコードに合わせて直してください。
組み立て中に表示される「ファイル名・行の範囲・最初の行」で、意図した所が取り出せているかを確かめられます。

## 公開する

`site/` をそのまま静的なサイトとして置けば公開できます（例：GitHub Pages で `docs/textbook/site` を公開する）。
claude.ai の Artifact として公開するときは、表紙の入口ページを `-ArtifactEntry <出力先>` で別に書き出し、それと `site/` の各ページ・`site/assets/` を一緒に公開します。
