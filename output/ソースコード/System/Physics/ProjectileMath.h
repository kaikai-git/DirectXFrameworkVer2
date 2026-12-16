#pragma once
#include <SimpleMath.h>

/**
 * @brief 重力だけが働く投擲物の初速と軌道を求める計算
 *
 * 実際の飛行と予測線で同じ式を使い、両者の軌道がずれないようにするため、状態を持たない関数としてまとめる。
 */
namespace ProjectileMath
{
    /** @brief 飛行中のある瞬間の位置と速度 */
    struct ProjectileData
    {
        DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;
        DirectX::SimpleMath::Vector3 velocity = DirectX::SimpleMath::Vector3::Zero;
    };

    /**
     * @brief 前方向と投擲設定から、投げ始める瞬間の速度を求める
     *
     * 水平方向は前方向に従い、上下の角度は前方向のピッチへthrowAngleを足して決める。
     * @param forward 投げる人の前方向。Y成分をピッチとして使用する
     * @param throwAngle ピッチへ加える角度（度）。正の値ほど上向きに投げる
     * @param throwForce 初速の大きさ
     * @return 投擲開始時の速度。前方向を取得できない場合はゼロベクトル
     */
    DirectX::SimpleMath::Vector3 CalculateInitialVelocity(
        const DirectX::SimpleMath::Vector3& forward,
        float throwAngle,
        float throwForce);

    /**
     * @brief 等加速度運動の式で、投擲物の位置と速度を指定した時間だけ進める
     *
     * 刻み幅によらず同じ放物線上の点を返すため、フレーム時間が変動する実投擲と固定刻みの予測線で経路がずれない。
     * @param data 進める前の位置と速度
     * @param gravity 重力加速度
     * @param elapsedTime 進める時間
     * @return 進めた後の位置と速度
     */
    ProjectileData AdvanceFlight(const ProjectileData& data, float gravity, float elapsedTime);
}
