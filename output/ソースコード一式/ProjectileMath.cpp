#include "ProjectileMath.h"
#include "MathUtility.h"
#include <algorithm>
#include <cmath>

namespace ProjectileMath
{
    DirectX::SimpleMath::Vector3 CalculateInitialVelocity(
        const DirectX::SimpleMath::Vector3& forward,
        float throwAngle,
        float throwForce)
    {
        //前方向を正規化し、Transformのスケールなどによって投げる速度が変化しないようにする
        DirectX::SimpleMath::Vector3 normalizedForward = forward;
        if (normalizedForward.LengthSquared() <= MathUtility::ZeroEpsilon)
        {
            return DirectX::SimpleMath::Vector3::Zero;
        }
        normalizedForward.Normalize();

        //XとZだけを残した方向は水平方向、Y成分は上下を向いている角度の計算に使用する
        DirectX::SimpleMath::Vector3 horizontalForward = normalizedForward;
        horizontalForward.y = 0.0f;
        if (horizontalForward.LengthSquared() <= MathUtility::ZeroEpsilon)
        {
            //真上または真下では水平方向を決められないため、+Zを補助方向として使用する
            horizontalForward = DirectX::SimpleMath::Vector3::UnitZ;
        }
        else
        {
            horizontalForward.Normalize();
        }

        //正規化した前方向のY成分から、水平面に対して向いているピッチ角を求める
        const float forwardPitchRadians = std::asin(std::clamp(normalizedForward.y, -1.0f, 1.0f));
        const float angleOffsetRadians = DirectX::XMConvertToRadians(throwAngle);
        // 真上・真下ちょうどへ投げると水平方向の成分が無くなり投げる向きが失われるため、±89度までに制限する。
        const float minimumPitchRadians = DirectX::XMConvertToRadians(-89.0f);
        const float maximumPitchRadians = DirectX::XMConvertToRadians(89.0f);
        const float throwPitchRadians = std::clamp(forwardPitchRadians + angleOffsetRadians, minimumPitchRadians, maximumPitchRadians);

        //前方向のピッチを含む投擲角度を水平成分と垂直成分へ分解し、それぞれに投げる力を掛ける
        const DirectX::SimpleMath::Vector3 horizontalVelocity = horizontalForward * (std::cos(throwPitchRadians) * throwForce);
        const DirectX::SimpleMath::Vector3 verticalVelocity = DirectX::SimpleMath::Vector3::Up * (std::sin(throwPitchRadians) * throwForce);
        return horizontalVelocity + verticalVelocity;
    }

    ProjectileData AdvanceFlight(const ProjectileData& data, float gravity, float elapsedTime)
    {
        // 重力だけが働く等加速度運動なので、経過時間から直接求めると計算の刻み幅による誤差が出ない。
        // p = p0 + v0 * t - g * t^2 / 2、 v = v0 - g * t
        ProjectileData nextData = data;
        nextData.position += data.velocity * elapsedTime;
        nextData.position.y -= 0.5f * gravity * elapsedTime * elapsedTime;
        nextData.velocity.y -= gravity * elapsedTime;
        return nextData;
    }
}
