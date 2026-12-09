#include "EditorPicking.h"
#include "GameObject.h"
#include "MeshRenderer.h"
#include "SkeletalMeshRenderer.h"
#include "Physics/MathUtility.h"
#include <cfloat>
#include <cmath>

using namespace DirectX::SimpleMath;

namespace EditorPicking
{
	/**
	 * @details
	 * - 画面の大きさが0なら位置を正規化できないため終了する
	 * - ピクセル座標を正規化デバイス座標へ移す
	 * - ビュー行列と射影行列を合成して逆行列を作り、ニアクリップ面とファークリップ面上の点をワールド空間へ戻す
	 * - 2点を結ぶ線分をレイとして返す
	 */
	std::optional<Physics::Ray> MakeRayFromScreen(
		const Matrix& view,
		const Matrix& projection,
		const Vector2& screenPosition,
		const Vector2& screenSize)
	{
		if (screenSize.x <= 0.0f || screenSize.y <= 0.0f)
		{
			return std::nullopt;
		}

		// 画面の左上を原点とするピクセル座標を、射影後の正規化デバイス座標（左下が(-1,-1)、右上が(1,1)）へ移す。
		// ピクセル座標は下へ行くほどyが増えるため、yは向きを反転する。
		const float ndcX = screenPosition.x / screenSize.x * 2.0f - 1.0f;
		const float ndcY = 1.0f - screenPosition.y / screenSize.y * 2.0f;

		// 行ベクトル規約ではワールド座標にビュー、射影の順で掛けるため、逆変換には合成した行列の逆行列を使う。
		const Matrix viewProjection = view * projection;
		const float determinant = viewProjection.Determinant();
		if (determinant == 0.0f || !std::isfinite(determinant))
		{
			return std::nullopt;
		}
		const Matrix inverseViewProjection = viewProjection.Invert();

		// D3Dの射影では深度0がニアクリップ面、1がファークリップ面に当たる。
		// Vector3::Transformは同次座標のwで割るため、透視投影を逆変換してもワールド空間の位置が得られる。
		const Vector3 nearPoint = Vector3::Transform(Vector3(ndcX, ndcY, 0.0f), inverseViewProjection);
		const Vector3 farPoint = Vector3::Transform(Vector3(ndcX, ndcY, 1.0f), inverseViewProjection);

		const Vector3 segment = farPoint - nearPoint;
		const float length = segment.Length();
		if (length <= MathUtility::ZeroEpsilon)
		{
			return std::nullopt;
		}

		Physics::Ray ray{};
		ray.origin = nearPoint;
		ray.direction = segment / length;
		ray.distance = length;
		return ray;
	}

	/**
	 * @details
	 * - 描画されないオブジェクト（破棄予定・非アクティブ・UI）を除く
	 * - 有効なMeshRendererとSkeletalMeshRendererについて、レイが最初に当たる面までの距離を求める
	 * - 全オブジェクトのうち、最も手前で当たったオブジェクトを返す
	 */
	GameObject* PickObject(const std::vector<GameObject*>& objects, const Physics::Ray& ray)
	{
		GameObject* nearestObject = nullptr;
		float nearestDistance = FLT_MAX;

		for (GameObject* object : objects)
		{
			// 非アクティブなオブジェクトは描画されず、UIは画面座標に置かれていてワールド空間のレイでは判定できない。
			if (!object || object->IsDestroyed() || !object->IsActive() || object->GetSpace() != GameObjectSpace::World)
			{
				continue;
			}

			float distance = 0.0f;
			// 無効なComponentは描画されないため、画面に見えている面だけを判定する。
			MeshRenderer* meshRenderer = object->GetComponent<MeshRenderer>();
			if (meshRenderer && meshRenderer->IsEnabled() &&
				meshRenderer->RaycastMesh(ray, distance) && distance < nearestDistance)
			{
				nearestDistance = distance;
				nearestObject = object;
			}

			SkeletalMeshRenderer* skeletalMeshRenderer = object->GetComponent<SkeletalMeshRenderer>();
			if (skeletalMeshRenderer && skeletalMeshRenderer->IsEnabled() &&
				skeletalMeshRenderer->RaycastMesh(ray, distance) && distance < nearestDistance)
			{
				nearestDistance = distance;
				nearestObject = object;
			}
		}

		return nearestObject;
	}
}
