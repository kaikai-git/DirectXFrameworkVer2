#pragma once
#include "Component.h"
#include	<SimpleMath.h>
using namespace DirectX::SimpleMath;
class Transform;
class CameraComponent : public Component
{
	DECLARE_COMPONENT(CameraComponent)

private:
	/** @brief Transformの代わりに描画へ使う、表示専用の視点 */
	struct ViewOverride
	{
		Vector3 position;				//視点のワールド座標
		Vector3 forward;				//視線方向の単位ベクトル
		float horizontalFovDegrees;		//画面の左右端に対応させる水平視野角（度）
		float nearPlane;				//ニアクリップまでの距離
	};

Matrix mViewMatrix{};
Matrix mProjMatrix{};		//プロジェクション行列
	ViewOverride mViewOverride{};
	bool mHasViewOverride = false;	//SetCameraでTransformの代わりにmViewOverrideを使うか
public:
	// SceneViewのフォーカス距離の計算でも同じ値を使うため、射影行列の縦の視野角を公開する
	static constexpr float FieldOfViewDegrees = 45.0f;	//縦の視野角（度）
	static constexpr float NearPlane = 1.0f;			//ニアクリップまでの距離
	// 水平視野角が180度へ近づくとtanが発散して射影行列が破綻するため、上書きで指定できる水平視野角の上限を設ける
	static constexpr float MaxOverrideHorizontalFovDegrees = 150.0f;

	CameraComponent(GameObject* owner, int updateOrder = 100);
	void Draw(Renderer* renderer)override;
	void SetCamera(Renderer* renderere);

	/**
	 * @brief Transformを動かさずに、指定した視点から描画させる
	 *
	 * 敵の視点などを一時的に映すためのもの。Transformは変更しないため、解除すれば元の視点へ戻る。
	 * 視線が真上・真下を向く場合は上方向が定まらないため、水平に近い視線で使うこと。
	 * @param position 視点のワールド座標
	 * @param forward 視線方向。長さは問わないが、ゼロベクトルは不可
	 * @param horizontalFovDegrees 画面の左右端に対応させる水平視野角（度）。MaxOverrideHorizontalFovDegreesを超える分は切り詰める
	 * @param nearPlane ニアクリップまでの距離
	 */
	void SetViewOverride(const Vector3& position, const Vector3& forward, float horizontalFovDegrees, float nearPlane);
	void ClearViewOverride() { mHasViewOverride = false; }
	bool HasViewOverride() const { return mHasViewOverride; }

	/**
	 * @brief 水平視野角が画面の左右端にちょうど収まる、縦の視野角を求める
	 * @param horizontalFovRadians 水平視野角（ラジアン）
	 * @param aspectRatio 画面の横幅 / 縦幅
	 * @return 射影行列へ渡す縦の視野角（ラジアン）
	 */
	static float CalculateVerticalFov(float horizontalFovRadians, float aspectRatio);


	const Matrix& GetViewMatrix() const { return mViewMatrix; }
	const Matrix& GetProjectionMatrix() const { return mProjMatrix; }
	//void LoadComponent(const nlohmann::json& compJson) override;
};
