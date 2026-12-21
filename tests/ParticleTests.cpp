#include "Component/Enemy/WeaponSparkEmitter.h"
#include "Component/Enemy/EnemyAttack.h"
#include "Component/Enemy/WeaponHitbox.h"
#include "Component/Item/BottleItem.h"
#include "Asset/AssetRegistry.h"
#include "BloodEmitter.h"
#include "BoxCollider.h"
#include "CameraComponent.h"
#include "CapsuleCollider.h"
#include "Mesh/Model/SkeletalMesh.h"
#include "Player/PlayerCapture.h"
#include "ComponentFactory.h"
#include "GameObject.h"
#include "MeshRenderer.h"
#include "ParticleEmitter.h"
#include "PingPongMover.h"
#include "Render/Particle/ParticleEffect.h"
#include "Render/Particle/ParticleEffectLibrary.h"
#include "Render/Particle/ParticleSystem.h"
#include "Physics/RandomUtility.h"
#include "Renderer.h"
#include "StaticMesh.h"
#include "SceneManager.h"
#include "SkeletalMeshRenderer.h"
#include "Animation/Animator.h"
#include "SoundDataBase.h"
#include "Transform.h"
#include "EngineTestSupport.h"
#include <algorithm>
#include <cfloat>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <iomanip>
#include <sstream>
#include <limits>
#include <memory>
#include <string>
#include <utility>
#include <vector>
#include "RuntimeTestSupport.h"

using namespace DirectX::SimpleMath;

namespace
{
	/** @brief 浮動小数点の計算誤差を許して2つの値を比べる */
	bool Near(float actual, float expected, float tolerance = 1.0e-4f)
	{
		return std::fabs(actual - expected) <= tolerance;
	}

	/** @brief 重力と空気抵抗を個別に確かめられるよう、指定した値以外を動きに影響しない値にした設定を作る */
	std::shared_ptr<ParticleEffect> MakeMotionEffect(float gravity, float airDrag, bool collideWithFloor = false)
	{
		auto effect = std::make_shared<ParticleEffect>();
		effect->gravity = gravity;
		effect->airDrag = airDrag;
		effect->collideWithFloor = collideWithFloor;
		effect->bounceRestitution = 0.5f;
		effect->bounceFriction = 0.5f;
		return effect;
	}

	/** @brief 位置・速度・寿命・床の高さを指定したパーティクルを作る */
	ParticleSystem::Particle MakeParticle(const Vector3& position, const Vector3& velocity, float lifetime, float floorHeight = ParticleSystem::NoFloor)
	{
		ParticleSystem::Particle particle;
		particle.position = position;
		particle.velocity = velocity;
		particle.lifetime = lifetime;
		particle.size = 1.0f;
		particle.floorHeight = floorHeight;
		return particle;
	}

	/** @brief 頂点の位置の範囲を求める */
	void GetBounds(const std::vector<Vertex2D>& vertices, Vector3& minimum, Vector3& maximum)
	{
		minimum = Vector3(FLT_MAX, FLT_MAX, FLT_MAX);
		maximum = Vector3(-FLT_MAX, -FLT_MAX, -FLT_MAX);
		for (const Vertex2D& vertex : vertices)
		{
			minimum = Vector3::Min(minimum, vertex.position);
			maximum = Vector3::Max(maximum, vertex.position);
		}
	}

	/**
	 * @brief 設定のJSONの往復・不正な値の補正・不透明度の曲線を確かめる
	 */
	void TestEffectSettings()
	{
		ParticleEffect source;
		source.minLifetime = 0.3f;
		source.maxSpeed = 42.0f;
		source.renderMode = ParticleRenderMode::Streak;
		source.blendMode = ParticleBlendMode::AlphaBlend;
		source.textureKey = "Smoke";
		source.startColor = Color(0.1f, 0.2f, 0.3f, 0.4f);
		source.collideWithFloor = true;
		ParticleEffect loaded;
		loaded.Load(source.Save());
		Require(Near(loaded.minLifetime, 0.3f) && Near(loaded.maxSpeed, 42.0f) && loaded.renderMode == ParticleRenderMode::Streak &&
			loaded.blendMode == ParticleBlendMode::AlphaBlend && loaded.textureKey == "Smoke" && Near(loaded.startColor.A(), 0.4f) &&
			loaded.collideWithFloor, "Effect survives a JSON round trip");

		// 含まれないキーは今の値を残し、古いファイルへ後から項目を足しても読める。
		ParticleEffect partial;
		partial.gravity = 7.0f;
		partial.Load(nlohmann::json{ { "Brightness", 3.0f } });
		Require(Near(partial.gravity, 7.0f) && Near(partial.brightness, 3.0f), "Missing keys keep the current values");

		// 下限と上限が逆なら入れ替え、範囲外の値は計算が破綻しない範囲へ直す。
		ParticleEffect broken;
		broken.Load(nlohmann::json{ { "MinSpeed", 9.0f }, { "MaxSpeed", 3.0f }, { "SpreadAngle", 400.0f }, { "MinLifetime", -1.0f }, { "RenderMode", 99 } });
		Require(Near(broken.minSpeed, 3.0f) && Near(broken.maxSpeed, 9.0f) && Near(broken.spreadAngle, 180.0f) &&
			broken.minLifetime > 0.0f && broken.renderMode == ParticleRenderMode::Streak, "Broken values are sanitized");

		// 終盤の消え方は1-比^指数で、寿命の終わりで必ず0になる。
		ParticleEffect fade;
		fade.fadeOutExponent = 2.0f;
		Require(Near(fade.CalculateFade(0.0f), 1.0f) && Near(fade.CalculateFade(0.5f), 0.75f) && Near(fade.CalculateFade(1.0f), 0.0f), "Fade out curve");
		// 出始めの割合の間は0から上がっていく。
		fade.fadeInRatio = 0.2f;
		Require(Near(fade.CalculateFade(0.0f), 0.0f) && Near(fade.CalculateFade(0.1f), 0.5f * (1.0f - 0.01f)), "Fade in curve");
	}

	/**
	 * @brief 名前の設定の共有・保存・別名保存・読み込み直しを、一時フォルダで確かめる
	 */
	void TestEffectLibrary()
	{
		ParticleEffectLibrary& library = ParticleEffectLibrary::GetInstance();
		const std::filesystem::path originalDirectory = library.GetDirectory();
		const std::filesystem::path directory = std::filesystem::temp_directory_path() / "ParticleEffectLibraryTest";
		std::filesystem::remove_all(directory);
		library.SetDirectory(directory);

		Require(library.Get("../Escape") == nullptr && library.Get("") == nullptr, "Names that leave the folder are rejected");
		const std::shared_ptr<ParticleEffect> effect = library.Get("Test_Effect");
		Require(effect != nullptr && library.Get("Test_Effect") == effect, "The same name shares one effect");
		Require(!std::filesystem::exists(directory / "Test_Effect.json"), "Getting a missing effect does not create a file");

		effect->brightness = 4.5f;
		Require(library.Save("Test_Effect") && std::filesystem::exists(directory / "Test_Effect.json"), "Save writes the file");
		Require(library.GetEffectNames() == std::vector<std::string>{ "Test_Effect" }, "Saved effects are listed");

		// 保存していない編集は読み込み直すと捨てられ、取得済みの参照にも保存した値が戻る。
		effect->brightness = 1.0f;
		Require(library.Reload("Test_Effect") && Near(effect->brightness, 4.5f), "Reload discards unsaved edits in place");

		// 別名で保存した設定は、元の設定と別々に編集できる。
		Require(library.SaveAs("Test_Effect", "Copied") && !library.SaveAs("Test_Effect", "bad name"), "Save As validates the new name");
		const std::shared_ptr<ParticleEffect> copied = library.Get("Copied");
		copied->brightness = 2.0f;
		Require(copied != effect && Near(effect->brightness, 4.5f), "Save As makes an independent effect");

		// フォルダを変えると読み込み済みの設定を捨て、次の取得でファイルから読み込む。
		library.SetDirectory(directory);
		Require(Near(library.Get("Test_Effect")->brightness, 4.5f), "Saved values are loaded from the file");

		library.SetDirectory(originalDirectory);
		std::filesystem::remove_all(directory);
	}

