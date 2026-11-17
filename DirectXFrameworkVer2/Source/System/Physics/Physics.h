#pragma once
#include <SimpleMath.h>
#include "GameObject.h"
#include <vector>

class Collider;
struct PhysicsQueryFilter;


class Physics
{
public:

	/**
 * @brief 発射するレイの設定
 */
	struct Ray
	{
		DirectX::SimpleMath::Vector3 origin;	//発射位置
		DirectX::SimpleMath::Vector3 direction;	//発射方向
		float distance;	//レイの長さ
	};

	/**
	 * @brief レイの照射結果
	 */
	struct RaycastHit
	{
		bool isHit;								//当ったか
		float distance;							//発射位置からの距離
		GameObject* hitObject;					//当ったオブジェクト
	};

	/**
	 * @brief Collider同士の重なり判定結果
	 */
	struct CollisionHit
	{
		bool isHit = false;                 //重なっているColliderが見つかったか
		Collider* hitCollider = nullptr;    //重なった相手Collider
		GameObject* hitObject = nullptr;    //重なった相手ゲームオブジェクト
		DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero; //移動中に最初に衝突した位置
	};

	/**
	 * @brief ワールド空間上のカプセル
	 *
	 * bottom/top はカプセルの円柱部分の中心線の両端です。高さが
	 * 直径以下の場合でも、bottom と top が同じ位置の球として扱えます。
	 */
	struct Capsule
	{
		DirectX::SimpleMath::Vector3 bottom = DirectX::SimpleMath::Vector3::Zero;	//下側の半球の中心
		DirectX::SimpleMath::Vector3 top = DirectX::SimpleMath::Vector3::Zero;		//上側の半球の中心
		float radius = 0.0f;														//半径
	};

	/**
	 * @brief カプセルを移動したときの最初の衝突結果
	 */
	struct SweepHit
	{
		bool isHit = false;
		float distance = 0.0f;														//移動開始位置から、最初に衝突するまでの移動距離
		Collider* hitCollider = nullptr;											//実際に衝突したColliderそのもの
		GameObject* hitObject = nullptr;											//衝突したColliderを持っているGameObject
		DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;
		DirectX::SimpleMath::Vector3 normal = DirectX::SimpleMath::Vector3::Zero;	//衝突した面の法線
	};

	/**
	 * @brief 2つのColliderの重なりを解消するための押し出し結果
	 */
	struct PenetrationHit
	{
		bool isOverlapping = false;
		DirectX::SimpleMath::Vector3 direction = DirectX::SimpleMath::Vector3::Zero; // 第1引数を押し出すワールド方向（単位ベクトル）
		float depth = 0.0f; // ワールド空間の押し出し距離。接触のみの場合は0
		const Collider* hitCollider = nullptr;
	};

	/**
	 * @brief KinematicMoverによる移動解決の結果
	 */
	struct MoveResult
	{
		DirectX::SimpleMath::Vector3 startPosition = DirectX::SimpleMath::Vector3::Zero;
		DirectX::SimpleMath::Vector3 requestedMove = DirectX::SimpleMath::Vector3::Zero;
		DirectX::SimpleMath::Vector3 position = DirectX::SimpleMath::Vector3::Zero;
		DirectX::SimpleMath::Vector3 actualMove = DirectX::SimpleMath::Vector3::Zero; // 初期めり込み補正を含む変位
		bool isHit = false; // めり込み補正またはSweepで衝突したか
		bool isSupported = false; // 未対応形状は開始位置のまま返す
		PenetrationHit penetration{};
		SweepHit sweep{};
		int penetrationIterations = 0;
		int sweepIterations = 0;
	};

	
	/**
	 * @brief 2つのColliderのワールド姿勢から重なりを解消する方向と距離を求める
	 * @param first 押し出し方向を求めるCollider
	 * @param firstWorld firstのワールド行列
	 * @param second 衝突相手のCollider
	 * @param secondWorld secondのワールド行列
	 * @return 重なりの有無、押し出し方向、深さを含む結果
	 */
	static PenetrationHit ComputePenetration(const Collider& first,
		const DirectX::SimpleMath::Matrix& firstWorld, const Collider& second,
		const DirectX::SimpleMath::Matrix& secondWorld);

	
	//static std::vector<DebugLine> s_DebugLines;
	static void DrawRay(
		Physics::Ray ray,
		DirectX::SimpleMath::Vector3 color,
		float duration = 0.0f);

	//static std::vector<LineRenderer*> m_debugRays;	//描画するレイ
	/**
	 * @brief シーン内のColliderへレイを照射し、最も近い衝突を返す
	 * @param ray 発射するレイ
	 * @param owner 自己衝突判定から除外するGameObject
	 * @param adminLayerMask 衝突判定対象のレイヤー
	 * @return 最も近いColliderとの衝突結果
	 */
	static RaycastHit Raycast(const Ray& ray, GameObject* owner = nullptr,LayerMask adminLayerMask = AllLayerMask);
	/**
	 * @brief 除外条件を指定してシーン内のColliderへレイを照射し、最も近い衝突を返す
	 *
	 * 自分（子も含む）とは別に、もう1つのGameObjectも判定から外したい場合に使う。
	 * @param ray 発射するレイ
	 * @param filter 自己衝突・個別除外・レイヤーの条件
	 * @return 最も近いColliderとの衝突結果
	 */
	static RaycastHit Raycast(const Ray& ray, const PhysicsQueryFilter& filter);
	/**
	 * @brief 始点から対象までの区間で、対象以外のColliderにレイが遮られているかを調べる
	 * @param ray 始点・向きと、対象までの距離を設定したレイ
	 * @param owner 判定から除外するGameObject。子孫も除外される
	 * @param target 遮蔽物として扱わないGameObject。子孫のColliderも対象の一部として扱う
	 * @param tolerance 対象の手前この距離以内で当たったColliderは、遮蔽物として扱わない
	 * @return 遮られている場合はtrue
	 */
	static bool IsOccluded(const Ray& ray, GameObject* owner, const GameObject* target, float tolerance);
	static CollisionHit OverlapCollider(const Collider& collider, const DirectX::SimpleMath::Matrix& colliderWorldMatrix, GameObject* owner = nullptr, LayerMask layerMask = AllLayerMask); //指定姿勢のColliderとシーン内Colliderの重なりを調べる
	static CollisionHit SweepCollider(const Collider& collider, const DirectX::SimpleMath::Matrix& startWorldMatrix, const DirectX::SimpleMath::Vector3& movement, GameObject* owner = nullptr, LayerMask layerMask = AllLayerMask); //Colliderを移動させ、移動中に最初に衝突する位置を調べる
	/**
	 * @brief 指定したカプセルを移動させ、最初に接触するColliderを返す
	 * @param capsule 移動開始時のワールド空間カプセル
	 * @param movement 移動量
	 * @param owner 自己衝突判定から除外するGameObject
	 * @param layerMask 衝突判定対象のレイヤー
	 * @return Box/OBB、Capsule、MeshColliderとの最初の接触結果
	 */
	static SweepHit CapsuleCast(const Capsule& capsule, const DirectX::SimpleMath::Vector3& movement, GameObject* owner = nullptr, LayerMask layerMask = AllLayerMask);
	//static void DrawRay(Ray3D ray, DirectX::SimpleMath::Vector3 color = DirectX::SimpleMath::Vector3(1.0f, 0.0f, 0.0f));	//始点から終点までレイを表示（デフォルトで赤色）
};

