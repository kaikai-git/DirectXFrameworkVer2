# 背面法アウトライン実装 解説資料

## 1. 目的

プレイヤーが干渉できるオブジェクトを視認しやすくするため、モデルの外周に色付きの輪郭を描画する。
この実装では、モデルを通常描画した後に少し膨らませてもう一度描画する「背面法（Inverted Hull）」を使う。
画面全体を画像処理する方式ではないため、既存の深度テストやモデルの描画順を利用できる。

## 2. 描画の流れ

```text
Scene::DrawWorld
  └─ GameObject::Draw
      └─ MeshRenderer::Draw
          ├─ 通常の頂点バッファでモデルを描画
          ├─ 輪郭用の平滑化法線を持つ頂点バッファへ切り替え
          ├─ Renderer::DrawMeshOutline で拡大モデルを描画
          └─ 通常の頂点バッファへ復元
```

通常描画が完了して深度バッファへモデルの深度が書き込まれた直後に、輪郭描画を行う。
輪郭描画では前面カリングを指定するため、拡大モデルの背面だけが残る。
通常モデルの深度が輪郭の内側を隠すので、画面には外周部分だけが表示される。

## 3. シェーダーの処理

輪郭用頂点シェーダーは、頂点をモデル空間の法線方向へ移動する。

```text
拡大後の頂点位置 = 元の頂点位置 + 正規化した法線 × アウトライン幅
```

移動後の頂点は通常描画と同じワールド行列、ビュー行列、射影行列で画面へ変換する。
ピクセルシェーダーは照明やテクスチャを計算せず、設定された RGBA 色をそのまま出力する。

`Renderer` は輪郭専用の頂点シェーダー、ピクセルシェーダー、入力レイアウト、定数バッファ、
前面カリング用ラスタライザーステートをデバイス初期化時に作成する。
描画中に変更した GPU 状態は描画前の状態へ戻すため、後続モデルや UI の描画に影響しない。

## 4. ロッカーの角で線が切れた原因

ロッカーの OBJ は、同じ座標にある頂点を面ごとに複製し、それぞれへ異なる法線を持たせている。
これは金属製の角をくっきり見せるための正常なモデル構造である。

面ごとの法線をそのまま使って押し出すと、同じ角にある頂点がそれぞれ別方向へ移動する。
その結果、隣り合う面の輪郭が離れて、角や辺に隙間が見える。

## 5. 輪郭用法線の補正

通常描画の質感を変えないため、照明用の頂点バッファは変更しない。
モデル読み込み時に `OutlineGeometry::BuildVertices` を呼び、輪郭専用の頂点コピーを作成する。

処理内容は次のとおりである。

1. 完全に同じ座標の頂点を同じグループへまとめる。
2. グループ内の法線を正規化し、同じ方向の重複法線を一度だけ加算する。
3. 加算したベクトルを正規化し、グループ内の全頂点へ設定する。
4. 元の頂点順序、座標、UV、色、インデックス、サブセットのオフセットは維持する。

座標が近いだけの頂点はまとめないため、薄い板の表裏を誤って接続しない。
法線がない場合や正反対の法線が打ち消し合う場合は、無理に向きを決めず押し出し量を 0 とする。

## 6. 設定方法

`MeshRenderer` の編集画面で次の項目を設定できる。

- `Outline Enabled`：輪郭描画の有効・無効
- `Outline Width (local units)`：モデルのローカル座標単位での太さ
- `Outline Color`：輪郭の RGBA 色

コードから設定する場合は次のように呼び出す。

```cpp
if (auto* meshRenderer = object->GetComponent<MeshRenderer>())
{
    meshRenderer->SetOutlineEnabled(true);
    meshRenderer->SetOutlineWidth(0.03f);
    meshRenderer->SetOutlineColor(
        DirectX::SimpleMath::Color(1.0f, 0.8f, 0.0f, 1.0f));
}
```

設定値は `OutlineEnabled`、`OutlineWidth`、`OutlineColor` としてシーン JSON に保存される。
既存シーンに設定がない場合は無効として読み込むため、通常描画だけが行われる。
太さが 0 以下、NaN、無限大の場合も輪郭描画を行わない。

### 取得できるアイテムの照準中の縁取り

プレイヤーが照準を合わせて取得できる状態のアイテムは、`PlayerDetector` が実行時だけ自動で縁取る。
表示条件は取得プロンプト（F / A で取得）と同じで、`PlayerDetector::GetPickupItem` で判定を共有している。
照準を外したとき、UI 操作中、アイテムを取得したときは縁取りを消す。

この縁取りは `MeshRenderer::SetOutlineHighlighted` による一時的な状態で、`OutlineEnabled` の保存値は変更しない。
色と太さは各アイテムの `Outline Color` と `Outline Width (local units)` を使い、アイテムの子オブジェクトの
`MeshRenderer` にも同じように適用する。

## 7. 適用範囲と注意点

現在の補正対象は静的モデルの `MeshRenderer` である。アニメーションで頂点が変形する
`SkeletalMeshRenderer` には同じ専用頂点バッファ方式をまだ追加していない。

アウトライン幅はピクセル単位ではなくモデルのローカル座標単位である。そのため、カメラとの距離や
Transform の拡大率によって画面上の太さは変化する。また、座標自体が離れているメッシュの継ぎ目や、
開いたメッシュの穴をこの補正で修復することはできない。

## 8. 確認方法

`tests/OutlineSmokeTest` で次の項目を確認している。

- 面ごとに法線を分けた箱で、従来方式の輪郭欠落を再現できること
- 平滑化後に角の輪郭がつながること
- ロッカー本体と扉の実 OBJ で同じ座標の押し出し方向が一致すること
- 通常描画用の頂点、UV、色、頂点数が変わらないこと
- 太さ、色、深度遮蔽、前面カリング、描画後の GPU 状態復元が正しいこと

実行結果は次のような `PASS` メッセージになる。

```text
PASS: assets/Model/Locker/lockerbody.obj: ... normals smoothed; shared corners agree; source unchanged
PASS: assets/Model/Locker/lockerdoor.obj: ... normals smoothed; shared corners agree; source unchanged
PASS: outline pixels, width/color, interior, occlusion, draw order, front culling, state restoration
```