	/**
	 * @brief 重力・空気抵抗・回転・寿命・床での跳ね返り・上限数・不正な経過時間の扱いを確かめる
	 */
	void TestSimulation()
	{
		ParticleSystem system(8);
		Require(!system.Emit(Vector3::Zero, Vector3::Up), "No effect means no particles");

		// 速度を先に更新してから位置を進めるため、0.1秒後の高さは「10 - 重力で増えた落下速度1 × 0.1秒」になる。
		system.SetEffect(MakeMotionEffect(10.0f, 0.0f));
		Require(system.EmitParticle(MakeParticle(Vector3(0.0f, 10.0f, 0.0f), Vector3(10.0f, 0.0f, 0.0f), 1.0f)), "Emit within capacity");
		system.Update(0.1f);
		const ParticleSystem::Particle& moved = system.GetParticles().front();
		Require(Near(moved.velocity.y, -1.0f) && Near(moved.position.x, 1.0f) && Near(moved.position.y, 9.9f), "Gravity integration");

		// 空気抵抗は経過時間の指数で減衰させるため、0.1秒・減衰率2なら速さはexp(-0.2)倍になる。
		system.Clear();
		system.SetEffect(MakeMotionEffect(0.0f, 2.0f));
		ParticleSystem::Particle spinning = MakeParticle(Vector3::Zero, Vector3(10.0f, 0.0f, 0.0f), 1.0f);
		spinning.angularSpeed = 2.0f;
		system.EmitParticle(spinning);
		system.Update(0.1f);
		Require(Near(system.GetParticles().front().velocity.x, 10.0f * std::exp(-0.2f)) && Near(system.GetParticles().front().rotation, 0.2f),
			"Air drag decay and rotation");

		// 寿命の短いパーティクルが前後にあっても、残るパーティクルは詰めた後も正しく更新される。
		system.Clear();
		system.SetEffect(MakeMotionEffect(0.0f, 0.0f));
		system.EmitParticle(MakeParticle(Vector3::Zero, Vector3::Zero, 0.05f));
		system.EmitParticle(MakeParticle(Vector3(1.0f, 0.0f, 0.0f), Vector3::Zero, 1.0f));
		system.EmitParticle(MakeParticle(Vector3::Zero, Vector3::Zero, 0.05f));
		system.Update(0.1f);
		Require(system.GetParticles().size() == 1 && Near(system.GetParticles().front().position.x, 1.0f) &&
			Near(system.GetParticles().front().age, 0.1f), "Expired particles are removed and the survivor is updated once");

		// 床を突き抜ける位置は床の高さへ戻し、床へ向かう速さと床に沿った速さをそれぞれの割合で弱めて反転する。
		system.Clear();
		system.SetEffect(MakeMotionEffect(0.0f, 0.0f, true));
		system.EmitParticle(MakeParticle(Vector3(0.0f, 0.05f, 0.0f), Vector3(10.0f, -20.0f, 0.0f), 1.0f, 0.0f));
		system.Update(0.1f);
		const ParticleSystem::Particle& bounced = system.GetParticles().front();
		Require(Near(bounced.position.y, 0.0f) && Near(bounced.velocity.y, 10.0f) && Near(bounced.velocity.x, 5.0f), "Floor bounce");

		// 床と跳ね返らない設定や、床が無いパーティクルはそのまま落ちる。
		system.Clear();
		system.SetEffect(MakeMotionEffect(0.0f, 0.0f, false));
		system.EmitParticle(MakeParticle(Vector3(0.0f, 0.05f, 0.0f), Vector3(0.0f, -20.0f, 0.0f), 1.0f, 0.0f));
		system.SetEffect(MakeMotionEffect(0.0f, 0.0f, true));
		system.EmitParticle(MakeParticle(Vector3(0.0f, 0.05f, 0.0f), Vector3(0.0f, -20.0f, 0.0f), 1.0f));
		system.SetEffect(MakeMotionEffect(0.0f, 0.0f, false));
		system.Update(0.1f);
		Require(system.GetParticles()[0].position.y < 0.0f && system.GetParticles()[1].position.y < 0.0f, "Without floor collision particles fall through");

		// 処理落ちの長いフレームでも0.1秒分しか進めず、寿命1秒のパーティクルが一度に消えたり遠くへ飛んだりしない。
		system.Clear();
		system.EmitParticle(MakeParticle(Vector3::Zero, Vector3(10.0f, 0.0f, 0.0f), 1.0f));
		system.Update(5.0f);
		Require(system.GetParticles().size() == 1 && Near(system.GetParticles().front().age, 0.1f), "Long frame is clamped");
		system.Update(std::numeric_limits<float>::quiet_NaN());
		Require(Near(system.GetParticles().front().age, 0.1f), "NaN frame time is ignored");

		// 上限に達したら新しいパーティクルは出さず、上限を下げたら超えた分を捨てる。
		ParticleSystem limited(2);
		limited.SetEffect(MakeMotionEffect(0.0f, 0.0f));
		Require(limited.Emit(Vector3::Zero, Vector3::Up) && limited.Emit(Vector3::Zero, Vector3::Up), "Fill capacity");
		Require(!limited.Emit(Vector3::Zero, Vector3::Up), "Emit beyond capacity is rejected");
		limited.SetCapacity(1);
		Require(limited.GetParticles().size() == 1 && limited.GetCapacity() == 1, "Lowering capacity trims particles");
		// 寿命0のパーティクルは1フレームも見えないため、空きがあっても出さない。
		ParticleSystem empty(2);
		Require(!empty.EmitParticle(MakeParticle(Vector3::Zero, Vector3::Zero, 0.0f)) && empty.GetParticles().empty(), "Zero lifetime is rejected");
	}

	/**
	 * @brief Emitが設定の範囲から速さ・寿命・大きさを選び、発生元の速度を引き継ぐことを確かめる
	 */
	void TestEmitRanges()
	{
		auto effect = std::make_shared<ParticleEffect>();
		effect->minSpeed = 5.0f;
		effect->maxSpeed = 5.0f;
		effect->spreadAngle = 0.0f;
		effect->minLifetime = 0.4f;
		effect->maxLifetime = 0.6f;
		effect->minSize = 0.2f;
		effect->maxSize = 0.3f;
		ParticleSystem system(64);
		system.SetEffect(effect);
		for (int index = 0; index < 32; ++index)
		{
			Require(system.Emit(Vector3::Zero, Vector3(0.0f, 0.0f, 3.0f), 1.0f, Vector3(1.0f, 0.0f, 0.0f)), "Emit with effect");
		}
		for (const ParticleSystem::Particle& particle : system.GetParticles())
		{
			// 広がり0なら軸の向きへ設定の速さで飛び、そこへ発生元の速度が足される。
			Require(Near(particle.velocity.x, 1.0f) && Near(particle.velocity.z, 5.0f) && Near(particle.velocity.y, 0.0f), "Speed along the axis plus inherited velocity");
			Require(particle.lifetime >= 0.4f && particle.lifetime <= 0.6f && particle.size >= 0.2f && particle.size <= 0.3f, "Lifetime and size stay in range");
			Require(Near(particle.floorHeight, 1.0f), "Floor height is kept");
		}

		// 円錐の向きは軸から広がりの角度以内に収まり、乱数の端では円錐の縁になる。
		const Vector3 axis = Vector3::UnitX;
		const float spread = DirectX::XMConvertToRadians(30.0f);
		Require(Near(ParticleSystem::CalculateConeDirection(axis, spread, 0.0f, 0.3f).Dot(axis), 1.0f), "Zero height stays on the axis");
		Require(Near(ParticleSystem::CalculateConeDirection(axis, spread, 1.0f, 0.7f).Dot(axis), std::cos(spread)), "Full height reaches the rim");
		for (int index = 0; index <= 10; ++index)
		{
			const Vector3 direction = ParticleSystem::CalculateConeDirection(Vector3::UnitY, DirectX::XM_PI, index / 10.0f, index / 7.0f);
			Require(Near(direction.Length(), 1.0f), "Cone directions are unit vectors");
		}
	}

