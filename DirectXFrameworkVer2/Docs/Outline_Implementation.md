# 背面法アウトライン

## 設計と描画順

`Scene::DrawWorld → GameObject::Draw → MeshRenderer::Draw` の既存経路を利用する。
`MeshRenderer` が全サブセットを通常描画した直後、設定が有効なら
平滑化した法線を持つ専用頂点バッファに切り替えて `Renderer::DrawMeshOutline` を呼ぶ。
インデックスバッファと WVP は通常描画と共通で、描画後に通常の頂点バッファへ戻す。
サブセットごとに通常描画とアウトラインを交互に行わないため、別サブセットの内側へ輪郭が重なることを防げる。
GameObject / Component 基底クラス、Scene、通常モデル用シェーダーへの変更はない。

- `MeshRenderer`：対象ごとの有効・無効、太さ、RGBA 色、JSON 保存・復元、ImGui 編集、専用頂点バッファの作成・切り替えを担当。
- `OutlineGeometry::BuildVertices`：同一位置の法線を平滑化した頂点コピーを作成。通常描画用データは変更しない。
- `Renderer`：専用 VS / PS、入力レイアウト、定数バッファ、前面カリングの作成・共有・解放と追加描画を担当。
- `OutlineVertexShader.hlsl`：`position + normalize(normal) * width` でローカル座標上の頂点を押し出し、通常と同じ WVP で変換。
- `OutlinePixelShader.hlsl`：照明・マテリアル・テクスチャに依存しない指定色を出力。
- `Outline.hlsli`：VS / PS 共通の定数バッファ。b5、32 バイト。C++ の `OutlineConstants` と対応。

描画時は `D3D11_CULL_FRONT`、ソリッド表示、深度テスト・書き込み、アルファブレンドを使用する。
通常描画済みの深度でモデル内側の拡大背面を隠し、輪郭部分だけを残す。
モデル単位で直後に描く構成なので、深度も書き込み、後から描かれる奥のモデルが輪郭を上書きしないようにする。
壁など手前のジオメトリは通常どおりアウトラインを隠す。

描画後はラスタライザー、深度・ステンシル状態と参照値、ブレンド状態・係数・サンプルマスク、
VS / PS、入力レイアウト、VS / PS の b5 バインドを呼び出し前へ戻す。
既存の頂点、Transform、WVP、マテリアル、テクスチャは変更しない。
専用リソースは `InitDevice` で作成し、`UninitDevice` で解放する。

## 角・辺の隙間への対応

ロッカーなどの硬い角では、同じ位置にある頂点でも面ごとに照明用法線が異なる。
それをそのまま押し出すと面同士が離れるため、`MeshRenderer::SetModel` で
アウトライン専用の頂点コピーを一度だけ作成する。

同一モデル内で座標が完全一致する頂点をグループ化し、法線の方向を平均化・正規化して全頂点へ共通で設定する。
三角形分割や UV 境界によって複製された同じ法線方向は重複して数えない。
材質の境界を跨いでも同じ方向へ押し出すが、近いだけの座標はまとめないため薄い面の表裏を誤結合しない。
法線がない場合や正反対の法線が打ち消し合う場合は、グループ全体の押し出しを 0 にする。

元の頂点順序、座標、UV、色、インデックス、サブセットのオフセットは変えない。
通常用の `mVertexBuffer` と共有 `StaticMesh` の照明用法線はそのままなので、金属の角の陰影を維持できる。
モデル切り替え時に専用バッファも再作成し、毎フレームの平滑化は行わない。

## 利用方法

対象の MeshRenderer の編集画面で `Outline Enabled` をオンにする。
`Outline Width (local units)` と `Outline Color` は実行中も変更でき、シーン JSON に保存される。
旧シーンは既定で無効。干渉判定に連動させる場合は既存のゲーム側処理から API を呼ぶ。

```cpp
if (auto* mesh = target->GetComponent<MeshRenderer>())
{
    mesh->SetOutlineWidth(0.03f);
    mesh->SetOutlineColor(DirectX::SimpleMath::Color(1.0f, 0.8f, 0.0f, 1.0f));
    mesh->SetOutlineEnabled(true);
}
```

解除は `SetOutlineEnabled(false)`。太さ 0 でも追加描画しない。
負数・NaN・無限大の太さは setter で 0 にする。
JSON キーは `OutlineEnabled`、`OutlineWidth`、`OutlineColor: {r, g, b, a}`。

太さはピクセル単位ではなく、モデルのローカル座標単位。Transform の拡大率や視点距離で画面上の太さが変わる。
閉じた立体を想定する。頂点位置そのものが離れている継ぎ目や開いた面の穴は補修しない。
同じモデル内の完全に同位置に重ねた別部品も同じグループになるため、そのような形状は専用メッシュ等の調整が必要になる場合がある。
テクスチャの透明部分ではなくメッシュ形状を縁取る。
今回の設定追加は静的モデルの `MeshRenderer` が対象で、`SkeletalMeshRenderer` には追加していない。

## 検証

Visual Studio の Developer PowerShell で、リポジトリ直下から実行する。
テストはアプリの Debug x64 オブジェクトを再利用するため、必ずアプリを先にビルドする。

```powershell
msbuild DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj /p:Configuration=Debug /p:Platform=x64 /m
$appIntDir = msbuild DirectXFrameworkVer2/DirectXFrameworkVer2.vcxproj /p:Configuration=Debug /p:Platform=x64 -getProperty:IntDir
$appObjectDir = [IO.Path]::GetFullPath((Join-Path "$PWD/DirectXFrameworkVer2" $appIntDir.Trim()))
msbuild tests/OutlineSmokeTest.vcxproj /p:Configuration=Debug /p:Platform=x64 "/p:AppObjectDir=$appObjectDir" /m
Set-Location DirectXFrameworkVer2
$env:PATH = "$PWD;$env:PATH" # アプリに同梱した assimp DLL を探索できるようにする
../x64/OutlineSmokeTest/OutlineSmokeTest.exe
```

`OutlineSmokeTest` はウィンドウを表示せず D3D11 の描画結果を読み戻す。
縁の画素、太さ・色の反映、モデル内側の不変性、ゼロ・不正な太さと透明色のスキップ、
手前の深度による遮蔽、後続モデルとの描画順、前面カリング、変更した GPU 状態の復元を検証する。
面ごとに頂点法線を分離した箱で従来の輪郭欠落を再現し、平滑化後に輪郭が現れることも確認する。
ロッカー本体と扉の実 OBJ を Assimp で読み込み、同一位置の押し出し方向がすべて一致すること、
元データ・UV・色・頂点数が不変であることを検証する。
