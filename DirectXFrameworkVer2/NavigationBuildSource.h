#pragma once
#include <memory>
#include <SimpleMath.h>

class StaticMesh;
/**
 * @brief NavMesh生成に使用する1つのモデルと配置情報
 */
struct NavigationBuildSource
{
    /// @brief NavMesh生成元となる形状
    std::shared_ptr<const StaticMesh> mesh;

    /// @brief モデルの移動・回転・拡大縮小を表す行列
    DirectX::SimpleMath::Matrix worldMatrix =
        DirectX::SimpleMath::Matrix::Identity;
};




