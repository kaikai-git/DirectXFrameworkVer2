#pragma once
#include "Component.h"

/**
 * @brief NavMeshを生成するステージに対してアタッチする
 */
class NavMeshSurface : public Component
{
public:
    NavMeshSurface(GameObject* owner, const int& updateOrder = 0);

    bool Build();

    void LoadComponent(const nlohmann::json& compJson)override;       //コンポーネント情報の読み込み
    nlohmann::json SaveComponent()override;                    //コンポーネント情報の保存
    void DebugComponent()override;
};

