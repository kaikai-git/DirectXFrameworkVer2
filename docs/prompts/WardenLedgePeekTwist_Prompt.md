# タスク: Warden_Ledge_Peek のクリップで前腕がつぶれる不具合を直す（forearm_twist のキー抜け）

DirectX11 自作エンジン（`D:\GitHub\DirectXFrameworkVer2`、VS2022 / C++20 / Debug x64）のアニメーション素材の修正です。
C++ を変更するときは、作業前に必ず `AGENTS.md`（コメント規約・命名規約）を読み、すべての変更で守ってください。
コミットはしないでください（ユーザーが確認してから行います）。

## 背景

- Warden（敵）が家具に左手をついて覗き込む動きを実装中です。左腕のIK（`SkeletalMeshRenderer::SetLimbIK`）は実装済みです。
- 手を壁につくクリップ `Warden_Ledge_Peek_v39` を再生すると、左の前腕がつぶれたり、肘から外へ帯のように伸びたりします。**IKを掛けなくても起きます**（特に1.35秒前後がひどい）。

## 原因（調査済み。作業前に自分でも確かめること）

1. **v39 では `forearm_twist.L` と `forearm_twist.R` にアニメーションが無い。**
   - `Warden_Ledge_Peek_v39_preview.blend` のアクション `Warden_Ledge_Peek_v39` に、この2本の骨のFカーブが1本も無い。拘束も付いていない。
   - `Warden_Ledge_Peek_v39.fbx` ではFカーブが10本あるが、値はすべて一定。
   - `Warden_Idle_v26.fbx`・`Warden_Kitchen_Work_Loop_v26.fbx`・`Warden_Cross_Roar_v38.fbx` では、この2本も動いている。
2. `forearm_twist.L` は `upper_arm.L` の子で、`forearm.L` の子ではない（右も同じ）。付け根は肘と同じ位置。キーが無いと上腕に付いたまま動かず、肘を曲げても上腕の向きに残る。
3. 左前腕のウェイト（`Warden_Mesh_v30.fbx`）。手首側の皮は、ほぼ `forearm_twist.L` だけで動く。

   | 前腕の場所 | ウェイト |
   |---|---|
   | 肘の近く | forearm.L 0.78・upper_arm.L 0.21 |
   | 真ん中 | forearm.L 0.62・forearm_twist.L 0.38 |
   | 手首の近く | forearm_twist.L 0.92 |
   | 袖口 | hand.L 0.62・forearm_twist.L 0.38 |

   ウェイトは正常なので、**ウェイトは変えない**。
4. エンジンで測った「ねじれの骨と前腕の変形の差」（バインドポーズからの変形の差の回転角。測り方は下の「変形の差の定義」）。

   | クリップ | 肘の曲がり | ねじれの骨と前腕の差 |
   |---|---|---|
   | v39 | 20〜107° | **肘の曲がりと同じ 20〜107°**（1.35秒で107°） |
   | Player_Overhead_v26 | 82〜111° | 12° |
   | DragWalk_v30・Idle_v26 | 20〜27° | 12〜14° |
   | Cross_Roar_v38 | 53〜83° | 11〜14° |
   | Kitchen_Work_Loop_v26 | 33〜80° | 34〜43° |

### 変形の差の定義

皮の変形に効くのは、骨が「バインドポーズからどれだけ動いたか」です。2本の骨A・Bについて、次の行列の回転角を「変形の差」とします。0なら、2本はバインドポーズのときと同じ関係のまま動いています。

- エンジン（SimpleMathは行ベクトルに右から掛ける）:
  `BindA^-1 × (WorldA × WorldB^-1) × BindB`
  - `WorldX` は `SkeletalMeshRenderer::TryGetNodeWorldMatrix` で取った骨のワールド行列。
  - `BindX` は `SkeletalMesh::GetBindNodeMatrix(FindNodeIndex(名前))`。
  - 縮尺が掛かっているので、行列の1〜3行目を正規化してから回転角（`acos((trace − 1) / 2)`）を求める。
- Blender（列ベクトル）: `D_X = pose_bone.matrix @ bone.matrix_local.inverted()` として、`D_A.inverted() @ D_B` の回転角。