	/**
	 * @brief ビルボード・速度へ伸びる板ポリゴンの頂点と、乗算済みの頂点色を確かめる
	 */
	void TestVertices()
	{
		// カメラは原点の手前（-Z）から+Zを向き、右方向は+X、上方向は+Y。
		const Vector3 cameraPosition(0.0f, 0.0f, -10.0f);
		const Vector3 cameraRight(1.0f, 0.0f, 0.0f);
		const Vector3 cameraUp(0.0f, 1.0f, 0.0f);
		ParticleEffect effect;
		effect.renderMode = ParticleRenderMode::Billboard;
		effect.startColor = Color(1.0f, 0.5f, 0.25f, 0.8f);
		effect.endColor = effect.startColor;
		effect.brightness = 2.0f;
		effect.fadeOutExponent = 1.0f;

		ParticleSystem::Particle particle = MakeParticle(Vector3::Zero, Vector3::Zero, 1.0f);
		std::vector<Vertex2D> vertices;
		ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, cameraRight, cameraUp, vertices);
		Require(vertices.size() == 6, "One particle makes two triangles");
		Vector3 minimum, maximum;
		GetBounds(vertices, minimum, maximum);
		Require(Near(minimum.x, -0.5f) && Near(maximum.x, 0.5f) && Near(minimum.y, -0.5f) && Near(maximum.y, 0.5f) &&
			Near(minimum.z, 0.0f) && Near(maximum.z, 0.0f), "Billboard faces the camera with the particle size");
		// 加算では色へ明るさと不透明度を掛け、背景を隠さないようalphaを0にする。
		Require(Near(vertices.front().color.R(), 1.6f) && Near(vertices.front().color.G(), 0.8f) && Near(vertices.front().color.A(), 0.0f),
			"Additive color is premultiplied with zero coverage");

