#pragma once

/**
 * @brief 敵が現在の行動を中断するか判断するため、割り込みのきっかけとなる知覚を区別する
 *
 * 発見や物音への反応を各ステートが個別に判定すると、知覚を増やすたびに全ステートへ同じ判定を足すことになり、
 * 優先順位もステートごとのifの並び順に散らばる。
 * そのため判定と優先順位はEnemyStateMachineに集め、各ステートは受け付けるかどうかだけを答える。
 */
enum class EnemyInterrupt
{
	PlayerDetected, ///< プレイヤーが見えている
	Touched,        ///< 体に物が当たった
	HeardSound,     ///< 物音を聞いた
	PlayerContact,  ///< 視認中のプレイヤーに接触し、掴める状態になった
};

/**
 * @brief エネミーのステートのインターフェイス
 */
class IEnemyState
{
public:
	virtual void EnterState() = 0;
	virtual void UpdateState(float deltaTime) = 0;
	virtual void ExitState() = 0;

	/**
	 * @brief 割り込みが起きたとき、このステートを中断して割り込み先のステートへ移ってよいか答える
	 *
	 * 割り込みが実際に起きたフレームにだけ呼ばれるため、Blackboardの最新の知覚を見て判断してよい。
	 * 攻撃や掴みのように最後までやり切るステートは、既定のまま何も受け付けない。
	 * @param interrupt 起きた割り込みの種類
	 * @return 中断して遷移してよい場合はtrue
	 */
	virtual bool AcceptsInterrupt(EnemyInterrupt interrupt) const { return false; }

	virtual ~IEnemyState() = default;
};
