# 古時計に分針を取り付けるギミック

時計の表示と演出音は `GrandfatherClock` コンポーネントが管理します。分針の取得・所持・消費には既存の `ItemComponent` を使います。演出音のアセットは `assets/Sound/SE/SE_Clock.wav`（アセットキー `SE_Clock`）です。

## 設定済みの内容

`GrandfatherClock_v04` はルートを **Interactable** にし、`GrandfatherClock` を追加済みです。`GIMMICK_ClockMinuteHandSocket_004` の子に、表示用の `InstalledMinuteHand` を配置しています。表示用の針は `clock_v04_MinuteHand_GEO` を使い、`ItemComponent` とコライダーは付けていません。`InstalledHandObject` はその子を参照し、初期状態の `IsHandInstalled` はオフです。

分針アイテムの `ClockMinuteHand_v04` は `ItemId` が `clock_minute_hand` で、成功時の消費はオンです。拾ったときに見えるよう、ワールドと所持中の表示倍率は 5 に設定しています。`TestScene.json` にはプレイヤーの近くに時計と分針をそれぞれ 1 個配置済みです。

## TestScene での確認

1. Play し、開始位置の少し前にある分針を見て Space で拾います。
2. 必要ならホイールで分針のスロットを選びます。
3. 時計を見て左クリックします。ゲームパッドでは取得が X、使用が右ショルダーです。

成功すると時計側の針が表示され、手持ちの分針が消費され、`ClockChime` が時計の位置から鳴ります。この音は敵の聴覚には通知されません。別のアイテムや取り付け済みの時計では使用に失敗し、アイテムは手元に残ります。Play を Stop すると、保存されている未装着状態に戻ります。

時計のプレハブ構成を今後変更するときは、ルートで **Save as Prefab** を実行して `GrandfatherClock_v04` を上書きし、**Update All Instances In Scene** で配置済みの時計へ反映します。
