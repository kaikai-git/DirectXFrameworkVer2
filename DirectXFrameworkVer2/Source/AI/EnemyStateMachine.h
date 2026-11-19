#pragma once
#include <unordered_map>
#include "IEnemyState.h"
#include <memory>
struct EnemyAIContext;

 enum class EnemyStateType
{
	Patrol,
    Chase,
    Idle,
    Investigate,    //音の鳴った方向に進む　 警戒度　低
    Search,         //プレイヤーを見失った 
    Alert,
	Attack,
	Cook,           //キッチンで調理している。古時計の鐘だけに気付いて徘徊へ移る
	Touched,        //体に物が当たり、飛んできた方向へ振り向いて様子をうかがう
};

/**
 * @brief ステートの種類を、InspectorやFPS自動テストの画面に出す名前へ変換する
 * @param stateType 変換するステートの種類
 * @return ステート名。未知の値なら"Unknown"
 */
const char* EnemyStateTypeToString(EnemyStateType stateType);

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

