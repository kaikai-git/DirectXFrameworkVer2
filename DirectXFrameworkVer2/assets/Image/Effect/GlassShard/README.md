# ガラス片の素材

瓶が割れたときのパーティクル（プリセット `GlassShard`）に使う、ガラス片のシートです。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .\generate_glass_shard.ps1
```

このディレクトリで実行すると `T_GlassShard_Sheet_001.png` を作り直します。Windows標準の System.Drawing だけを使い、乱数は使わないので、毎回同じ画像になります。

| 項目 | 値 |
| --- | --- |
| シート | 256 × 128、RGBA PNG、透明背景 |
| タイル | 64 × 64、4列 × 2行、左上から行優先 |
| 余白 | 各タイルの上下左右6ピクセル以上を透明にし、縮小時に隣の破片がにじまないようにする |
| 色 | 白。色はパーティクル設定の Start Color / End Color で付ける |
| 透明度 | 斜めに235→120へ変え、ガラスの厚みの違いを表す |
| 縁 | 輪郭を透明度210の線、最初の辺だけ不透明な太い線にして、割れた縁の反射を表す |

エンジンの画像キーは `T_GlassShard_Sheet_001` です。プリセットでは `Texture Columns = 4`、`Texture Rows = 2` を指定し、粒ごとにランダムなタイルを使います。
