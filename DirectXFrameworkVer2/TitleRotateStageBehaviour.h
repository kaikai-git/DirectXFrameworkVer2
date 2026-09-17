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
     * @brief モデルの見た目の中心を保ちながらY軸回転させる
     * @param deltaTime 前フレームからの経過時間
     */
    void Update(float deltaTime) override;

private:
    Transform* transform = nullptr;
    DirectX::SimpleMath::Vector3 mPivotOffset{};
    DirectX::SimpleMath::Vector3 mPivotPosition{};
    DirectX::SimpleMath::Vector3 mBaseRotationEuler{};
    float mElapsedYawRadians = 0.0f;
    float rotateSpeed = 0.5f; // 回転速度（ラジアン/秒）
};