		// 半透明ではalphaに不透明度を入れ、寿命の半分では大きさの倍率も半分だけ近づく。
		effect.blendMode = ParticleBlendMode::AlphaBlend;
		effect.endSizeScale = 3.0f;
		particle.age = 0.5f;
		vertices.clear();
		ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, cameraRight, cameraUp, vertices);
		GetBounds(vertices, minimum, maximum);
		Require(Near(vertices.front().color.A(), 0.4f) && Near(vertices.front().color.R(), 0.8f), "Alpha blend keeps coverage in alpha");
		Require(Near(maximum.x - minimum.x, 2.0f), "Size scales over the lifetime");

		// 90度回した板ポリゴンは、UVの右方向が画面の上を向く。
		effect.endSizeScale = 1.0f;
		particle.age = 0.0f;
		particle.rotation = DirectX::XM_PIDIV2;
		vertices.clear();
		ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, cameraRight, cameraUp, vertices);
		Require(Near(vertices[1].position.y - vertices[0].position.y, 1.0f) && Near(vertices[1].position.x, vertices[0].position.x),
			"Rotation turns the billboard");

		// 上へ速さ40で飛ぶパーティクルは、0.025秒分の長さ1だけ下へ尾を引き、幅は画面の横方向へ0.1になる。
		effect.renderMode = ParticleRenderMode::Streak;
		effect.streakSeconds = 0.025f;
		particle = MakeParticle(Vector3::Zero, Vector3(0.0f, 40.0f, 0.0f), 1.0f);
		particle.size = 0.1f;
		vertices.clear();
		ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, cameraRight, cameraUp, vertices);
		GetBounds(vertices, minimum, maximum);
		Require(Near(minimum.y, -1.0f) && Near(maximum.y, 0.0f) && Near(minimum.x, -0.05f) && Near(maximum.x, 0.05f), "Streak size");
		for (const Vertex2D& vertex : vertices)
		{
			// 先端（現在位置）がV=0、尾がV=1で、シェーダーが先端ほど明るく塗る。
			Require(Near(vertex.uv.y, vertex.position.y >= -0.5f ? 0.0f : 1.0f), "Head has V=0 and tail has V=1");
		}

		// カメラへ真っすぐ飛ぶパーティクルや止まったパーティクルでも、NaNを出さずに板ポリゴンを作る。
		for (const Vector3& velocity : { Vector3(0.0f, 0.0f, -40.0f), Vector3::Zero })
		{
			vertices.clear();
			particle.velocity = velocity;
			ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, cameraRight, cameraUp, vertices);
			Require(vertices.size() == 6, "Degenerate direction still makes a streak");
			for (const Vertex2D& vertex : vertices)
			{
				Require(std::isfinite(vertex.position.x) && std::isfinite(vertex.position.y) && std::isfinite(vertex.position.z), "Finite vertices");
			}
		}

		// 寿命の終わりでは不透明度が0になり、何も描かない。
		vertices.clear();
		particle.age = particle.lifetime;
		ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, cameraRight, cameraUp, vertices);
		Require(vertices.empty(), "Expired particle is invisible");
	}

	/** @brief 刃の最も低い点の探索・火花の向きの軸・往復の折り返しを確かめる */
	void TestComponentMath()
	{
		const std::vector<Vector3> positions = { Vector3(0.0f, 1.0f, 0.0f), Vector3(0.0f, -2.0f, 0.0f), Vector3(1.0f, 0.0f, 0.0f) };
		Vector3 lowest;
		Require(WeaponSparkEmitter::TryFindLowestPoint(positions, Matrix::CreateTranslation(0.0f, 10.0f, 0.0f), lowest) &&
			lowest == Vector3(0.0f, 8.0f, 0.0f), "Lowest point after translation");
		// 上下を反転すると、ノード空間で最も高かった点が最も低くなる。
		Require(WeaponSparkEmitter::TryFindLowestPoint(positions, Matrix::CreateRotationZ(DirectX::XM_PI), lowest) &&
			Near(lowest.y, -1.0f), "Lowest point after rotation");
		Require(!WeaponSparkEmitter::TryFindLowestPoint({}, Matrix::Identity, lowest), "No vertices means no contact");

		const Vector3 direction = WeaponSparkEmitter::CalculateSparkDirection(Vector3::UnitX, 1.0f, 1.0f);
		Require(Near(direction.Length(), 1.0f) && Near(direction.x, -std::sqrt(0.5f)) && Near(direction.y, std::sqrt(0.5f)),
			"Spark axis points up and behind the drag direction");
		Require(WeaponSparkEmitter::CalculateSparkDirection(Vector3::UnitX, 0.0f, 0.0f) == Vector3::Up, "Zero weights fall back to straight up");

		// 端を越えた分は折り返した向きへ進む。
		float travel = 0.0f;
		float sign = 1.0f;
		PingPongMover::AdvanceTravel(travel, sign, 15.0f, 10.0f);
		Require(Near(travel, 5.0f) && sign < 0.0f, "Turns around at the far end");
		PingPongMover::AdvanceTravel(travel, sign, 7.0f, 10.0f);
		Require(Near(travel, 2.0f) && sign > 0.0f, "Turns around at the start");
		PingPongMover::AdvanceTravel(travel, sign, 1000.0f, 10.0f);
		Require(travel >= 0.0f && travel <= 10.0f, "Huge steps stay on the path");
	}

	/**
	 * @brief 画像をタイルに分ける設定の保存と補正、パーティクルごとのタイルの選び方、UVの移し方を確かめる
	 */
	void TestTextureTiles()
	{
		ParticleEffect effect;
		effect.textureColumns = 4;
		effect.textureRows = 2;
		// 画像を使わない設定では、計算で描く形がUV全体を使うため、タイルの数を指定しても1つとして扱う。
		Require(effect.GetTextureTileCount() == 1, "Tiles need a texture");
		effect.textureKey = "T_GlassShard_Sheet_001";
		Require(effect.GetTextureTileCount() == 8, "4 x 2 tiles");

		ParticleEffect loaded;
		loaded.Load(effect.Save());
		Require(loaded.textureColumns == 4 && loaded.textureRows == 2, "Tiles survive a JSON round trip");
		loaded.Load(nlohmann::json{ { "TextureColumns", 0 }, { "TextureRows", 99 } });
		Require(loaded.textureColumns == 1 && loaded.textureRows == 16, "Tile counts are clamped");

		// 5番のタイルは2行目の2列目なので、Uは0.25～0.5、Vは0.5～1になる。番号はタイルの数（8）で折り返す。
		const Vector3 cameraPosition(0.0f, 0.0f, -10.0f);
		for (int variant : { 5, 13 })
		{
			ParticleSystem::Particle particle = MakeParticle(Vector3::Zero, Vector3::Zero, 1.0f);
			particle.variant = variant;
			std::vector<Vertex2D> vertices;
			ParticleSystem::AppendParticleVertices(particle, effect, cameraPosition, Vector3::UnitX, Vector3::UnitY, vertices);
			Require(vertices.size() == 6, "Tiled billboard makes two triangles");
			float minimumU = FLT_MAX, maximumU = -FLT_MAX, minimumV = FLT_MAX, maximumV = -FLT_MAX;
			for (const Vertex2D& vertex : vertices)
			{
				minimumU = (std::min)(minimumU, vertex.uv.x);
				maximumU = (std::max)(maximumU, vertex.uv.x);
				minimumV = (std::min)(minimumV, vertex.uv.y);
				maximumV = (std::max)(maximumV, vertex.uv.y);
			}
			Require(Near(minimumU, 0.25f) && Near(maximumU, 0.5f) && Near(minimumV, 0.5f) && Near(maximumV, 1.0f), "Variant picks its tile");
		}

		// 発生させたパーティクルはタイルの範囲の番号を持ち、同じ形ばかりにならない。
		ParticleSystem system(128);
		system.SetEffect(std::make_shared<ParticleEffect>(effect));
		for (int index = 0; index < 128; ++index)
		{
			system.Emit(Vector3::Zero, Vector3::Up);
		}
		std::vector<int> usage(8, 0);
		for (const ParticleSystem::Particle& particle : system.GetParticles())
		{
			Require(particle.variant >= 0 && particle.variant < 8, "Variant stays within the tiles");
			++usage[particle.variant];
		}
		Require(std::count_if(usage.begin(), usage.end(), [](int count) { return count > 0; }) >= 4, "Particles use several tiles");
	}

	/** @brief 床で跳ねたパーティクルは、床に沿った速さと同じ割合で回転も弱まり、空中では弱まらないことを確かめる */
	void TestBounceDampsRotation()
	{
		ParticleSystem system(4);
		system.SetEffect(MakeMotionEffect(0.0f, 0.0f, true));
		ParticleSystem::Particle landing = MakeParticle(Vector3(0.0f, 0.05f, 0.0f), Vector3(0.0f, -20.0f, 0.0f), 1.0f, 0.0f);
		landing.angularSpeed = 4.0f;
		ParticleSystem::Particle airborne = MakeParticle(Vector3(0.0f, 50.0f, 0.0f), Vector3(0.0f, -20.0f, 0.0f), 1.0f, 0.0f);
		airborne.angularSpeed = 4.0f;
		system.EmitParticle(landing);
		system.EmitParticle(airborne);
		system.Update(0.1f);
		// 跳ね返りの摩擦は0.5なので、床に当たったパーティクルの回転は半分になる。
		Require(Near(system.GetParticles()[0].angularSpeed, 2.0f), "Bounce damps rotation by the friction");
		Require(Near(system.GetParticles()[1].angularSpeed, 4.0f), "Airborne particles keep spinning");
	}

	/** @brief 時間ゼロの更新で、次のパーティクルの発生に必要な端数と発生済みのパーティクルの寿命を保持する */
	void TestZeroTimeKeepsEmissionProgress()
	{
		GameObject object;
		ParticleEmitter* emitter = object.AddComponent<ParticleEmitter>();
		emitter->LoadComponent({ { "Effect", "GlassShard" }, { "PlayOnStart", true },
			{ "RatePerSecond", 2.0f }, { "RatePerDistance", 0.0f }, { "BurstCount", 0 } });
		object.StartRuntime();
		const ParticleSystem& system = emitter->GetParticleSystem();

		StepRuntime(emitter, 0.375f);
		StepRuntime(emitter, 0.0f);
		Require(system.GetParticles().empty(), "A zero-time frame must not emit a particle");
		StepRuntime(emitter, 0.125f);
		Require(system.GetParticles().size() == 1, "Emission keeps its fractional count across a zero-time frame");
		const float age = system.GetParticles().front().age;
		StepRuntime(emitter, 0.0f);
		Require(system.GetParticles().size() == 1 && system.GetParticles().front().age == age,
			"A zero-time frame preserves existing particles");
	}

	/** @brief 名前で使い捨ての発生元を探す @return 見つからない場合はnullptr */
	ParticleEmitter* FindBurst(Scene* scene, const std::string& name)
	{
		GameObject* object = scene->FindGameObject(name);
		return object ? object->GetComponent<ParticleEmitter>() : nullptr;
	}

	/**
	 * @brief 使い捨ての発生元が、Play中だけ作られ、1回まとめて出し、全て消えたら自分ごと消えることを確かめる。
	 * 続けて、瓶を床へ投げて割ると破片ときらめきが出ることを確かめる
	 */
	void TestBurstAndBottle()
	{
		constexpr float DeltaTime = 1.0f / 60.0f;
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::ParticleScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr && manager.IsEditMode(), "ParticleScene must load in Edit");
		scene->StartEditor();
		// Edit中に作るとPlayされないまま残り、シーンと一緒に保存されてしまうため作らない。
		Require(ParticleEmitter::SpawnBurst("GlassShard", Vector3(0.0f, 5.0f, 0.0f), Vector3::Up, 10) == nullptr, "No bursts in Edit");

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		ParticleEmitter* burst = ParticleEmitter::SpawnBurst("GlassShard", Vector3(0.0f, 5.0f, 0.0f), Vector3::Up, 10, 0.5f);
		Require(burst != nullptr, "Burst can be spawned in Play");
		// 作ったGameObjectは次のシーンの更新で加わり、そこでPlayして1回だけまとめて出す。
		StepRuntime(scene, DeltaTime);
		Require(burst->GetParticleSystem().GetParticles().size() == 10, "Burst emits once when it joins the scene");
		bool isFinished = false;
		for (int frame = 0; frame < 300 && !isFinished; ++frame)
		{
			ParticleEmitter* alive = FindBurst(scene, "Particle_GlassShard");
			if (!alive)
			{
				isFinished = true;
				break;
			}
			for (const ParticleSystem::Particle& shard : alive->GetParticleSystem().GetParticles())
			{
				// 床と跳ね返る設定なので、シーンの床（上の面が高さ0）より下へは落ちない。
				Require(shard.position.y >= -0.01f, "Shards bounce on the floor");
			}
			StepRuntime(scene, DeltaTime);
		}
		// 破片の寿命の上限は2秒なので、5秒以内に全て消えて、発生元も破棄される。
		Require(isFinished, "Finished burst destroys itself");

		// 練習場のカメラに瓶を持たせ、前方の床へ投げる。
		GameObject* camera = scene->FindGameObject("GameCamera");
		Require(camera != nullptr, "ParticleScene must contain the game camera");
		GameObject* bottleObject = GameObject::Instantiate("Bottle");
		BoxCollider* collider = bottleObject->AddComponent<BoxCollider>();
		collider->SetSize(2.2f, 8.0f, 2.2f);
		collider->SetCenter(0.0f, 4.0f, 0.0f);
		BottleItem* bottle = bottleObject->AddComponent<BottleItem>();
		StepRuntime(scene, 0.0f);
		bottle->SetInventoryState(true, camera->GetTransform());
		ItemUseContext context{};
		context.user = camera;
		context.useOrigin = bottleObject->GetTransform()->GetWorldPosition();
		context.useDirection = camera->GetTransform()->GetForward();
		Require(bottle->Use(context) == ItemUseResult::Released, "Bottle throw must start");

		// 割れると瓶のGameObjectは破棄されるため、瓶への参照ではなく名前で割れたかを調べる。
		bool isBroken = false;
		for (int frame = 0; frame < 600 && !isBroken; ++frame)
		{
			StepRuntime(scene, DeltaTime);
			isBroken = scene->FindGameObject("Bottle") == nullptr;
		}
		Require(isBroken, "Thrown bottle must break on the floor");
		// 割れたフレームに作った発生元は、次の更新でシーンへ加わってパーティクルを出す。
		StepRuntime(scene, DeltaTime);
		ParticleEmitter* shards = FindBurst(scene, "Particle_GlassShard");
		ParticleEmitter* glints = FindBurst(scene, "Particle_GlassGlint");
		Require(shards && glints, "Breaking the bottle spawns shards and glints");
		std::cout << "bottle break: shards " << shards->GetParticleSystem().GetParticles().size()
			<< ", glints " << glints->GetParticleSystem().GetParticles().size() << '\n';
		Require(shards->GetParticleSystem().GetParticles().size() == 24 && !glints->GetParticleSystem().GetParticles().empty(),
			"Bottle shards use the bottle's counts");
		// 破片の設定が指す画像が見つからないと、計算で描く丸に置き換わって破片の形にならない。
		const std::shared_ptr<const ParticleEffect>& shardEffect = shards->GetParticleSystem().GetEffect();
		Require(shardEffect && !AssetRegistry::GetInstance().GetSpritePath(shardEffect->textureKey).empty(), "Shard sheet is registered as a sprite");

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/** @brief 受け手の傷口の位置と、血を噴き出させる向きの軸の求め方を確かめる */
	void TestBloodMath()
	{
		// 攻撃してきた側が+Xにいれば、傷口のずれのZ（正面）は+X、X（右）は左手系で-Zへ回る。
		const Vector3 offset(1.0f, 2.0f, 3.0f);
		const Vector3 facing = BloodEmitter::CalculateFacingWoundPosition(offset, Vector3::Zero, Vector3(10.0f, 5.0f, 0.0f), Vector3::UnitZ);
		Require(Near(facing.x, 3.0f) && Near(facing.y, 2.0f) && Near(facing.z, -1.0f), "Wound turns to the attacker");
		// 真上から攻撃されると水平の向きが決まらないため、所有者の正面を使う。
		const Vector3 above = BloodEmitter::CalculateFacingWoundPosition(offset, Vector3::Zero, Vector3(0.0f, 10.0f, 0.0f), Vector3::UnitZ);
		Require(Near(above.x, 1.0f) && Near(above.y, 2.0f) && Near(above.z, 3.0f), "Wound falls back to the owner's forward");

		// 上と攻撃してきた側へ同じ強さで向けると、斜め45度の軸になる。高さの差は向きに含めない。
		const Vector3 spray = BloodEmitter::CalculateSprayDirection(Vector3::Zero, Vector3(10.0f, -30.0f, 0.0f), Vector3::UnitZ, 1.0f, 1.0f);
		const float diagonal = std::sqrt(0.5f);
		Require(Near(spray.x, diagonal) && Near(spray.y, diagonal) && Near(spray.z, 0.0f), "Spray mixes up and toward the attacker");
		const Vector3 none = BloodEmitter::CalculateSprayDirection(Vector3::Zero, Vector3(10.0f, 0.0f, 0.0f), Vector3::UnitZ, 0.0f, 0.0f);
		Require(Near(none.y, 1.0f), "Zero biases spray straight up");
	}

	/** @brief パーティクルが一人称の視界にどれだけ映り、どれだけカメラのすぐ前を横切ったか */
	struct ViewCoverage
	{
		float visibleRatio = 0.0f;		//4フレーム以上、視界に映ったパーティクルの割合
		float nearCameraRatio = 0.0f;	//カメラから1単位以内まで近づいたパーティクルの割合。多いと太い線が画面を覆う
	};

	/**
	 * @brief パーティクルを寿命の短い分だけ動かし、指定したカメラの視界への映り方を数える
	 *
	 * パーティクルは消えると並びが詰まり番号で追えなくなるため、最も短い寿命の間だけ数える。
	 * @param emitter 動かす発生元
	 * @param eye カメラのワールド座標
	 * @param rotation カメラのワールド回転
	 * @return 視界に映ったパーティクルとカメラのすぐ前を横切ったパーティクルの割合
	 */
	ViewCoverage MeasureViewCoverage(ParticleEmitter& emitter, const Vector3& eye, const Quaternion& rotation)
	{
		constexpr float DeltaTime = 1.0f / 60.0f;
		constexpr int VisibleFrames = 4;
		constexpr float NearCameraDistance = 1.0f;
		// カメラの縦の視野角45度と、ゲーム画面1280×720の横幅から、視野の端の傾きを求める。
		const float tanVertical = std::tan(DirectX::XMConvertToRadians(22.5f));
		const float tanHorizontal = tanVertical * (1280.0f / 720.0f);
		Quaternion inverse;
		rotation.Inverse(inverse);
		const std::size_t count = emitter.GetParticleSystem().GetParticles().size();
		const ParticleEffect* effect = emitter.GetParticleSystem().GetEffect().get();
		Require(count > 0 && effect != nullptr, "Emitter has particles to measure");
		const int frameCount = static_cast<int>(effect->minLifetime / DeltaTime);

		std::vector<int> visibleFrames(count, 0);
		std::vector<bool> nearCamera(count, false);
		for (int frame = 0; frame < frameCount; ++frame)
		{
			const std::vector<ParticleSystem::Particle>& particles = emitter.GetParticleSystem().GetParticles();
			for (std::size_t index = 0; index < particles.size() && index < count; ++index)
			{
				// カメラの回転を戻し、Xが右・Yが上・Zが視線の向きの空間で視野の内外を判定する。
				const Vector3 local = Vector3::Transform(particles[index].position - eye, inverse);
				if (local.z > 0.0f && std::fabs(local.y) < local.z * tanVertical && std::fabs(local.x) < local.z * tanHorizontal)
				{
					++visibleFrames[index];
				}
				if (local.Length() < NearCameraDistance)
				{
					nearCamera[index] = true;
				}
			}
			StepRuntime(emitter, DeltaTime);
		}
		ViewCoverage coverage;
		const std::ptrdiff_t visible = std::count_if(visibleFrames.begin(), visibleFrames.end(), [](int frames) { return frames >= VisibleFrames; });
		coverage.visibleRatio = static_cast<float>(visible) / static_cast<float>(count);
		coverage.nearCameraRatio = static_cast<float>(std::count(nearCamera.begin(), nearCamera.end(), true)) / static_cast<float>(count);
		return coverage;
	}

	/**
	 * @brief プレイヤーが鉈の攻撃対象から外れていることと、視点基準の出血エフェクトの表示を検証する
	 * @details
	 * - プレイヤーと攻撃役の向きと足元をそろえる
	 * - 鉈がカプセルに触れても攻撃や掴みが成立しないことを確認する
	 * - BloodEmitterを直接呼び、二つの視点で出血の見え方を調べる
	 * @param renderer 攻撃姿勢を描画するレンダラー
	 */
	void TestPlayerBloodEmitter(Renderer& renderer)
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		GameObject* player = scene->FindGameObject("Player");
		Require(player != nullptr, "AlphaScene must contain the player");
		const CameraComponent* camera = player->GetComponentInChildren<CameraComponent>();
		Require(camera != nullptr, "Player has the first-person camera");
		Transform* cameraTransform = camera->GetOwner()->GetTransform();
		// Play開始時は起き上がりの演出でカメラが寝かされるため、立っているときのカメラの位置はEdit中に読んでおく。
		const Vector3 standingCameraPosition = cameraTransform->GetLocalPosition();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "AlphaScene must contain the enemy");
		EnemyAttack* attack = enemy->GetComponent<EnemyAttack>();
		WeaponHitbox* weapon = enemy->GetComponentInChildren<WeaponHitbox>();
		SkeletalMeshRenderer* skin = enemy->GetComponent<SkeletalMeshRenderer>();
		PlayerCapture* capture = player->GetComponent<PlayerCapture>();
		BloodEmitter* bloodEmitter = player->GetComponent<BloodEmitter>();
		CapsuleCollider* capsule = player->GetComponent<CapsuleCollider>();
		Require(attack && weapon && skin && capture && bloodEmitter && capsule, "Attack, capture, blood emitter and the player's capsule");
		Require(bloodEmitter->GetWoundSpace() == BloodWoundSpace::View, "Player's blood is placed in the camera view");
		const std::string bloodName = "Particle_" + bloodEmitter->GetBloodEffectName();
		const std::string mistName = "Particle_" + bloodEmitter->GetMistEffectName();

		// 敵の正面、攻撃の届く距離へ、敵の方を向かせてプレイヤーを置く。プレイヤーの原点は足元より高いため、カプセルの下端を敵の足元にそろえる。
		Vector3 forward = enemy->GetTransform()->GetForward();
		forward.y = 0.0f;
		forward.Normalize();
		const Vector3 enemyPosition = enemy->GetTransform()->GetWorldPosition();
		player->GetTransform()->SetWorldPosition(enemyPosition + forward * 20.0f);
		const Physics::Capsule worldCapsule = capsule->GetWorldCapsule();
		const float footHeight = worldCapsule.bottom.y - worldCapsule.radius;
		player->GetTransform()->SetWorldPosition(player->GetTransform()->GetWorldPosition() + Vector3::Up * (enemyPosition.y - footHeight));
		// 左手系のYaw（度）は+Zから+Xへ回る向きなので、敵への向き（-forward）のX・Zから求める。
		const float yawToEnemy = DirectX::XMConvertToDegrees(std::atan2(-forward.x, -forward.z));
		player->GetTransform()->SetLocalRotation(0.0f, yawToEnemy, 0.0f);

		// 背の高い敵の顔を見上げているとき（Pitchが負で上向き）と、正面を見ているときの両方で確かめる。
		for (float pitch : { -40.0f, 0.0f })
		{
			// 前のケースの発生元が残っていると名前で探したときに取り違えるため、先に消しておく。
			for (const std::string& name : { bloodName, mistName })
			{
				if (GameObject* old = scene->FindGameObject(name))
				{
					old->Destroy();
				}
			}
			StepRuntime(scene, 0.0f);
			Require(FindBurst(scene, bloodName) == nullptr && FindBurst(scene, mistName) == nullptr, "Previous bursts are cleared");

			// 起き上がりの演出などの更新が姿勢を書き換えるため、シーンの更新の後で目線を設定し、そのまま鉈の接触を調べる。
			cameraTransform->SetLocalPosition(standingCameraPosition);
			cameraTransform->SetLocalRotation(pitch, 0.0f, 0.0f);
			const Vector3 eye = cameraTransform->GetWorldPosition();
			const Quaternion cameraRotation = cameraTransform->GetWorldRotation();
			attack->BeginSwing();
			weapon->ResetSwing();
			Animator* playback = enemy->GetComponent<Animator>();
			playback->SetAnimation("Warden_Player_Overhead_v26");
			playback->SetLoop(false);
			playback->SetAnimationPhase(67.0f / 150.0f);
			enemy->LateUpdateEditor(0.0f);
			skin->Draw(&renderer);
			Vector3 contactPosition;
			Require(weapon->TryGetContact(player, contactPosition), "鉈がプレイヤーのカプセルに接触する");
			Require(!attack->TryApplyWeaponHit(player, contactPosition) && !capture->IsCaptured(),
				"鉈の接触でプレイヤーへの攻撃や掴みは成立しない");

			// プレイヤーへの攻撃経路がないため、視点基準のエフェクトは発生元を直接呼び出して検証する。
			bloodEmitter->Bleed(*enemy);
			const Vector3 wound = bloodEmitter->CalculateWoundPosition(enemyPosition);

			// Bleedで作った発生元は、次の更新でシーンへ加わってパーティクルを出す。
			StepRuntime(scene, 0.0f);
			ParticleEmitter* blood = FindBurst(scene, bloodName);
			ParticleEmitter* mist = FindBurst(scene, mistName);
			Require(blood && mist, "Bleedで血と霧が発生する");
			Require(static_cast<int>(blood->GetParticleSystem().GetParticles().size()) == bloodEmitter->GetBloodCount() &&
				static_cast<int>(mist->GetParticleSystem().GetParticles().size()) == bloodEmitter->GetMistCount(),
				"Blood uses the player's counts");
			for (const ParticleSystem::Particle& drop : blood->GetParticleSystem().GetParticles())
			{
				Require((drop.position - wound).Length() <= bloodEmitter->GetSpreadRadius() + 0.01f, "Blood starts in front of the camera");
				// 傷口はプレイヤーのカプセルの内側にあるため、カプセルを床とみなすと傷口のすぐ上で血が止まってしまう。
				Require(drop.floorHeight == ParticleSystem::NoFloor || drop.floorHeight < wound.y - 2.0f, "Blood falls to the floor below the wound");
			}

			const ViewCoverage coverage = MeasureViewCoverage(*blood, eye, cameraRotation);
			std::cout << "view-space blood (pitch " << pitch << "): visible " << coverage.visibleRatio << ", near camera " << coverage.nearCameraRatio << '\n';
			Require(coverage.visibleRatio >= 0.6f, "Player sees most of the blood wherever they look");
			// 視点へ向けて飛ばすが、太い線で画面が埋まらないよう、カメラのすぐ前まで来るパーティクルは一部にとどめる。
			Require(coverage.nearCameraRatio <= 0.3f, "Blood does not cover the camera");
		}

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief AlphaSceneの敵が調理で鉈を振り下ろすと、Chopイベントで肉の傷口から血が出て、その傷口が鉈の下りた位置と重なることを確かめる
	 * @param renderer スキニングに使うRenderer
	 */
	void TestChopBlood(Renderer& renderer)
	{
		constexpr float DeltaTime = 1.0f / 60.0f;
		// 調理クリップの最初のChopイベントの時刻（Warden_Kitchen_Work_Loop_v26.events.json）。
		constexpr float FirstChopTime = 1.7333333f;
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();

		GameObject* enemy = scene->FindGameObject("Enemy");
		GameObject* meat = scene->FindGameObject("MincedMeat");
		Require(enemy && meat, "AlphaScene must contain the enemy and the meat");
		EnemyAttack* attack = enemy->GetComponent<EnemyAttack>();
		SkeletalMeshRenderer* meshRenderer = enemy->GetComponent<SkeletalMeshRenderer>();
		Animator* playback = enemy->GetComponent<Animator>();
		BloodEmitter* meatBlood = meat->GetComponent<BloodEmitter>();
		Require(attack && meshRenderer && playback && meatBlood, "Attack, skeletal mesh and the meat's blood emitter");
		Require(attack->GetChopTarget() == meat, "Enemy chops the meat");
		const std::string bloodName = "Particle_" + meatBlood->GetBloodEffectName();
		const std::string mistName = "Particle_" + meatBlood->GetMistEffectName();

		// 鉈の刃の頂点を集め、Chopイベントの瞬間に最も低い点（肉に当たっている点）を求める。
		meshRenderer->Draw(&renderer);
		std::vector<Vector3> blade;
		Require(meshRenderer->GetMesh() && meshRenderer->GetMesh()->CollectNodeVertexPositions("prop_cleaver", 0.99f, blade), "Cleaver vertices");

		// AIを動かさず、アニメーションだけを進めてイベントを発火させ、そのフレームの刃の姿勢を評価する。
		Vector3 bladeAtChop;
		bool hasChopped = false;
		for (int frame = 0; frame < 180 && !hasChopped; ++frame)
		{
			const float before = playback->GetAnimationTime();
			StepRuntime(playback, DeltaTime);
			meshRenderer->GetOwner()->LateUpdateRuntime();
			meshRenderer->Draw(&renderer);
			hasChopped = before < FirstChopTime && FirstChopTime <= playback->GetAnimationTime();
			if (!hasChopped)
			{
				Require(FindBurst(scene, bloodName) == nullptr, "No blood before the cleaver comes down");
				continue;
			}
			Matrix nodeToWorld;
			Require(playback->TryGetNodeWorldMatrix("prop_cleaver", nodeToWorld) &&
				WeaponSparkEmitter::TryFindLowestPoint(blade, nodeToWorld, bladeAtChop), "Cleaver pose at the chop");
		}
		Require(hasChopped, "Cook animation reaches the first chop");

		// イベントのフレームに作った発生元は、次の更新でシーンへ加わってパーティクルを出す。
		StepRuntime(scene, 0.0f);
		ParticleEmitter* blood = FindBurst(scene, bloodName);
		ParticleEmitter* mist = FindBurst(scene, mistName);
		Require(blood && mist, "Chop must spawn blood and mist from the meat");
		Require(static_cast<int>(blood->GetParticleSystem().GetParticles().size()) == meatBlood->GetBloodCount() &&
			static_cast<int>(mist->GetParticleSystem().GetParticles().size()) == meatBlood->GetMistCount(),
			"Chop blood uses the meat's counts");

		const Vector3 wound = meatBlood->CalculateWoundPosition(enemy->GetTransform()->GetWorldPosition());
		Vector3 woundToBlade = bladeAtChop - wound;
		std::cout << "chop blood: wound to blade " << woundToBlade.Length() << '\n';
		// 傷口は肉の上の面に置いてあり、鉈は肉に少し食い込むため、高さの差は肉の厚みの分まで許す。
		Require(std::fabs(woundToBlade.y) < 1.0f, "Meat wound is at the cleaver's height");
		woundToBlade.y = 0.0f;
		Require(woundToBlade.Length() < 1.0f, "Meat wound is where the cleaver lands");
		for (const ParticleSystem::Particle& drop : blood->GetParticleSystem().GetParticles())
		{
			Require((drop.position - wound).Length() <= meatBlood->GetSpreadRadius() + 0.01f, "Chop blood starts at the meat's wound");
			// 肉は蛇口まで覆う流しのBoxColliderの内側にある。その上面を床とすると血が空中で止まるため、流しの下の床で止まる。
			Require(drop.floorHeight < meat->GetTransform()->GetWorldPosition().y, "Chop blood does not stop on the sink's collider");
		}

		// 血しぶきは調理している敵の方へ大きく飛ぶ。敵への水平の向きに進んだ距離の平均で確かめる。
		Vector3 toEnemy = enemy->GetTransform()->GetWorldPosition() - wound;
		toEnemy.y = 0.0f;
		toEnemy.Normalize();
		constexpr int FlightFrames = 20;
		float highest = wound.y;
		for (int frame = 0; frame < FlightFrames; ++frame)
		{
			StepRuntime(blood, DeltaTime);
			for (const ParticleSystem::Particle& drop : blood->GetParticleSystem().GetParticles())
			{
				highest = (std::max)(highest, drop.position.y);
			}
		}
		float travelSum = 0.0f;
		for (const ParticleSystem::Particle& drop : blood->GetParticleSystem().GetParticles())
		{
			travelSum += (drop.position - wound).Dot(toEnemy);
		}
		const float averageTravel = travelSum / static_cast<float>(blood->GetParticleSystem().GetParticles().size());
		std::cout << "chop blood: average travel toward enemy " << averageTravel << ", highest above wound " << highest - wound.y << '\n';
		Require(averageTravel >= 10.0f, "Chop blood flies toward the enemy");

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief 指定フレーム数だけ敵を動かし、毎フレーム描画して刃の姿勢を更新してから火花を更新する
	 * @param enemy 動かす敵
	 * @param renderer スキニングに使うRenderer
	 * @param velocity 1秒あたりの移動量
	 * @param frameCount 進めるフレーム数
	 * @param recordSparks true なら、そのフレームに出た火花の位置と個数を比較用に出力する
	 * @return 期間中に同時に存在した火花の最大数
	 */
	std::size_t StepEnemy(GameObject* enemy, Renderer& renderer, const Vector3& velocity, int frameCount, bool recordSparks = false)
	{
		constexpr float DeltaTime = 1.0f / 60.0f;
		SkeletalMeshRenderer* meshRenderer = enemy->GetComponent<SkeletalMeshRenderer>();
		WeaponSparkEmitter* emitter = enemy->GetComponent<WeaponSparkEmitter>();
		Transform* transform = enemy->GetTransform();
		std::size_t maximumCount = 0;
		for (int frame = 0; frame < frameCount; ++frame)
		{
			transform->SetWorldPosition(transform->GetWorldPosition() + velocity * DeltaTime);
			StepRuntime(meshRenderer->GetOwner()->GetComponent<Animator>(), DeltaTime);
			meshRenderer->GetOwner()->LateUpdateRuntime();
			meshRenderer->Draw(&renderer);
			StepRuntime(emitter, DeltaTime);
			const std::vector<ParticleSystem::Particle>& sparks = emitter->GetSparks().GetParticles();
			if (recordSparks)
			{
				std::ostringstream positions;
				positions << std::setprecision(std::numeric_limits<float>::max_digits10);
				std::size_t emittedCount = 0;
				for (const ParticleSystem::Particle& spark : sparks)
				{
					// 発生したフレームでは既存のパーティクルを先に進めるので、経過時間0のパーティクルだけを記録する。
					if (spark.age != 0.0f) continue;
					++emittedCount;
					positions << ' ' << spark.position.x << ' ' << spark.position.y << ' ' << spark.position.z;
				}
				std::cout << "SparkFrame " << frame << ' ' << emittedCount << positions.str() << '\n';
			}
			maximumCount = (std::max)(maximumCount, sparks.size());
		}
		return maximumCount;
	}

	/**
	 * @brief AlphaSceneの敵が、鉈を引きずって歩く間だけ床から火花と光を出すことを確かめる
	 *
	 * 敵を周りに何も無い場所の床の上へ移し、AIを動かさずにアニメーションと移動だけを進める。
	 * 歩くと刃が床をこすって火花が出て、止まる・床から離れると新しい火花が出なくなり、残った火花も寿命で消える。
	 * @param renderer スキニングに使うRenderer
	 */
	void TestEnemyDragSparks(Renderer& renderer)
	{
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::AlphaScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr, "AlphaScene must load");
		scene->StartEditor();
		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();

		GameObject* enemy = scene->FindGameObject("Enemy");
		Require(enemy != nullptr, "AlphaScene must contain the enemy");
		Animator* playback = enemy->GetComponent<Animator>();
		WeaponSparkEmitter* emitter = enemy->GetComponent<WeaponSparkEmitter>();
		Require(playback && emitter, "Enemy must have its animator and the weapon spark emitter");

		// 家の床や壁に当たらないよう、ステージから離れた場所に十分広い床を置く。
		const Vector3 enemyPosition(0.0f, -1000.0f, 0.0f);
		GameObject* floor = GameObject::Instantiate("SparkTestFloor");
		floor->GetTransform()->SetLocalPosition(enemyPosition - Vector3(0.0f, 0.5f, 0.0f));
		floor->AddComponent<BoxCollider>()->SetSize(400.0f, 1.0f, 400.0f);
		// 生成したGameObjectは次の更新でシーンへ加わり、それまではレイ判定の対象にならない。
		StepRuntime(scene, 0.0f);
		enemy->GetTransform()->SetWorldPosition(enemyPosition);
		Vector3 forward = enemy->GetTransform()->GetForward();
		forward.y = 0.0f;
		forward.Normalize();

		playback->SetLoop(true);
		playback->SetAnimation("Warden_DragWalk_v30");
		playback->Play();
		emitter->StartRuntime();

		// シーンの歩く速さ（14単位/秒）で1秒歩くと、刃が床をこすって火花と光が出る。
		// 改修前後で出るフレームと位置を照合できるよう、この試験だけ乱数の種を固定する。
		RandomUtility::GetEngine().seed(5);
		const std::size_t walkingCount = StepEnemy(enemy, renderer, forward * 14.0f, 60, true);
		std::cout << "sparks while walking: max " << walkingCount << ", glows " << emitter->GetGlows().GetParticles().size() << '\n';
		Require(emitter->IsTouchingFloor(), "Dragged cleaver must touch the floor");
		Require(walkingCount > 0, "Dragging the cleaver must emit sparks");
		Require(!emitter->GetGlows().GetParticles().empty(), "Dragging the cleaver must light the contact point");
		for (const ParticleSystem::Particle& spark : emitter->GetSparks().GetParticles())
		{
			Require(spark.position.y >= enemyPosition.y - 0.01f, "Sparks must stay above the floor");
			Require((spark.position - enemy->GetTransform()->GetWorldPosition()).Length() < 40.0f, "Sparks must start near the enemy");
		}

		// アニメーションも移動も止めると刃先が動かないため、新しいパーティクルは出ず、残りも寿命の上限0.55秒を過ぎて消える。
		playback->Pause();
		StepEnemy(enemy, renderer, Vector3::Zero, 40);
		Require(emitter->IsTouchingFloor() && emitter->GetSparks().GetParticles().empty() && emitter->GetGlows().GetParticles().empty(),
			"Standing still must stop the sparks and the glow");

		// 床の上10単位へ浮かせて歩くと、刃が床に届かないためパーティクルは出ない。
		playback->Play();
		enemy->GetTransform()->SetWorldPosition(enemyPosition + Vector3(0.0f, 10.0f, 0.0f));
		const std::size_t liftedCount = StepEnemy(enemy, renderer, forward * 14.0f, 40);
		Require(!emitter->IsTouchingFloor() && liftedCount == 0 && emitter->GetGlows().GetParticles().empty(), "Cleaver above the floor must not emit");

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}

	/**
	 * @brief ParticleSceneがEdit中からパーティクルを出し、Play中は往復する敵の鉈から火花が出ることを確かめる
	 * @param renderer スキニングに使うRenderer
	 */
	void TestParticleScene(Renderer& renderer)
	{
		constexpr float DeltaTime = 1.0f / 60.0f;
		SceneManager& manager = SceneManager::GetInstance();
		manager.RequestChangeScene(SceneName::ParticleScene);
		manager.ApplyPendingChanges();
		Scene* scene = manager.GetCurrentScene();
		Require(scene != nullptr && manager.IsEditMode(), "ParticleScene must load in Edit");
		scene->StartEditor();

		// シーンが実際に描画する床で、照明を掛ける元の色をテクスチャから取得できることを確かめる。
		GameObject* floor = scene->FindGameObject("Floor");
		Require(floor && floor->GetComponent<MeshRenderer>(), "ParticleScene must have a floor renderer");
		const std::shared_ptr<StaticMesh> floorMesh = floor->GetComponent<MeshRenderer>()->GetStaticMesh();
		Require(floorMesh && !floorMesh->GetMaterials().empty() && floorMesh->GetMaterials().front().textureEnable &&
			!floorMesh->GetTextures().empty() && floorMesh->GetTextures().front() && floorMesh->GetTextures().front()->diffuse,
			"ParticleScene floor has a diffuse texture");

		GameObject* sparkPreview = scene->FindGameObject("SparkPreview");
		GameObject* dustPreview = scene->FindGameObject("DustPreview");
		Require(sparkPreview && dustPreview, "ParticleScene must contain the previews");
		ParticleEmitter* sparkEmitter = sparkPreview->GetComponent<ParticleEmitter>();
		ParticleEmitter* dustEmitter = dustPreview->GetComponent<ParticleEmitter>();
		Require(sparkEmitter && dustEmitter && sparkEmitter->GetEffectName() == "CleaverSpark", "Previews use the saved effects");

		// Edit中もPreviewInEditの発生元はパーティクルを出し続ける。煙は1.5秒ごとに12パーティクルまとめて出し、時間による発生は無い。
		for (int frame = 0; frame < 100; ++frame)
		{
			sparkEmitter->UpdateEditor(DeltaTime);
			dustEmitter->UpdateEditor(DeltaTime);
		}
		std::cout << "edit preview: sparks " << sparkEmitter->GetParticleSystem().GetParticles().size()
			<< ", dust " << dustEmitter->GetParticleSystem().GetParticles().size() << '\n';
		Require(!sparkEmitter->GetParticleSystem().GetParticles().empty(), "Spark preview emits in Edit");
		Require(dustEmitter->GetParticleSystem().GetParticles().size() == 12, "Dust preview bursts on its interval");
		for (const ParticleSystem::Particle& spark : sparkEmitter->GetParticleSystem().GetParticles())
		{
			// 床と跳ね返る設定なので、発生元の下の床（高さ0）より下へは落ちない。
			Require(spark.position.y >= -0.01f, "Preview sparks bounce on the scene floor");
		}

		manager.RequestEnterPlayMode();
		manager.ApplyPendingChanges();
		GameObject* warden = scene->FindGameObject("WardenDragPreview");
		Require(warden != nullptr, "ParticleScene must contain the dragging enemy");
		SkeletalMeshRenderer* meshRenderer = warden->GetComponent<SkeletalMeshRenderer>();
		WeaponSparkEmitter* weaponEmitter = warden->GetComponent<WeaponSparkEmitter>();
		Require(meshRenderer && weaponEmitter && warden->GetComponent<PingPongMover>(), "Dragging enemy components");
		const Vector3 startPosition = warden->GetTransform()->GetWorldPosition();

		std::size_t maximumSparks = 0;
		for (int frame = 0; frame < 90; ++frame)
		{
			StepRuntime(scene, DeltaTime);
			meshRenderer->Draw(&renderer);
			maximumSparks = (std::max)(maximumSparks, weaponEmitter->GetSparks().GetParticles().size());
		}
		const float traveled = (warden->GetTransform()->GetWorldPosition() - startPosition).Length();
		std::cout << "particle scene: enemy moved " << traveled << ", sparks max " << maximumSparks << '\n';
		Require(Near(traveled, 14.0f * 1.5f, 0.5f), "Enemy walks back and forth at the walking speed");
		Require(maximumSparks > 0, "Dragging enemy emits sparks in the particle scene");

		manager.RequestStopPlayMode();
		manager.ApplyPendingChanges();
	}
}

