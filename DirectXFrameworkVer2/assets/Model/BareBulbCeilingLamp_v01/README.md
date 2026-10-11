# 古い裸電球の天井照明 v01

参照画像の、丸い暗い金属台座・ソケット・白く曇った裸電球をもとにしたモデルです。既存ドアや木板と同じ、粗いドット状の画像で黒ずみ、錆、摩耗、ガラスの汚れを表現しています。台座のネジとソケットの溝は画像で表現し、頂点を電球の輪郭へ配分しています。

## ファイル

- `bare_bulb_ceiling_lamp_v01.blend`：制作データ。`BareBulbCeilingLamp_v01`シーンで確認できます。
- `GEO_BareBulbCeilingLamp_001.fbx`：台座・ソケットと電球を含む表示用全体。2メッシュ・2マテリアル。
- `COL_BareBulbCeilingLamp_001.fbx`：当たり判定専用の箱。描画には使用しません。
- `textures/T_BareBulbCeilingLamp_001.png`：画像アトラス。FBXから相対参照し、Blenderにも埋め込み済みです。
- `preview_lamp_v01.png`：台座の下側から見た確認画像。
- `lamp_manifest_v01.json`、`assimp_validation_v01.json`：寸法と検証結果。
- `build_lamp.py`、`verify_assimp.py`：制作と読み込み検証のスクリプト。

## 原点・寸法

原点は台座の天井側中央です。電球はBlenderの-Z、DirectXの-Yへ伸びます。壁へ付ける場合は、この取付面を壁に合わせて回転させてください。

設計上の台座直径は15cm、天井面から電球先端までは14.5cm、電球直径は6.8cmです。八角形の台座の実際の外接寸法は約13.86cmです。既存家具と同じ倍率2.9806247を頂点へ焼き込み済み。DirectXでの表示用寸法は約0.41306 × 0.43219 × 0.41306エンジン単位です。

HouseDoor_Standardなどの現在のプレファブと合わせて単独配置する場合は追加Scale 5.3を目安にします。同倍率の親オブジェクトの子へ置く場合は、ローカルScale 1を使用してください。

## 検証

| 用途 | Blender頂点数 | Assimp読み込み後 | 三角形数 |
|---|---:|---:|---:|
| 台座・ソケット | 28 | 84 | 48 |
| 電球 | 26 | 112 | 48 |
| 表示用合計 | 54 | 196 | 96 |
| 当たり判定 | 8 | 24 | 12 |

表示用全体で200頂点以下です。プロジェクトのAssimp DLLと読み込みフラグで、法線、三角形化、表示用UV、Diffuse画像参照を確認しました。Blenderの非多様体辺と面積ゼロの面はともに0です。電球の法線を明示して、少ない面数でもガラスの丸みがつながるようにしています。Blenderのレンダーを確認済み。DirectX実画面での確認は行っていません。

画像は組み込みimage_genで生成しました。最終プロンプトは`imagegen_prompt.txt`です。画像補間はClosest。照明の影響を受ける表示モデルとして作成し、電球マテリアルの自己発光は初期状態で無効です。

## プレファブ

`Json/Prefabs/BareBulbCeilingLampPrefab.prefab.json`に照明のプレファブを用意しました。

- 親`BareBulbCeilingLampPrefab`：表示用モデル・影・BoxCollider・Transform。取付面中央を原点とし、既存家具に合わせたScale 5.3です。
- 子`BulbLight`：Transform・LightComponent。電球中央付近のローカル座標`(0, -0.29806247, 0)`に配置し、親の移動・回転・拡縮に追従します。

LightComponentは有効なPointライト、暖色`(1.0, 0.85, 0.65)`、Intensity 4.0、Range 23.5を初期値に設定しています。子のInspectorから明るさ・色・範囲を調整できます。Rangeはワールド空間の距離で、親のScaleでは自動拡縮されません。BoxColliderは当たり判定用FBXの範囲を覆う単純な箱です。

同じ倍率の建物の子として配置する場合は、親側で倍率が掛かるためプレファブのローカルScaleを1に変更してください。シーンへの配置やスイッチによる点灯制御は含みません。