## ゴール

- `forearm_twist.L` と `forearm_twist.R` が、`forearm.L`・`forearm.R` の曲がりについていく新しいクリップ **`Warden_Ledge_Peek_v40`** を作る。ほかの骨の動きは v39 と同じにする。
- 同じ抜けを見つけられるテストを `tests/LimbIKTests.cpp` に足し、テストで使うクリップを v40 にする。

## 決定済みの仕様（変更する場合はここを書き換えてから渡す）

1. 新しいファイルは同じフォルダ（`DirectXFrameworkVer2/assets/Model/Enemy/Warden_v26/`）に置く。
   - `Warden_Ledge_Peek_v40.fbx`
   - `Warden_Ledge_Peek_v40_preview.blend`
   - v39 の2ファイルは比較のために残す（消さない・上書きしない）。
   - `AssetRegistry` は `assets/Model` 以下を再帰的に探し、ファイル名（拡張子なし）で登録するので、登録の作業は要らない。
2. `forearm_twist.L` / `.R` の回転は、各フレームで `forearm.L` / `.R` の**ローカル空間の回転と同じ**にする。
   - 方法の例：Copy Rotation 拘束（ターゲット `forearm.X`、ターゲット・オーナーともローカル空間）を付ける → 2〜146フレームを Visual Keying でベイク → 拘束を外す。
   - 2本の骨は付け根が同じで向きもほぼ同じなので、ローカルの回転をそろえれば、バインドポーズのときと同じ関係のまま動く。
   - 手首のひねりの分担（ロールを足すこと）はしない。
   - 位置・スケールのキーは v39 のまま（一定）でよい。
3. ほかの骨のキー、フレーム範囲（2〜146、30 fps、4.8秒）、時間は変えない。手の動きの時刻（手を伸ばし始める0.55秒・置く1.35秒・離し始める3.93秒・戻る4.65秒）がずれないこと。
4. FBX の中身は v39.fbx と同じにする。
   - 中身は Armature `WARDEN_RIG` だけ。メッシュやプレビューの台（`Preview | ledge`）は含めない。
   - アクションは1つ。v39 を読み込むと `WARDEN_RIG|Scene|Scene`、範囲は2〜146。
   - 書き出し設定は v39 と同じにする。v39 は Blender 2.93.4 の FBX 書き出し（`Blender (stable FBX IO) - 2.93.4`）で作られているが、書き出しのスクリプトは残っていない。そのため、まず **v39 の preview .blend を何も変えずに書き出した結果が v39.fbx と一致する設定** を探し（下の手順2）、その設定で v40 を書き出す。
5. 作業に使った Blender のスクリプトは同じフォルダに残す。
   - 名前の例：`fix_ledge_peek_twist_v40.py`、`verify_ledge_peek_v40.py`
   - ほかのモデルのフォルダにも `build_*.py`・`verify_*.py` がある。
   - 一度きりの比較用スクリプトは残さなくてよい。
6. `tests/LimbIKTests.cpp` で使うクリップ名を `Warden_Ledge_Peek_v40` に変える。
7. ウェイト、メッシュ（`Warden_Mesh_v30.fbx`）、ほかのクリップは変更しない。

## 手順

### 1. 原因の再確認（Blender）

- Blender は `C:\Program Files\Blender Foundation\Blender 2.93\blender.exe`。`-b --python スクリプト -- 引数` で動かす。この環境には Python と Node が無く、Blender の Python だけが使える。
- v39.fbx と preview .blend で、`forearm_twist.L` / `.R` のFカーブが動いていないことを確かめる。
- 比較として、Idle_v26.fbx では動いていることを確かめる。

### 2. 書き出し設定を決める

1. v39 の preview .blend を開き、何も変えずに一時フォルダへ FBX を書き出す。
2. 書き出したFBXと v39.fbx を、それぞれ空のシーンへ読み込んで比べる。
   - オブジェクトの種類と数、骨の数と名前と親子
   - アクションの範囲と fps
   - 全フレーム・全骨の `pose_bone.matrix`（アーマチュア空間）の最大差
