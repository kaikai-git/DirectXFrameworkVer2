#pragma once
#include "NavigationBuildSource.h"
#include <vector>
#include "NavigationBuildSetting.h"
#include "NavigationObstacleVolume.h"
#include "DetourNavMesh.h"
#include <map>
#include <string>
#include <unordered_map>
#include <unordered_set>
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
	static constexpr unsigned short NavFlagBlocked = 0x02; //通行禁止のビットフラグ
	static constexpr unsigned char NavAreaGround = 0;        //通常の地面を表すAreaID
	// IsStraightWalkableで直進中に通過したポリゴンを記録できる数。
	// グリッドの隣接ノード同士のような短い区間の判定に使うため、これを超える区間は直進できないものとして扱う。
	static constexpr int MaxStraightWalkPolygons = 64;
	// IsWalkableWithinで、許容距離の円内から記録できるポリゴンの数。超えた分は経路探索で確かめる。
	static constexpr int MaxNearbyPolygons = 256;
	// IsWalkableWithinの経路に記録できるポリゴンと通過点の数。短い経路だけを調べるため、超える経路は許容距離を超えるとみなす。
	static constexpr int MaxShortPathPolygons = 64;


	NavigationSystem() = default;

	/**
	 * @brief 歩いて通行できるポリゴンだけを検索対象にするフィルターを作成する
	 * @return 経路探索と位置検索で共通して使うフィルター
	 */
	static dtQueryFilter CreateWalkableFilter();

	dtNavMeshQuery* mNavMeshQuery = nullptr;	///<dtNavMeshに保存されているナビメッシュを使って、経路探索や位置検索を行うクラス
	dtNavMesh* mNavMesh = nullptr;	///<Detourが経路探索に使用する実行時のビルド済みナビメッシュデータ
									///<Recastナビメッシュを生成する　Detour生成されたナビメッシュ上で経路探索する
	// NavMeshを破棄・差し替えるたびに増やす番号。
	// NavMeshから派生データを作るComponentが、焼き直しやシーンの読み込み直しを検知して作り直すために使う。
	unsigned int mNavMeshGeneration = 0;
	unsigned int mPathRevision = 0;			//通行可能な毛色が変化したことを通知
	using ObstaclePolygons = std::map<std::string, std::vector<dtPolyRef>>;
	ObstaclePolygons mObstaclePolygons;
	std::unordered_set<std::string> mBlockingObstacles;			//現在遮断しているオブジェクトのUUID
	std::unordered_map<dtPolyRef, unsigned int> mBlockCounts;	//各ポリゴンを遮断しているオブジェクトの数

	/**
	 * @brief 1枚のポリゴンを塞いでいる障害物の数を増減し、通行可否が変わるか調べる
	 *
	 * 障害物の範囲は重なることがあるため、ポリゴンごとに塞いでいる障害物の数を数え、最初の遮断と最後の解除だけでフラグを切り替える。
	 * @param ref 対象のポリゴン
	 * @param blocked 障害物が塞ぐ場合はtrue、外す場合はfalse
	 * @return 遮断数が0→1または1→0に変わり、ポリゴンのフラグを切り替える必要がある場合はtrue
	 */
	bool UpdateBlockCount(dtPolyRef ref, bool blocked);

	/**
	 * @brief 障害物ごとのポリゴン番号を、ビルド済みのNavMeshのポリゴン参照に変換する
	 * @param navMesh Recastのポリゴン順のまま作ったNavMesh
	 * @param obstaclePolyIndices 障害物の添字ごとの、その障害物が塞ぐポリゴンの番号
	 * @param obstacles ベイクに渡した障害物の範囲。添字はobstaclePolyIndicesと対応する
	 * @return 障害物のUUIDごとの、塞ぐポリゴンの参照。ポリゴンを1枚も塞がない障害物は含めない
	 */
	static ObstaclePolygons ToObstaclePolygons(
		const dtNavMesh& navMesh,
		const std::vector<std::vector<int>>& obstaclePolyIndices,
		const std::vector<NavigationObstacleVolume>& obstacles);

	/**
	 * @brief 用意し終えたNavMeshとQueryに差し替える
	 *
	 * BuildとLoadNavMeshは、新しいデータをすべて用意できてからここを呼ぶ。途中で失敗した場合は今のNavMeshがそのまま残る。
	 * @param navMesh 新しいNavMesh。所有権を受け取る
	 * @param navMeshQuery navMeshを検索するQuery。所有権を受け取る
	 * @param obstaclePolygons 障害物のUUIDとポリゴン参照の対応
	 */
	void ReplaceNavMesh(dtNavMesh* navMesh, dtNavMeshQuery* navMeshQuery, ObstaclePolygons obstaclePolygons);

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

	/**
	 * @brief NavMeshを破棄・差し替えるたびに変わる番号を返す
	 *
	 * 前回取得した値と異なれば、NavMeshが焼き直されたか別のNavMeshが読み込まれている。
	 * @return 現在のNavMeshの世代番号
	 */
	unsigned int GetNavMeshGeneration() const { return mNavMeshGeneration; }
	unsigned int GetPathRevision() const { return mPathRevision; }

	/**
	 * @brief ベイク済みの障害物が塞ぐポリゴンに、通行制限を追加または解除する
	 * @param ownerID 障害物のGameObjectのUUID
	 * @param blocked 障害物が通路を塞いでいる場合はtrue。同じ状態の再指定は無視する
	 */
	void SetObstacleBlocked(const std::string& ownerID, bool blocked);


	/**
	 * @brief していしたオブジェクトのUUIDがmObstaclePolygonsにそんざいするかを確認
	 *
	 * @param ownerID
	 * @return 
	 */
	bool HasObstaclePolygons(const std::string& ownerID) const;

	/**
	 * @brief 指定した障害物の担当範囲で現在も通行禁止のポリゴンの輪郭を集める
	 * @param ownerID 障害物のGameObjectのUUID
	 * @param outEdges 線分の始点・終点を2頂点ずつ格納する配列
	 */
	void CollectBlockedObstacleEdges(const std::string& ownerID, std::vector<DirectX::SimpleMath::Vector3>& outEdges) const;

	/**
	 * @brief 読み込み済みNavMeshの全タイルを囲む範囲を求める
	 * @param outMin 範囲の最小座標
	 * @param outMax 範囲の最大座標
	 * @return NavMeshが無い、またはポリゴンを持つタイルが1枚も無い場合はfalse
	 */
	bool GetNavMeshBounds(DirectX::SimpleMath::Vector3& outMin, DirectX::SimpleMath::Vector3& outMax) const;

	/**
	 * @brief 読み込み済みNavMeshを焼いたときのエージェント半径を返す
	 *
	 * 焼くときに渡した半径はタイルのヘッダーに保存されるため、ファイルから読み込んだNavMeshでも取得できる。
	 * NavMeshSurfaceをシーンから探さずに、焼き済みの範囲と同じ半径を使いたい場合に使う。
	 * @return エージェント半径。NavMeshが無い、またはデータを持つタイルが無い場合は0
	 */
	float GetBakedAgentRadius() const;

	/**
	 * @brief 指定した直方体の範囲に重なるポリゴンの中から、基準座標に最も近いNavMesh上の点を探す
	 *
	 * FindNearestPointより狭い範囲や縦長の範囲など、呼び出し側が検索範囲を決めたい場合に使う。
	 * @param position 検索の基準となるワールド座標
	 * @param halfExtents 基準座標からX・Y・Z各方向へ検索する距離
	 * @param outNearestPosition 見つかったNavMesh上の座標
	 * @return 範囲内に通行可能なポリゴンが無い場合はfalse
	 */
	bool FindNearestPointWithinExtents(
		const DirectX::SimpleMath::Vector3& position,
		const DirectX::SimpleMath::Vector3& halfExtents,
		DirectX::SimpleMath::Vector3& outNearestPosition
	) const;

	/**
	 * @brief NavMeshの表面に沿って、開始座標から目的座標まで縁にぶつからずに直進できるか調べる
	 *
	 * 壁を挟んだ2点は、間のNavMeshが壁から削られて途切れているため直進できない。
	 * @param from 直進を始めるNavMesh上の座標
	 * @param to 直進の目的となるNavMesh上の座標
	 * @return 目的座標と同じ面まで直進できる場合はtrue
	 */
	bool IsStraightWalkable(const DirectX::SimpleMath::Vector3& from, const DirectX::SimpleMath::Vector3& to) const;

	/**
	 * @brief 開始座標から目的座標まで、指定した長さ以内の経路でNavMesh上を移動できるか調べる
	 *
	 * FindPathと異なり、届かない場合でも許容距離の範囲より先は探索せず、ログも出さない。
	 * 壁の向こう側のように近くても遠回りが必要な2点を、短い時間で「直接は移動できない」と判定するために使う。
	 * @param from 開始座標
	 * @param to 目的座標
	 * @param maxPathLength 許容する経路の長さ
	 * @return 目的座標のポリゴンまで、maxPathLength以内の経路がある場合はtrue
	 */
	bool IsWalkableWithin(const DirectX::SimpleMath::Vector3& from, const DirectX::SimpleMath::Vector3& to, float maxPathLength) const;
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

	/**
	 * @brief 三角形の集まりからNavMeshを生成する
	 *
	 * seedPositionsを渡した場合は、どの基準点からも歩いてたどれない床（外の地面や入れない部屋など）を焼かない。
	 * 経路探索で行けない場所を残すと、近い点を探す処理がそこを拾って経路を作れなくなるうえ、データも大きくなるため。
	 * @param vertices 頂点座標（x, y, zの順）
	 * @param indices 3つで1つの三角形を表す頂点番号
	 * @param settings 生成の設定
	 * @param seedPositions NavMeshを残す基準点のワールド座標。空の場合は何も消さない
	 * @param obstacles 歩行面を分割し、障害物ごとの通行制限を設定する範囲
	 * @return 生成できた場合はtrue
	 */
	bool Build
	(
		const std::vector<float>& vertices,
		const std::vector<int>& indices,
		const NavigationBuildSetting& settings,
		const std::vector<DirectX::SimpleMath::Vector3>& seedPositions = {},
		const std::vector<NavigationObstacleVolume>& obstacles = {}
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

