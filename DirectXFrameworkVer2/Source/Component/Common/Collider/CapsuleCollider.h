#pragma once
#include "Collider.h"

/**
 * @brief ローカルY軸を中心線とするカプセル形状のCollider
 *
 * 高さは上下の半球を含む全高、中心はローカル座標上の形状中心を表す。
 * Physics::Capsuleへ変換する際は、bottomとtopを円柱部分の中心線の両端として扱う。
 */
class CapsuleCollider : public Collider
{
	DECLARE_COMPONENT(CapsuleCollider)

public:
    /**
     * @brief CapsuleColliderを生成する
     * @param owner 所有するGameObject
     * @param updateOrder 更新順
     */
    CapsuleCollider(GameObject* owner, const int& updateOrder = 1);
    void StartRuntime()override;
    bool ValidateProperties(const nlohmann::json& values, std::string& error) const override;
    void OnPropertiesApplied(const std::vector<std::string>& changedKeys, PropertyUpdateSource source) override;

    /** @brief カプセルの半径を取得する */
    float GetRadius() const { return radius; }

    /** @brief 保存されている基準高さを取得する */
    float GetHeight() const { return height; }

    /** @brief ローカル座標上の形状中心を取得する */
    DirectX::SimpleMath::Vector3 GetCenter() const { return center; }

    /**
     * @brief カプセルの半径を設定する
     * @param value 新しい半径
     */
    void SetRadius(float value);

    /**
     * @brief カプセルの基準高さを設定する
     * @param value 上下の半球を含む全高
     */
    void SetHeight(float value);

    /**
     * @brief ローカル座標上の形状中心を設定する
     * @param x X座標
     * @param y Y座標
     * @param z Z座標
     */
    void SetCenter(float x, float y, float z);


    /**
     * @brief ローカル座標上の形状中心を設定する
     *
     * @param _center
     */
    void SetCenter(DirectX::SimpleMath::Vector3 _center);

    /**
     * @brief 保存値を変更せず、実行中だけカプセルの高さを変更する
     * @param value 実行時の高さ
     *
     * しゃがみのような状態遷移では一時的な形状変更が必要になるため、
     * シーンへ保存するheightとは分けて管理する。
     */
    void SetRuntimeHeight(float value) { runtimeHeight = value; }


    /**
     * @brief 所有GameObjectのTransformを使ってワールド空間のカプセルを取得する
     * @return ワールド空間上のカプセル
     */
    Physics::Capsule GetWorldCapsule() const;

    /**
     * @brief 指定したワールド行列を使ってワールド空間のカプセルを取得する
     * @param world カプセルへ適用するワールド行列
     * @return ワールド空間上のカプセル
     */
    Physics::Capsule GetWorldCapsule(const DirectX::SimpleMath::Matrix& world) const;

    /**
     * @brief レイとカプセルの交差を判定する
     * @param ray 判定するレイ
     * @param outDistance レイ開始位置から最初の交点までの距離
     * @return レイがカプセルと交差した場合はtrue
     */
    ColliderShape GetShape() const override { return ColliderShape::Capsule; }
    bool Raycast(const Physics::Ray& ray, float& outDistance) const override;

    /** @brief デバッグ表示が有効な場合にワールド空間のカプセルを描画する */
    void DrawDebug(Renderer* renderer) override;

    /** @brief カプセルの形状とデバッグ表示設定を編集する */
    void DebugComponent() override;

    /**
     * @brief JSONからカプセルの設定を読み込む
     * @param compJson コンポーネント設定
     */
    void LoadComponent(const nlohmann::json& compJson) override;


private:
    void FitToMeshBounds(const MeshBounds& bounds) override;
    float radius = 0.75f;                                  // カプセルの半径
    float height = 3.5f;                                   // 保存する基準高さ
    DirectX::SimpleMath::Vector3 center = DirectX::SimpleMath::Vector3::Zero; // ローカル座標上の形状中心
    float runtimeHeight = -1.0f;                           // 0以上の場合だけ一時的な高さとして使用する
};