3. 最大差が 1e-4 以下になる設定を探す。見つからない場合は、どこが違うかを報告して止まる（推測で進めない）。

### 3. v40 を作る

1. preview .blend を `Warden_Ledge_Peek_v40_preview.blend` として別名で保存する。
2. アクション名は `Warden_Ledge_Peek_v40` にする。
3. `forearm_twist.L` / `.R` に、仕様2のとおりキーを入れる。
4. 手順2の設定で `Warden_Ledge_Peek_v40.fbx` を書き出す。

### 4. Blender での検証（`verify_ledge_peek_v40.py`）

v39.fbx と v40.fbx を読み込み、2〜146の全フレームで次を確かめて、数値を出力する。

- `forearm_twist.L` / `.R` 以外のすべての骨で、`pose_bone.matrix` の差が 1e-4 以下。
- `forearm_twist.L` / `.R` と `forearm.L` / `.R` の変形の差が、すべてのフレームで 1° 以下（v39 では最大107°）。

### 5. エンジンでの検証

1. **テストを足す**：`tests/LimbIKTests.cpp` に、クリップの中でねじれの骨が前腕と一緒に動いていることを確かめるテストを足す。
   - 時刻 0.3・0.8・1.35・2.0・2.5・3.2・3.93・4.4 秒で、左右それぞれ `forearm_twist.X` と `forearm.X` の変形の差（上の定義）が **15°以下** であることを確かめる。
   - 15°は、Overhead・DragWalk・Idle・Roar（10〜14°）が通り、v39（最大107°）が落ちる値。Kitchen_Work_Loop（34〜43°）は手首のひねりを大きく分担させているため超えるが、このテストは v40 だけを測るので問題にしない。
   - IKは掛けずに測る（IKは2本に同じ回転を掛けるので、この差を変えない）。
   - 既存のテストと同じく、Doxygen の関数コメント、「なぜ」を書いたコメント、英語の `Require` メッセージで書く。ファイルは BOM付きUTF-8・CRLF。
   - 足したテストが、クリップ名を一時的に v39 に戻すと失敗することも確かめる（確かめたら v40 に戻す）。
2. **ビルド**：Debug x64 でビルドする。MSBuild は VS 2022 のものを使う（VS 18 も入っているが、使うと VS 側で全ファイルの作り直しが起きる）。
   ```
   "C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\amd64\MSBuild.exe" DirectXFrameworkVer2\DirectXFrameworkVer2.vcxproj /p:Configuration=Debug /p:Platform=x64 /p:SolutionDir=D:\GitHub\DirectXFrameworkVer2\
   ```
3. **テストを流す**：
   ```
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\RunLimbIKTests.ps1
   powershell.exe -NoProfile -ExecutionPolicy Bypass -File tests\RunSkeletalMeshTests.ps1
   ```
   - `LNK1104`（exe を開けない）は一時的なロックなので、流し直す。
   - ユーザーがゲームを起動しているとリンクに失敗するので、その場合は伝える。

### 6. 報告

次を報告する。

- 作った・変えたファイル
- 決めた書き出し設定
- 手順4の数値
  - ねじれの骨以外の最大差
  - ねじれの骨と前腕の変形の差の最大値（v39 と v40）
- テストの結果
  - 足したテストが v39 で落ち、v40 で通ること
- ユーザーがエディターで見た目を確かめる方法
  - DebugScene の Enemy で Animation を `Warden_Ledge_Peek_v40` にし、Animation Events のタイムラインを1.35秒と2.5秒に合わせて、左右の前腕がつぶれていないかを見る。
  - Limb IK Preview の Wrist Offset の Y を −2〜+2 で動かしても崩れないかを見る。
  - 試した後は Animation を元に戻してからシーンを保存すること。

## 補足

- この不具合は、これから作る低い家具用のクリップ（覗き込みの設計の③）でも起きうる。新しいクリップでも `forearm_twist.L` / `.R` にキーを入れること。
- DebugScene の Warden は縮尺 0.14（AlphaScene は 0.1694）。DebugScene では、v39 の壁の高さが足元から 18.29 になる。
