#pragma once
#include <string>

/**
 * @brief 画面を敵の視点へ切り替えるデバッグ設定を、シーンの外で保持する
 *
 * プレイヤーが敵からどう見えているかを確かめるための設定。ウィンドウが今映しているカメラに適用されるため、
 * Play中はプレイヤーを操作しながら、Pause中はゲームを止めたまま確かめられる。
 * StopやリトライではシーンがJSONから作り直されてGameObjectのポインタが無効になるため、
 * 視点にする敵は保存データから復元されるUUIDで覚え、描画のたびにシーンから引き直す。
 * EnemyPerceptionDebugSettingsと同じ理由でstaticに持たせ、シーンのJSONには保存しない。
 */
class EnemyViewDebugSettings
{
private:
	static std::string sTargetUUID;	//視点にする敵のUUID。空なら敵視点は無効

public:
	/**
	 * @brief 画面を敵の視点にしているかを返す
	 * @return 視点にする敵が指定されている場合はtrue
	 */
	static bool IsEnabled();

	/**
	 * @brief 指定したUUIDの敵が、現在の視点に選ばれているかを返す
	 * @param uuid 判定する敵のUUID
	 * @return 敵視点が有効で、視点にしている敵と一致する場合はtrue
	 */
	static bool IsTarget(const std::string& uuid);

	static const std::string& GetTargetUUID();

	/**
	 * @brief 画面の視点にする敵を指定し、敵視点を有効にする
	 * @param uuid 視点にする敵のUUID
	 */
	static void SetTarget(const std::string& uuid);

	/** @brief 敵視点を解除し、画面を通常のカメラへ戻す */
	static void Clear();
};
