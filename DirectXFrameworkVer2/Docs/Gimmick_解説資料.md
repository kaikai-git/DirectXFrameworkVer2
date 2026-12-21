# 古時計に分針を取り付けるギミック

> 旧仕様の資料です。現在のゲームからは古時計と分針の配置、取り付け処理、鐘の演出を削除しています。

時計の表示と演出音は `GrandfatherClock` コンポーネントが管理します。分針の取得・所持・消費には既存の `ItemComponent` を使います。演出音のアセットは `assets/Sound/SE/SE_Clock.wav`（アセットキー `SE_Clock`）です。

## 設定済みの内容

`GrandfatherClock_v04` はルートを **Interactable** にし、`GrandfatherClock` を追加済みです。`GIMMICK_ClockMinuteHandSocket_004` の子に、表示用の `InstalledMinuteHand` を配置しています。表示用の針は `clock_v04_MinuteHand_GEO` を使い、`ItemComponent` とコライダーは付けていません。`InstalledHandObject` はその子を参照し、初期状態の `IsHandInstalled` はオフです。

分針アイテムの `ClockMinuteHand_v04` は `ItemId` が `clock_minute_hand` で、成功時の消費はオンです。拾ったときに見えるよう、ワールドと所持中の表示倍率は 5 に設定しています。`TestScene.json` には時計と分針をそれぞれ 1 個配置済みです。

## TestScene での確認

1. Play し、配置した分針を見て Space で拾います。
2. 必要ならホイールで分針のスロットを選びます。
3. 時計を見て左クリックします。ゲームパッドでは取得が X、使用が右ショルダーです。

成功すると時計側の針が表示され、手持ちの分針が消費され、`ClockChime` が時計の位置から鳴ります。取り付け後は Play 中に 10 秒間隔で同じ音を鳴らします。間隔は時計の `Chime Interval (s)` で変更・保存できます。音は単発再生で、現在の `SoundDatabase.json` 設定では敵の聴覚にも通知されます。別のアイテムや取り付け済みの時計では使用に失敗し、アイテムは手元に残ります。Play を Stop すると、保存されている未装着状態に戻ります。

時計のプレハブ構成を今後変更するときは、ルートで **Save as Prefab** を実行して `GrandfatherClock_v04` を上書きし、**Update All Instances In Scene** で配置済みの時計へ反映します。

# 電気スイッチで照明を切り替えるギミック

壁スイッチを調べるたびに、紐付けた照明のオン・オフを切り替えます。スイッチは `LightSwitch`、紐付けと点灯状態は `LightCircuit` が管理します。

## 構成

| Component | 置く場所 | 設定 |
|---|---|---|
| `LightSwitch` | スイッチのルート | `Button Object`（傾けるボタン）、`Button On Rotation` / `Button Off Rotation`（点灯・消灯時のボタンの角度） |
| `LightCircuit` | ランプとスイッチの親、またはプレハブではないオブジェクト | `Is On`（初期状態）、`Collect Children`（子孫のスイッチとライトを自動で含める）、`Switches` / `Lights`（子孫以外を追加で紐付ける） |

## 基本の使い方：ランプとスイッチの複合プレハブ

ランプとスイッチが 1 組になったプレハブを配置するだけで、紐付けまで完了します。

| プレハブ | 中身 |
|---|---|
| `LightAndSwitchPrefab` | 天井ランプ（`CeilingLamp`）と壁スイッチ（`WallSwitch`） |
| `WallLightAndSwitchPrefab` | 壁掛けランプ（`WallLamp`）と壁スイッチ（`WallSwitch`） |

ルートの `LightCircuit` は `Collect Children` が有効なので、子にあるランプとスイッチが自動で同じ回路になります。プレハブ内で参照を持たないため、配置した数だけ独立した組になります。

1. プレハブ一覧から `LightAndSwitchPrefab`（または `WallLightAndSwitchPrefab`）を配置します。
2. ルートを動かしてランプの位置に合わせ、子の `WallSwitch` を壁の位置へ動かします。
3. ルートの `Is On` で開始時の状態を決めます。Edit 中もライトとボタンの向きにすぐ反映されます。

## 応用：プレハブ以外の組み合わせ

1 つの回路に複数のランプやスイッチを入れたい場合（廊下の両端のスイッチなど）は、プレハブではない空の GameObject に `LightCircuit` を追加し、ランプとスイッチをその子にします。子にできない離れた場所のものは、`Switches` と `Lights` の **Add** で追加します。`Lights` にランプのルートを指定すると、その子にある `LightComponent` もまとめて切り替えます。

## 動作

- スイッチを見て Space（ゲームパッドでは X）を押すと、そのスイッチを含むすべての回路が切り替わり、回路内のすべてのスイッチのボタンが同じ向きにそろいます。
- 押すたびにスイッチ音（`SE_LightSwitch`、ラベル `LightSwitch`）が 1 回鳴ります。どの回路にも入っていないスイッチでも鳴ります。
- 消灯したライトは描画と照度判定の両方から外れます。点灯するとプレイヤーが照らされ、敵から見つかりやすくなります。
- Play 中に切り替えた状態は、Stop すると保存されている `Is On` の状態に戻ります。

## 注意

- 1 つのライトを複数の回路に入れると、最後に反映した回路の状態で上書きされます。1 つのライトは 1 つの回路に入れてください。
- 回路に入れたライトの `LightComponent` の有効・無効は回路が管理します。Inspector でライトを直接オン・オフしても、回路の状態で上書きされます。
- 複合プレハブで **Update All Instances In Scene** を実行すると、子は作り直されます。インスタンスごとに動かした `WallSwitch` やランプの位置は、プレハブの位置に戻ります（ルートの位置は保持されます）。配置を調整した後は、複合プレハブの一括更新は避けてください。
- 複合プレハブの子は `LightSwitchPrefab` や `LightLampPrefab` のインスタンスではありません（入れ子のインスタンスがあると一括更新が中止されるため）。スイッチやランプのプレハブを変更しても複合プレハブには反映されないので、複合プレハブ側も同じように変更してください。
- ボタンの角度を変えるときは、スイッチのルートで `Button On Rotation` / `Button Off Rotation` を調整し、**Save as Prefab** と **Update All Instances In Scene** で反映します。
- どの回路にも入っていないスイッチを押すと、コンソールに警告が出ます。
- スイッチ音は初期設定では演出音だけで、敵には聞こえません。`SoundDatabase.json` の `LightSwitch` で `AffectsGameplay` を true にすると、スイッチの位置から `MaxDistance` の範囲で距離減衰し、敵の聴覚にも通知されます。
- `SoundDatabase.json` はラベル名ではなく並び順で各 SE に対応付けられます。新しい SE を追加するときは、`SE_LABEL` とこのファイルの両方で末尾に追加してください。
