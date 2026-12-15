#include "FootstepSurfaceVolume.h"
#include "SceneManager.h"
#include "Transform.h"
#include "DebugDraw.h"
#include <cmath>

using namespace DirectX::SimpleMath;

FootstepSurfaceVolume::FootstepSurfaceVolume(GameObject* owner) : Component(owner, 1)
{
	RegisterEnumProperty("Surface", "床材", mSurface);
	RegisterVector3Property("Size", "範囲の大きさ", mSize, 0.1f, 0.01f, 10000.0f);
	RegisterIntProperty("Priority", "優先度", mPriority);
}

/**
 * @details
 * - 拡大率がゼロの箱を除き、逆行列で位置を変換する。
 * - 中心から各軸の端までの距離を比較する。
 */
bool FootstepSurfaceVolume::Contains(const Vector3& point) const
{
	if (!mTransform) return false;
	const Matrix& world = mTransform->GetWorldMatrix();
	if (std::abs(world.Determinant()) < 1e-8f) return false;
	const Vector3 p = Vector3::Transform(point, world.Invert());
	return std::abs(p.x) <= mSize.x * 0.5f &&
		std::abs(p.y) <= mSize.y * 0.5f && std::abs(p.z) <= mSize.z * 0.5f;
}

/**
 * @details
 * - 有効な範囲のうち、現在の候補より優先度が高いものだけを調べる。
 * - 位置を含む最優先の範囲から材質を取り出す。
 */
FootstepSurface FootstepSurfaceVolume::At(const Vector3& point)
{
	Scene* scene = SceneManager::GetInstance().GetCurrentScene();
	if (!scene) return FootstepSurface::Original;
	const FootstepSurfaceVolume* selected = nullptr;
	for (auto* object : scene->GetRawCurrentSceneGameObjects())
	{
		if (!object || !object->IsActive() || object->IsDestroyed()) continue;
		const auto* volume = object->GetComponent<FootstepSurfaceVolume>();
		if (volume && volume->IsEnabled() && (!selected || volume->mPriority > selected->mPriority)
			&& volume->Contains(point))
		{
			selected = volume;
		}
	}
	return selected ? selected->mSurface : FootstepSurface::Original;
}

/**
 * @details
 * - 床材ごとに線の色を選ぶ。
 * - 判定に使う変換と寸法で半透明の面を描き、その上に輪郭線を重ねる。
 */
void FootstepSurfaceVolume::DrawDebug(Renderer*)
{
	if (!mTransform) return;
	Vector3 color(0.7f, 0.7f, 0.7f);
	switch (mSurface)
	{
	case FootstepSurface::Wood: color = { 0.8f, 0.45f, 0.2f }; break;
	case FootstepSurface::Carpet: color = { 0.3f, 0.9f, 0.4f }; break;
	case FootstepSurface::Tile: color = { 1, 0.9f, 0.2f }; break;
	case FootstepSurface::Metal: color = { 0.3f, 0.5f, 1 }; break;
	case FootstepSurface::Concrete: color = { 1, 1, 1 }; break;
	default: break;
	}
	// 床の模様と経路の線が透けて見えるようにし、輪郭だけは元の明るさを保つ。
	constexpr float FillOpacity = 0.25f;
	const auto& world = mTransform->GetWorldMatrix();
	DebugDraw::AddFilledBox(mSize, world, Color(color.x, color.y, color.z, FillOpacity));
	DebugDraw::AddBox(Vector3::Zero, mSize, world, color);
}
