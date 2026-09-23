#pragma once
#include "Component.h"
#include <SimpleMath.h>

class Transform;

/**
 * @brief タイトル画面のステージを見た目の中心を軸に回転させる
 */
class TitleRotateStageBehaviour :
    public Component
{
	DECLARE_COMPONENT(TitleRotateStageBehaviour)

public:
    /**
     * @brief ステージ回転コンポーネントを作成する
     * @param owner コンポーネントを所有するゲームオブジェクト
     * @param updateOrder コンポーネントの更新順
     */
    TitleRotateStageBehaviour(GameObject* owner, const int& updateOrder = 2);

    /**
     * @brief Transformとメッシュから回転中心を初期化する
     */
    void Start() override;

    /**
     * @brief 外部からの移動を回転中心に反映し、モデルの見た目の中心を軸にY軸回転させる
     * @param deltaTime 前フレームからの経過時間
     */
    void Update(float deltaTime) override;




private:
    Transform* transform = nullptr;
    DirectX::SimpleMath::Vector3 mPivotOffset{};
    DirectX::SimpleMath::Vector3 mPivotPosition{};
    DirectX::SimpleMath::Vector3 mLastAppliedLocalPosition{}; // 自身の回転補正と外部からの移動を区別する基準位置
    DirectX::SimpleMath::Vector3 mBaseRotationEuler{};
    float mElapsedYawRadians = 0.0f;
    float rotateSpeed = 0.5f; // 回転速度（ラジアン/秒）
};
