#pragma once
#include "NavigationBuildSource.h"
#include <vector>
#include "NavigationBuildSetting.h"
#include "DetourNavMesh.h"
#include <string>
class dtNavMesh;
class dtNavMeshQuery;
class dtQueryFilter;
/**
 * @brief NavMeshの生成と経路探索を行う
 */
class NavigationSystem
{

public:
	/**
	 * @brief 目的地へそのまま到達できない場合の扱い
	 */
	enum class PathGoalPolicy
	{
		Exact,				//目的地のポリゴンまで届く場合だけ経路を返す
		ClosestReachable,	//届かない場合も、到達できる範囲で目的地の近くまでの経路を返す
	};

private:

	static constexpr int MaxQueryNodes = 2048;	// 経路を探す途中で調査・記録できる量
	static constexpr unsigned short NavFlagWalk = 0x01; //歩いて通行可能であることを表す 検索フィルタ
	static constexpr unsigned char NavAreaGround = 0;        //通常の地面を表すAreaID


	NavigationSystem() = default;

	/**
	 * @brief 歩いて通行できるポリゴンだけを検索対象にするフィルターを作成する
	 * @return 経路探索と位置検索で共通して使うフィルター
	 */
	static dtQueryFilter CreateWalkableFilter();

	dtNavMeshQuery* mNavMeshQuery = nullptr;	///<dtNavMeshに保存されているナビメッシュを使って、経路探索や位置検索を行うクラス
	dtNavMesh* mNavMesh = nullptr;	///<Detourが経路探索に使用する実行時の完成したナビメッシュデータ
									///<Recastナビメッシュを生成する　Detour生成されたナビメッシュ上で経路探索する
	// 通常の位置補正は近距離に限定し、別フロアへの誤吸着を防ぐ。
	DirectX::SimpleMath::Vector3 mSearchExtents = DirectX::SimpleMath::Vector3(14.0f, 18.0f, 14.0f);
	// 目的地だけはNavMeshの端から外れたターゲットに対応できるよう、再検索範囲を広げる。
	DirectX::SimpleMath::Vector3 mFallbackSearchExtents = DirectX::SimpleMath::Vector3(20.0f, 20.0f, 20.0f);
	// 音は床の無い場所でも鳴るため、ClosestReachableの場合だけ敵に聞こえる距離まで検索範囲を広げる。
	DirectX::SimpleMath::Vector3 mReachableSearchExtents = DirectX::SimpleMath::Vector3(500.0f, 500.0f, 500.0f);

	/**
	 * @brief 指定した扱いで開始座標から目的座標までの移動用の座標列を求める
	 * @param startPosition 経路探索の開始座標
	 * @param endPosition 経路探索の目的座標
	 * @param policy 目的地へそのまま到達できない場合の扱い
	 * @param outPath 取得した移動用の座標列
	 * @return 経路を取得できた場合true
	 */
	bool FindPathWithPolicy(
		const DirectX::SimpleMath::Vector3& startPosition,
		const DirectX::SimpleMath::Vector3& endPosition,
		PathGoalPolicy policy,
		std::vector<DirectX::SimpleMath::Vector3>& outPath
	) const;

	/**
	 * @brief 指定した検索範囲内で最寄りの通行可能なNavMesh地点を探す
	 * @param position 検索の基準となるワールド座標
	 * @param outNearestPosition 見つかったNavMesh上の最寄り座標
	 * @param outPolyRef 見つかったポリゴンの参照ID
	 * @param searchBounds X・Y・Z各方向の検索範囲
	 * @return 地点を取得できた場合true
	 */
	bool FindNearestPointInBounds(
		const DirectX::SimpleMath::Vector3& position,
		DirectX::SimpleMath::Vector3& outNearestPosition,
		dtPolyRef& outPolyRef,
		const DirectX::SimpleMath::Vector3& searchBounds
	) const;
public:
	~NavigationSystem();
	void Clear();

	bool IsReady()const
	{
		return mNavMesh != nullptr && mNavMeshQuery != nullptr;
	}
	static NavigationSystem& GetInstance()
	{
		static NavigationSystem instance;
		return instance;
	}

	bool CollectGeometry
	(
		const std::vector<NavigationBuildSource>& sources,
		std::vector<float>& outVertices,
		std::vector<int>& outIndices
	);

	bool Build
	(
		const std::vector<float>& vertices,
		const std::vector<int>& indices,
		const NavigationBuildSetting& settings
	);

	bool CollectNavMeshDebugGeometry(std::vector<float>& outVertices, std::vector<unsigned int>& outLineIndices, std::vector<unsigned int>& outTriangleIndices) const;

	bool FindNearestPoint(	///< 指定範囲内で最も近いナビメッシュ上の地点と、その地点が属するポリゴンを探す
		const DirectX::SimpleMath::Vector3& position,
		DirectX::SimpleMath::Vector3& outNearestPosition,
		dtPolyRef& outPolyRef	//dtPolyRef : Detour内のNavMeshポリゴンを識別するID
	) const;

	bool FindPolygonPath(	///<開始ポリゴンから目的ポリゴンまでのポリゴン経路を取得
		const DirectX::SimpleMath::Vector3& startPosition,
		const DirectX::SimpleMath::Vector3& endPosition,
		std::vector<dtPolyRef>& outPolygonPath,
		DirectX::SimpleMath::Vector3& outNearestStart,
		DirectX::SimpleMath::Vector3& outNearestEnd,
		PathGoalPolicy policy = PathGoalPolicy::Exact
	) const;

	bool FindPath(
		const DirectX::SimpleMath::Vector3& startPosition,
		const DirectX::SimpleMath::Vector3& endPosition,
		std::vector<DirectX::SimpleMath::Vector3>& outPath
	) const;

	/**
	 * @brief 目的地へ届かない場合でも、到達できる範囲で目的地の近くまでの経路を求める
	 *
	 * 音源のように床の上とは限らず、NavMeshと離れていたり通路とつながっていない地点へ向かうときに使う。
	 * 通路とつながっていない場合の終点は、Detourが選んだ経路の最後のポリゴン上で目的地に最も近い地点になる。
	 * @param startPosition 経路探索の開始座標
	 * @param endPosition 向かいたい座標
	 * @param outPath 取得した移動用の座標列
	 * @return 経路を取得できた場合true。開始地点付近にNavMeshが無い場合などはfalse
	 */
	bool FindPathToClosestReachablePoint(
		const DirectX::SimpleMath::Vector3& startPosition,
		const DirectX::SimpleMath::Vector3& endPosition,
		std::vector<DirectX::SimpleMath::Vector3>& outPath
	) const;

	bool FindRandomPointAround(
		const DirectX::SimpleMath::Vector3& centerPosition,
		float radius,
		DirectX::SimpleMath::Vector3& outRandomPosition
	) const;

	bool SaveNavMesh(const std::string& filePath) const;
	bool LoadNavMesh(const std::string& filePath);


	NavigationSystem(const NavigationSystem&) = delete;					///<コピーコンストラクタ削除
	NavigationSystem& operator = (const NavigationSystem&) = delete;	///<コピー代入演算子削除

};

