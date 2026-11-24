#pragma once
#include <SimpleMath.h>
#include <string>
#include <vector>

/** @brief 家具のワールド空間での遮断範囲 */
struct NavigationObstacleVolume
{
    std::string ownerID;
    std::vector<DirectX::SimpleMath::Vector2> footprint; ///< ワールドXZ平面上の反時計回りの凸多角形
    float minY = 0.0f;
    float maxY = 0.0f;
};
