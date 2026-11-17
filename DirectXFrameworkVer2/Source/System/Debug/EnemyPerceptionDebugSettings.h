#pragma once

/**
 * @brief 敵の知覚をデバッグ用に無効化する設定を、シーンの外で保持する
 *
 * 敵に気付かれずにステージを歩き回ったり、知覚に邪魔されずに巡回や調理を観察したりするための設定。
 * StopやリトライではシーンがJSONから作り直されるため、保存しないComponentのメンバに持たせると毎回初期値へ戻ってしまう。
 * かといってJSONへ保存すると、無効化したままの状態がシーンデータに残る。
 * そのためstaticに持たせ、シーンのJSONには保存せずにPlay/Stopをまたいで値を保持する。
 */
class EnemyPerceptionDebugSettings
{
private:
	static bool sIsPlayerVisionBlocked;	//敵が視覚でプレイヤーを見つけられないようにするか
	static bool sIsHearingMuted;		//敵が全ての音を聞かないようにするか
	// 敵が視界で周りの場所を確認しないようにするか。
	// プレイヤーの発見を止めるsIsPlayerVisionBlockedとは別にし、プレイヤーに気付かれない状態のまま、敵が見回った場所の記録を確かめられるようにする。
	static bool sIsAreaObservationBlocked;

public:
	/**
	 * @brief 敵が視覚でプレイヤーを見つけられない状態かを返す
	 * @return 視覚によるプレイヤーの発見を無効にしている場合はtrue
	 */
	static bool IsPlayerVisionBlocked();

	/**
	 * @brief 敵が視覚でプレイヤーを見つけられるかを切り替える
	 * @param isBlocked 視覚によるプレイヤーの発見を無効にする場合はtrue
	 */
	static void SetPlayerVisionBlocked(bool isBlocked);

	/**
	 * @brief 敵が音を一切聞かない状態かを返す
	 * @return 聴覚を無効にしている場合はtrue
	 */
	static bool IsHearingMuted();

	/**
	 * @brief 敵が音を聞くかを切り替える
	 * @param isMuted 聴覚を無効にする場合はtrue
	 */
	static void SetHearingMuted(bool isMuted);

	/**
	 * @brief 敵が視界で周りの場所を確認しない状態かを返す
	 * @return 場所の確認を無効にしている場合はtrue
	 */
	static bool IsAreaObservationBlocked();

	/**
	 * @brief 敵が視界で周りの場所を確認するかを切り替える
	 * @param isBlocked 場所の確認を無効にする場合はtrue
	 */
	static void SetAreaObservationBlocked(bool isBlocked);
};
