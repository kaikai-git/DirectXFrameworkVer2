# 古時計 v03

v02の長針・短針の幅を50%に細くした版です。
長さ、奥行きの厚み、回転軸、取付位置、ホラー向けの汚れテクスチャは維持しています。
長針の取得用コライダーも幅を50%に調整しました。

- 表示用：996三角形
- 長針の最大幅：40mm → 20mm
- 短針の最大幅：46mm → 23mm
- `grandfather_clock_v03.blend`：編集・確認用
- `clock_v03_Assembled_GEO.fbx`：完成形
- `clock_v03_Body_GEO.fbx`：本体と短針
- `clock_v03_MinuteHand_GEO.fbx`：原点を取付軸に合わせた長針
- `clock_v03_Pendulum_GEO.fbx`：原点を棒の上端に合わせた振り子
- `clock_v03_Body_COL.fbx` / `clock_v03_MinuteHand_COL.fbx`：簡易コライダー
- `clock_albedo_v03.png`：v02と同じ画像。FBXと同じフォルダに置いてください。

完成形と部品別モデルは同時に重ねて描画せず、どちらかを使用してください。
部品別では本体・長針・振り子を組み合わせます。
取付座標は `assembly_v03.json`（Blender座標）、寸法変更記録は `hand_width_changes_v03.json` にあります。
BlenderはZ-up、FBXはY-up、1単位＝1mです。
Assimpでの画像参照・UV・法線・三角形数の確認結果は `validation_v03.json` を参照してください。

v01とv02はそれぞれのフォルダに残しています。