/** @brief 汎用パーティクルの設定・動き・頂点と、鉈の火花・調整用シーンの発生条件を検証する */
int main()
{
	const std::filesystem::path projectDir = std::filesystem::current_path();
	SceneManager& manager = SceneManager::GetInstance();
	try
	{
		TestEffectSettings();
		TestEffectLibrary();
		TestSimulation();
		TestEmitRanges();
		TestVertices();
		TestComponentMath();
		TestTextureTiles();
		TestBounceDampsRotation();
		TestBloodMath();

		Require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_MULTITHREADED)), "COM initialization");
		Require(SUCCEEDED(Renderer::InitDevice()), "D3D initialization failed");
		ComponentFactory::RegisterComponents();
		AssetRegistry::GetInstance().Init(projectDir / "assets");
		SoundDataBase::GetInstance().Init(projectDir / "assets/Sound/SoundDatabase.json");

		constexpr UINT Width = 320;
		constexpr UINT Height = 180;
		HWND window = CreateWindowExW(0, L"STATIC", L"Particle test", WS_OVERLAPPEDWINDOW, 0, 0, Width, Height, nullptr, nullptr, GetModuleHandleW(nullptr), nullptr);
		Require(window != nullptr, "Hidden window");
		Renderer renderer;
		Require(SUCCEEDED(renderer.InitWindow(Width, Height, window)), "Window renderer");

		TestZeroTimeKeepsEmissionProgress();
		TestEnemyDragSparks(renderer);
		TestParticleScene(renderer);
		TestBurstAndBottle();
		TestPlayerBloodEmitter(renderer);
		TestChopBlood(renderer);

		renderer.UninitWindow();
		DestroyWindow(window);
		manager.Uninit();
		std::cout << "PASS: effect settings, library, simulation, emit ranges, vertices, component math, texture tiles, bounce rotation, blood math, "
			"enemy drag sparks, particle scene, burst emitters and bottle shards, view-space blood, chop blood\n";
		std::cout.flush();
		std::_Exit(0);
	}
	catch (const std::exception& error)
	{
		std::filesystem::current_path(projectDir);
		std::cerr << "FAIL: " << error.what() << '\n';
		std::cerr.flush();
		// シーンを残したまま静的オブジェクトの破棄へ進むとプロセスが終了しない場合があるため、ここで終える。
		std::_Exit(1);
	}
}
