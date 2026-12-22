#pragma once
#include <unordered_map>
#include "IEnemyState.h"
#include <memory>
struct EnemyAIContext;

/** @brief 敵の行動を切り替えるため、巡回や追跡などのステートを区別する */
enum class EnemyStateType
{
	Patrol,      ///< 巡回地点や未確認の場所を回る
	Chase,       ///< 発見したプレイヤーを追いかける
	Idle,        ///< その場で待機する
	Investigate, ///< 物音がした場所を調べる
	Search,      ///< 見失ったプレイヤーを捜す
	Attack,      ///< 進路を塞ぐ物を鉈で壊す
	Cook,        ///< キッチンで調理し、物音を聞くと調査に向かう
	Touched,     ///< 体に当たった物が飛んできた方向へ振り向く
	Grab,        ///< 接触したプレイヤーを掴む
};

/**
 * @brief 敵が現在どのステートで動いているかを管理し、
 * ステートの生成・更新・切り替えを行うクラス
 */
class EnemyStateMachine
{
public:
    /**
     * @brief ステートを登録し、最初のステートを開始する
     * @param newContext 各ステートが参照する敵の情報
     * @param initialState 最初に開始するステート。調理から始めるかどうかなど、敵の設定によって異なる
     */
    void Init(EnemyAIContext* newContext, EnemyStateType initialState);

    /**
     * @brief 知覚による割り込みを先に評価し、割り込みが無ければ現在のステートを更新する
     * @param deltaTime 前フレームからの経過時間
     */
    void Update(float deltaTime);
    void ChangeState(EnemyStateType nextState);
    EnemyStateType GetCurrentState()const { return mCurrentStateType; }
private:
	EnemyStateType mCurrentStateType = EnemyStateType::Patrol;
    
    void RegisterStates(EnemyAIContext* newContext);

    /**
     * @brief 起きている割り込みを優先度の高い順に調べ、現在のステートが受け付けたものへ遷移する
     * @return 割り込みによって遷移した場合はtrue
     */
    bool TryInterrupt();

    EnemyAIContext* mContext = nullptr; //割り込みの判定でBlackboardの知覚を読むために保持する

    std::unordered_map<EnemyStateType, std::unique_ptr<IEnemyState>> mStates;

    IEnemyState* mCurrentState = nullptr;   //現在のステート
};

