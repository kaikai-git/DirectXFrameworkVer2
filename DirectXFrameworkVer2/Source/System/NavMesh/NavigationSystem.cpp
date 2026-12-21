#include "NavigationSystem.h"
#include "StaticMesh.h"
#include "Recast.h"
#include <algorithm>
#include <cmath>
#include <limits>
#include <iostream>
#include "DetourAlloc.h"
#include "DetourNavMesh.h"
#include "DetourNavMeshBuilder.h"
#include "DetourNavMeshQuery.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include "Physics/RandomUtility.h"
#include "Physics/PolygonMath.h"

namespace
{
    //Detourで生成したNavMeshをファイルへ保存・読み込みするための、バイナリ形式
       
    constexpr int NavMeshFileMagic = 0x4D534554;  //読み込んだファイルが、本当に自分のNavMeshファイルかを判定するための識別番号
    constexpr int LegacyNavMeshFileVersion = 1;
    constexpr int NavMeshFileVersion = 2;        // タイルの後ろに障害物のUUIDとポリゴン参照の対応を保存する
    constexpr std::uint32_t MaxObstacleIDLength = 128;

    //NavMeshファイルの先頭に保存する情報
    struct NavMeshFileHeader
    {
        int magic;                  //NavMeshFileMagicを保存
        int version;                //ファイル形式のバージョンを保存
        int tileCount;              //使用中のタイル数
        dtNavMeshParams params;     //DetourのNavMesh全体に関する初期化パラメータ
    };

    //各NavMeshタイルの直前に保存する情報
    struct NavMeshTileHeader
    {
        dtTileRef tileRef;          //Detourがタイルを識別するための参照値
        int dataSize;               //タイルのバイナリデータが何バイトか
    };

    /**
     * @brief Recast・Detourのオブジェクトを対応する解放関数で解放する
     *
     * NavMesh生成は途中で失敗する箇所が多く、その都度解放すると漏れやすいため、スコープの終了時に任せる。
     */
    template <typename ObjectType, void (*FreeFunction)(ObjectType*)>
    struct NavObjectDeleter
    {
        void operator()(ObjectType* object) const
        {
            FreeFunction(object);
        }
    };

    template <typename ObjectType, void (*FreeFunction)(ObjectType*)>
    using NavObjectPtr = std::unique_ptr<ObjectType, NavObjectDeleter<ObjectType, FreeFunction>>;
    using NavDataPtr = std::unique_ptr<unsigned char, NavObjectDeleter<void, dtFree>>;

    /**
     * @brief Vector3をDetourのfloat[3]座標形式へ変換する
     * @param position 変換する座標
     * @return x, y, zの順に並んだ配列
     */
    std::array<float, 3> ToDetourPosition(const DirectX::SimpleMath::Vector3& position)
    {
        return { position.x, position.y, position.z };
    }

    /**
     * @brief 障害物のIDとして使える長さか調べる
     *
     * ベイク時と読み込み時の検証で、有効な範囲（空でなく、MaxObstacleIDLengthバイト以内）を一か所で決める。
     * 読み込み時は、壊れたファイルの長さを信じて巨大な文字列を確保しないよう、文字列を作る前にこの関数で確かめる。
     * @param length IDのバイト数
     * @return 使える長さの場合はtrue
     */
    bool IsValidObstacleIDLength(std::size_t length)
    {
        return length > 0 && length <= MaxObstacleIDLength;
    }

    /**
     * @brief タイルがファイルへ保存する対象か調べる
     *
     * タイル数を数える処理と書き込む処理で条件が少しでも違うと、ヘッダーのタイル数と実際に書いた数がずれて
     * ファイルが読めなくなるため、条件をここにまとめる。
     * @param tile 調べるタイル
     * @return ヘッダーと中身のデータを持つ場合はtrue
     */
    bool IsSavableTile(const dtMeshTile* tile)
    {
        return tile && tile->header && tile->data && tile->dataSize > 0;
    }

    /** @brief Queryの作成で失敗した工程。Buildは工程ごとに別のログを出すため、呼び出し側で区別できるようにする */
    enum class QueryCreateResult
    {
        Success,                //作成と初期化に成功した
        AllocationFailed,       //Queryのメモリを確保できなかった
        InitializationFailed,   //NavMeshに対する初期化に失敗した
    };

    /**
     * @brief NavMeshに対する経路探索・位置検索用のQueryを作る
     * @param navMesh Queryが検索するNavMesh
     * @param maxNodes 経路探索の途中で調査・記録できるノード数
     * @param outQuery 作成したQueryの格納先。失敗した場合は空になる
     * @return 作成の結果。失敗した場合は、どの工程で失敗したか
     */
    QueryCreateResult CreateNavMeshQuery(const dtNavMesh& navMesh, int maxNodes,
        NavObjectPtr<dtNavMeshQuery, dtFreeNavMeshQuery>& outQuery)
    {
        outQuery.reset(dtAllocNavMeshQuery());
        if (!outQuery)
        {
            return QueryCreateResult::AllocationFailed;
        }

        if (dtStatusFailed(outQuery->init(&navMesh, maxNodes)))
        {
            outQuery.reset();
            return QueryCreateResult::InitializationFailed;
        }
        return QueryCreateResult::Success;
    }

    /**
     * @brief Compact Heightfieldの列（真上から見たマス1つ）の中心のワールド座標を求める
     *
     * Recastはグリッドの奥行き方向をyと呼ぶ（rcGetDirOffsetYなど）が、ここでは列の番号をx・zで受け取る。
     * @param chf 対象のCompact Heightfield
     * @param x 列の横方向の番号
     * @param z 列の奥行き方向の番号
     * @return 列の中心。xはワールドのX、yはワールドのZ
     */
    DirectX::SimpleMath::Vector2 GetCellCenter(const rcCompactHeightfield& chf, int x, int z)
    {
        return {
            chf.bmin[0] + (static_cast<float>(x) + 0.5f) * chf.cs,
            chf.bmin[2] + (static_cast<float>(z) + 0.5f) * chf.cs };
    }

    /**
     * @brief 床（span）の上端のワールドの高さを求める
     *
     * rcCompactSpan::yは、グリッドの奥行きではなく床の高さをボクセル単位で表す。
     * 床の高さはボクセルの上端に丸められているため、本当の床面はこの値から1ボクセル分下までの範囲にある。
     * @param chf 対象のCompact Heightfield
     * @param span 対象の床
     * @return 床の上端のワールドのY座標
     */
    float GetSpanTopY(const rcCompactHeightfield& chf, const rcCompactSpan& span)
    {
        return chf.bmin[1] + static_cast<float>(span.y) * chf.ch;
    }

    /** @brief Compact Heightfieldの1つの床（span）と、その床がある列の位置 */
    struct SpanLocation
    {
        int x = 0;      // 列の横方向の番号
        int z = 0;      // 列の奥行き方向の番号
        int index = -1; // spansとareasを引く床の番号。見つからない場合は-1
    };

    /**
     * @brief 基準点に最も近い、歩ける床を探す
     *
     * 敵が壁際に立っていると、真下の床は壁からエージェントの半径ぶん削られて、歩けない扱いになっていることがある。
     * そのため真下の列だけでなく、周りの列まで広げて探す。
     * @param chf 壁から削った後のCompact Heightfield
     * @param position 基準点のワールド座標
     * @param searchCells 真下の列から横方向に探す列の数(マス)
     * @return 見つかった床。見つからない場合はindexが-1
     */
    SpanLocation FindNearestWalkableSpan(const rcCompactHeightfield& chf, const DirectX::SimpleMath::Vector3& position, int searchCells)
    {
        //基準点から、出発する床を探す
        const int centerX = static_cast<int>(std::floor((position.x - chf.bmin[0]) / chf.cs));
        const int centerZ = static_cast<int>(std::floor((position.z - chf.bmin[2]) / chf.cs));

        SpanLocation nearest;
        float nearestDistanceSquared = (std::numeric_limits<float>::max)();
        for (int z = centerZ - searchCells; z <= centerZ + searchCells; ++z)
        {
            for (int x = centerX - searchCells; x <= centerX + searchCells; ++x)
            {
                if (x < 0 || z < 0 || x >= chf.width || z >= chf.height)
                {
                    continue;
                }

                //1本の列（真上から見たマス1つ）に重なっている床を1枚ずつ見て、基準点に一番近い床を選ぶ
                const rcCompactCell& cell = chf.cells[x + z * chf.width];
                const int end = static_cast<int>(cell.index + cell.count);
                // 同じ列の床は水平の位置が同じなので、列の中心は床ごとに求め直さない。
                const DirectX::SimpleMath::Vector2 cellCenter = GetCellCenter(chf, x, z);

                for (int index = static_cast<int>(cell.index); index < end; ++index)
                {
                    if (chf.areas[index] == RC_NULL_AREA)
                    {
                        continue;
                    }

                    //床が、基準点からどれだけ離れているかを求める（cellCenterのyはワールドのZ）
                    const float offsetX = cellCenter.x - position.x;
                    const float offsetY = GetSpanTopY(chf, chf.spans[index]) - position.y;
                    const float offsetZ = cellCenter.y - position.z;
                    const float distanceSquared = offsetX * offsetX + offsetY * offsetY + offsetZ * offsetZ;

                    //エージェントとの距離が最小の床を更新
                    if (distanceSquared < nearestDistanceSquared)
                    {
                        nearestDistanceSquared = distanceSquared;
                        nearest = { x, z, index };
                    }
                }
            }
        }
        return nearest;
    }

    /**
     * @brief 基準点から歩いてたどれない床を歩けない扱いにし、孤立した場所をNavMeshから除く
     *
     * たどる順番は結果に影響しないため、配列をスタックとして使う深さ優先探索でたどる。
     * @param chf 壁から削った後のCompact Heightfield
     * @param seedPositions 基準点のワールド座標
     * @param searchCells 基準点の床を探す範囲（列の数）
     * @return 歩けない扱いにした床の数。どの基準点も床に乗らなかった場合は、何も消さずに-1
     */
    int RemoveUnreachableSpans(rcCompactHeightfield& chf, const std::vector<DirectX::SimpleMath::Vector3>& seedPositions, int searchCells)
    {
        std::vector<unsigned char> isReached(static_cast<std::size_t>(chf.spanCount), 0);
        std::vector<SpanLocation> pending;

        for (const DirectX::SimpleMath::Vector3& seedPosition : seedPositions)
        {
            const SpanLocation start = FindNearestWalkableSpan(chf, seedPosition, searchCells);
            // 床が見つからない基準点と、別の基準点から既に積んだ床は、出発点にしない。
            if (start.index < 0 || isReached[start.index])
            {
                continue;
            }
            isReached[start.index] = 1;
            pending.push_back(start);
        }

        // 基準点が1つも床に乗らなかった場合に、ステージのNavMeshを全部消してしまわないよう、何もしない。
        if (pending.empty())
        {
            return -1;
        }

        while (!pending.empty())
        {
            const SpanLocation current = pending.back();
            pending.pop_back();

            const rcCompactSpan& span = chf.spans[current.index];

            //左、奥、右、手前の4方向について検証
            for (int direction = 0; direction < 4; ++direction)
            {
                // この向きの隣へは、段差が高すぎるか天井が低すぎて歩いて行けない。
                const int connection = rcGetCon(span, direction);
                if (connection == RC_NOT_CONNECTED)
                {
                    continue;
                }

                // RecastはXZ平面の奥行きをYと呼ぶため、奥行き方向のずれはrcGetDirOffsetYで求める。
                // 列の床はcells[列].indexから並んでいて、rcGetConは隣の列の何番目の床かを返すため、足すと通し番号になる。
                const int nextX = current.x + rcGetDirOffsetX(direction);
                const int nextZ = current.z + rcGetDirOffsetY(direction);
                const int next = static_cast<int>(chf.cells[nextX + nextZ * chf.width].index) + connection;

                // つながりは壁から削る前に作られているため、削られて歩けなくなった床の先へは進まない。
                if (chf.areas[next] == RC_NULL_AREA || isReached[next])
                {
                    continue;
                }

                //たどり着けた場合には裏具を立てる
                isReached[next] = 1;
                pending.push_back({ nextX, nextZ, next });
            }
        }

        //印の無い床を歩けない扱いにする
        int removedCount = 0;
        for (int index = 0; index < chf.spanCount; ++index)
        {
            //どの出発点からも、たどり着けなかった床をカウント（もともと歩けない床はカウントしない

            if (!isReached[index] && chf.areas[index] != RC_NULL_AREA)
            {
                chf.areas[index] = RC_NULL_AREA;
                ++removedCount;
            }
        }
        return removedCount;
    }

    using ObstacleCoverage = std::array<std::vector<std::size_t>, RC_WALKABLE_AREA>;

    /**
     * @brief 各床の遮断元の組み合わせをRecastの領域種別として記録する
     * NavMeshを生成する前に、どの床がどの障害物によって遮断されるのかを記録
     * 障害物の境界に合わせてNavMeshを分割できるようにする
     * @param chf 静的壁からエージェントの半径ぶん削った後の歩行面
     * @param obstacles 障害物ごとの水平輪郭と高さ範囲
     * @param outCoverage 領域種別ごとに、その床を塞ぐ障害物の添字を記録する配列
     * @return Recastが表現できる領域種別の数に収まった場合はtrue
     */
    bool MarkObstacleAreas(rcCompactHeightfield& chf, const std::vector<NavigationObstacleVolume>& obstacles,
        ObstacleCoverage& outCoverage)
    {
        using DirectX::SimpleMath::Vector2;
        std::map<int, std::vector<std::size_t>> spanCoverage;   //各Spanがどのオブジェクトによって遮断されているかを記録

        //NavMeshSurfaceから渡された障害物を、1つずつ調査
        for (std::size_t obstacleIndex = 0; obstacleIndex < obstacles.size(); ++obstacleIndex)
        {
            const NavigationObstacleVolume& obstacle = obstacles[obstacleIndex];
            if (obstacle.footprint.size() < 3)
            {
                continue;
            }

            //障害物を囲むAABBを求める オブジェクトの範囲から明らかに離れているセルを除外するため
            Vector2 minXZ = obstacle.footprint.front();
            Vector2 maxXZ = minXZ;
            for (const Vector2& vertex : obstacle.footprint)
            {
                minXZ = Vector2::Min(minXZ, vertex);
                maxXZ = Vector2::Max(maxXZ, vertex);
            }

            //ワールド座標をセル番号に変換する
            const int minX = static_cast<int>(std::clamp(std::floor((minXZ.x - chf.bmin[0]) / chf.cs), 0.0f, float(chf.width)));
            const int maxX = static_cast<int>(std::clamp(std::floor((maxXZ.x - chf.bmin[0]) / chf.cs), -1.0f, float(chf.width - 1)));
            const int minZ = static_cast<int>(std::clamp(std::floor((minXZ.y - chf.bmin[2]) / chf.cs), 0.0f, float(chf.height)));
            const int maxZ = static_cast<int>(std::clamp(std::floor((maxXZ.y - chf.bmin[2]) / chf.cs), -1.0f, float(chf.height - 1)));

            //求めたAABB内のセルを、XZ方向に順番に調べる
            for (int z = minZ; z <= maxZ; ++z)
            {
                for (int x = minX; x <= maxX; ++x)
                {
                    // 列の中心が障害物の輪郭の内側にある列だけを障害物の足元とみなす。
                    // 列の中心で判定するので、境界がマス単位できれいに分かれる。
                    if (!PolygonMath::IsPointInConvexPolygon(GetCellCenter(chf, x, z), obstacle.footprint))
                    {
                        continue;
                    }

                    //セルに対応するrcCompactCellを取得する
                    const rcCompactCell& cell = chf.cells[x + z * chf.width];

                    //セルに存在するすべてのSpanを調べる
                    for (int index = cell.index; index < int(cell.index + cell.count); ++index)
                    {
                        if (chf.areas[index] == RC_NULL_AREA)
                        {
                            continue;
                        }
                        // 床面の高さはボクセルの上端に丸められるため、その1セル分だけを判定に含める。
                        const float floorTop = GetSpanTopY(chf, chf.spans[index]);

                        //障害物と床の高さが重なっているか確認する
                        if (floorTop >= obstacle.minY && floorTop - chf.ch <= obstacle.maxY)
                        {
                            spanCoverage[index].push_back(obstacleIndex);
                        }
                    }
                }
            }
        }

      
        std::map<std::vector<std::size_t>, unsigned char> areaByCoverage;   //オブジェクトのの組み合わせをキーとし、AreaIDを値として保持するマップ

        for (const auto& [spanIndex, coverage] : spanCoverage)
        {
            //AreaIDを登録する 新しい組み合わせの時はAreaIDを発光
            const auto [entry, inserted] = areaByCoverage.try_emplace(coverage, static_cast<unsigned char>(areaByCoverage.size() + 1));
            const unsigned char area = entry->second;   //AreaIDを取得
            if (area >= RC_WALKABLE_AREA)
            {
                return false;
            }

            //AreaIDから障害物を逆引きできるように対応関係を記録
            if (inserted)
            {
                outCoverage[area] = coverage;
            }

            //実際にspnanのAreaIDを変更
            chf.areas[spanIndex] = area;
        }
        return true;
    }

    /**
     * @brief 生成の設定と入力頂点から、Recastの設定を作る
     *
     * 長さで指定された設定を、Recastが扱うボクセル単位に変換し、入力頂点を囲む範囲とグリッドの大きさも求める。
     * @param settings NavMesh生成の設定
     * @param vertices 頂点座標（x, y, zの順）
     * @return Recastの設定
     */
    rcConfig CreateRecastConfig(const NavigationBuildSetting& settings, const std::vector<float>& vertices)
    {
        const int vertexCount = static_cast<int>(vertices.size() / 3);

        rcConfig config{};
        config.cs = settings.cellSize;
        config.ch = settings.cellHeight;
        config.walkableSlopeAngle = settings.agentMaxSlope;
        config.walkableHeight = static_cast<int>(std::ceil(settings.agentHeight / config.ch));                              //エージェントの高さがボクセル何個分かを計算 ceil切り上げ処理 2.5->3
        config.walkableClimb =  static_cast<int>(std::floor(settings.agentMaxClimb / config.ch));                            //エージェントが乗り越えられる最大段差を、ボクセル何個分かに変換する floor小数点以下切り捨て2.5->2
        config.walkableRadius = static_cast<int>(std::ceil( settings.agentRadius /config.cs));                              //エージェントの半径を、水平方向のボクセル数に変換してwalkableRadiusに設定
        config.maxEdgeLen =static_cast<int>(settings.edgeMaxLength /config.cs);                                             // 輪郭を構成するエッジの最大長を、水平方向のボクセル数に変換する。
        config.maxSimplificationError =settings.edgeMaxError;                                                               // 輪郭を簡略化するときに許容する最大誤差を設定する。
        config.minRegionArea =static_cast<int>(settings.regionMinSize * settings.regionMinSize);                            // 削除対象となる孤立領域の最小面積を設定する。 // Recastでは面積として扱うため、設定値を二乗する。
        config.mergeRegionArea = static_cast<int>(settings.regionMergeSize *settings.regionMergeSize);                      // 周囲の領域へ統合する小領域の基準面積を設定する  Recastでは面積として扱うため、設定値を二乗する。
        config.maxVertsPerPoly = settings.verticesPerPolygon;                                                                // 1つのNavMeshポリゴンを構成できる最大頂点数を設定する。
        config.detailSampleDist =settings.detailSampleDistance < 0.9f ? 0.0f : config.cs *settings.detailSampleDistance;    // DetailMeshを生成するときのサンプリング間隔を設定する。0.9未満の場合はサンプリングを無効化し、それ以外はボクセル幅を基準に変換する。
        config.detailSampleMaxError = config.ch * settings.detailSampleMaxError;                                            // DetailMesh生成時に許容する最大誤差を、ボクセルの高さを基準に設定する。

        //ステージ全体の境界を計算する
        rcCalcBounds(vertices.data(), vertexCount, config.bmin, config.bmax);

        //Heightfieldの横幅と奥行きを計算する
        rcCalcGridSize(config.bmin, config.bmax, config.cs, &config.width, &config.height);

        std::cout
            << "Recast grid: "
            << config.width
            << " x "
            << config.height
            << std::endl;

        return config;
    }

    /**
     * @brief 三角形をボクセル化し、壁から削って距離場を作るところまでを行う
     *
     * 歩ける三角形の判定、ボクセル化、フィルタ、Compact化、壁からの削り、基準点から届かない床の削除、距離場の作成を順に行う。
     * 障害物の印付けはこの後に行うため、ここで作る距離場には障害物の境目が含まれない。
     * @param context Recastのログや処理時間計測に使う
     * @param config Recastの設定
     * @param vertices 頂点座標（x, y, zの順）
     * @param indices 3つで1つの三角形を表す頂点番号
     * @param seedPositions NavMeshを残す基準点のワールド座標。空の場合は何も消さない
     * @return 距離場まで作ったCompact Heightfield。失敗した場合は空
     */
    NavObjectPtr<rcCompactHeightfield, rcFreeCompactHeightfield> BuildCompactHeightfield(
        rcContext& context,
        const rcConfig& config,
        const std::vector<float>& vertices,
        const std::vector<int>& indices,
        const std::vector<DirectX::SimpleMath::Vector3>& seedPositions)
    {
        const int vertexCount = static_cast<int>(vertices.size() / 3);
        const int triangleCount = static_cast<int>(indices.size() / 3);

        NavObjectPtr<rcHeightfield, rcFreeHeightField> heightfield(   //最初に三角形をボクセル化したデータ
            rcAllocHeightfield());

        if (!heightfield)
        {
            std::cerr
                << "Failed to allocate heightfield."
                << std::endl;

            return {};
        }

        if (!rcCreateHeightfield(    //空のHeightfieldを、指定したサイズ・範囲・ボクセル解像度で初期化
            &context,
            *heightfield,
            config.width,   //x方向のセル数
            config.height,  //z方向のセル数
            config.bmin,    //NavMeshを生成する最小座標　範囲の左下・下側
            config.bmax,    //NavMeshを生成する最範座標　範囲の右上・上側
            config.cs,      //1セルの横幅
            config.ch)      //高さ方向の1ボクセルの高さ
            )
        {
            std::cerr
                << "Failed to create heightfield."
                << std::endl;

            return {};
        }

        //歩行可能な三角形を判定する
        std::vector<unsigned char> triangleAreas(triangleCount,RC_NULL_AREA);   //triangleCount 個の要素を持つ配列を作り、全要素を RC_NULL_AREA で初期化

        //最大傾斜を使って三角形を判定する
        //各三角形の向きから傾斜角を計算し、設定された最大傾斜角以下なら歩行可能としてマークする
        rcMarkWalkableTriangles
        (
            &context,
            config.walkableSlopeAngle,
            vertices.data(),
            vertexCount,
            indices.data(),
            triangleCount,
            triangleAreas.data()
        );

        //歩行可能三角形数をログへ出力
        const std::ptrdiff_t walkableTriangleCount = std::count(triangleAreas.begin(), triangleAreas.end(), RC_WALKABLE_AREA);

        std::cout
            << "Walkable triangles: "
            << walkableTriangleCount
            << " / "
            << triangleCount
            << std::endl;

        //三角形メッシュをボクセル化し、HeightfieldへSpanとして登録する
        if (!rcRasterizeTriangles(
            &context,
            vertices.data(),
            vertexCount,
            indices.data(),
            triangleAreas.data(),
            triangleCount,
            *heightfield,
            config.walkableClimb))
        {
            std::cerr
                << "Failed to rasterize triangles."
                << std::endl;

            return {};
        }

        //Heightfieldをフィルタリング
        {
            // 乗り越え可能な低い障害物を処理する
            rcFilterLowHangingWalkableObstacles(&context, config.walkableClimb, *heightfield);

            // 落差が大きすぎる崖際を歩行不可にする
            rcFilterLedgeSpans(&context, config.walkableHeight, config.walkableClimb, *heightfield);

            //  頭上の空間が足りない場所を歩行不可にする
            rcFilterWalkableLowHeightSpans(&context, config.walkableHeight, *heightfield);
        }

        //Compact Heightfieldを確保
        //CompactHeightField　Recastでナビメッシュを生成する途中に使われる、キャラクターが通れる空間だけを効率よくまとめたデータ
        //HeightFieldとの違い：rcRasterizeTrianglesによって作られるrcHeightfieldは、三角形モデルをボクセル化し、各マスに「物体が存在する高さ」を記録している
        NavObjectPtr<rcCompactHeightfield, rcFreeCompactHeightfield> compactHeightfield(rcAllocCompactHeightfield());

        if (!compactHeightfield)
        {
            return {};
        }

       //Compact Heightfieldを生成
        if (!rcBuildCompactHeightfield(
            &context,
            config.walkableHeight,
            config.walkableClimb,
            *heightfield,
            *compactHeightfield))
        {
            return {};
        }
        //Compact Heightfieldを生成後は元のHeightField削除
        heightfield.reset();

        //壁からエージェント半径分離す
        if (!rcErodeWalkableArea
        (
            &context,
            config.walkableRadius,
            *compactHeightfield
        ))
        {
            return {};
        }

        //資料に書くかも
        // 基準点から歩いてたどれない床（外の森や、入れない部屋など）を、区画分けの前に歩けない扱いにする。
        // ここで消した床はポリゴンにならないため、NavMeshのデータそのものが小さくなる。
        // 段差や天井の高さを考えたつながりと、壁から削った後の通れる幅がそろうこの時点でたどる。
        // 壁際に立つ基準点の真下の床は、エージェントの半径ぶん削られているため、その幅より少し広く探す。
        // どの基準点も床に乗らなかった場合、RemoveUnreachableSpansは床を消さずに-1を返し、生成はそのまま続ける。
        const int seedSearchCells = config.walkableRadius + 2;
        const int removedSpanCount = RemoveUnreachableSpans(*compactHeightfield, seedPositions, seedSearchCells);
        if (removedSpanCount > 0)
        {
            std::cout << "Removed unreachable spans: " << removedSpanCount << std::endl;
        }
        // 基準点を渡したのに1つも床に乗らなかった場合だけ警告する。基準点が無い場合は、もともと何も消さない指定なので警告しない。
        else if (removedSpanCount < 0 && !seedPositions.empty())
        {
            std::cerr << "NavigationSystem: No seed is on the walkable area. Isolated areas are kept." << std::endl;
        }

        //成功ログする
        std::cout << "Compact heightfield build succeeded" << std::endl;

        std::cout << "Compact span count: " << compactHeightfield->spanCount << std::endl;

        //DistanceFieldを生成する
        //Distance Field:CompactHeightFieldの各歩行可能地点が、歩行可能領域の境界からどれくらい離れているか

        if (!rcBuildDistanceField(&context, *compactHeightfield))
        {
            std::cerr << "Failed to build distance field" << std::endl;

            return {};
        }
        std::cout << "Distance field build succeeded." << std::endl;

        return compactHeightfield;
    }

    /**
     * @brief 領域分けからDetail Meshまでを行い、Detourへ渡すポリゴンを作る
     * @param context Recastのログや処理時間計測に使う
     * @param config Recastの設定
     * @param compactHeightfield 障害物の印付けまで済ませたCompact Heightfield
     * @param outPolyMesh 作成したポリゴンメッシュの格納先
     * @param outDetailMesh 作成したDetail Meshの格納先
     * @return すべて作成できた場合はtrue
     */
    bool BuildPolyMeshes(
        rcContext& context,
        const rcConfig& config,
        rcCompactHeightfield& compactHeightfield,
        NavObjectPtr<rcPolyMesh, rcFreePolyMesh>& outPolyMesh,
        NavObjectPtr<rcPolyMeshDetail, rcFreePolyMeshDetail>& outDetailMesh)
    {
        //Regionを生成する
        //Region:つながっている歩行可能セルを領域単位へまとめたもの
        //小さすぎる領域はconfig.minRegionAreaによって削除され、近接した小領域はconfig.mergeRegionAreaによって統合される
        if (!rcBuildRegions(
            &context,
            compactHeightfield,
            config.borderSize,
            config.minRegionArea,
            config.mergeRegionArea
        ))
        {
            std::cerr << "Failed to build regions." << std::endl;

            return false;
        }
        std::cout << "Region build succeeded." << std::endl;

        //ContourSetを確保する
        //ContourSetとは、Recastでナビメッシュを生成する途中に使われる、歩行可能な各Regionの外周を、頂点と線で表したデータの集合
        NavObjectPtr<rcContourSet, rcFreeContourSet> contourSet(rcAllocContourSet());
        if (!contourSet)
        {
            std::cerr << "Failed to allocate contour set" << std::endl;

            return false;
        }

        //ContourSetを生成する
        if (!rcBuildContours(
            &context,
            compactHeightfield,
            config.maxSimplificationError,
            config.maxEdgeLen,
            *contourSet))
        {
            std::cerr
                << "Failed to build contours."
                << std::endl;

            return false;
        }
        //生成したら輪郭数を表示する
        std::cout
            << "Contour build succeeded."
            << std::endl;

        std::cout
            << "Contour count: "
            << contourSet->nconts
            << std::endl;


        //rcPolyMeshを確保する
        //rcPolyMesh：rcContourSetの輪郭線をポリゴンに変換したデータ
        NavObjectPtr<rcPolyMesh, rcFreePolyMesh> polyMesh(rcAllocPolyMesh());

        if (!polyMesh)
        {
            std::cerr << "Failed to allocate poly mesh." << std::endl;

            return false;
        }

        //rcPolyMeshを生成する
        if (!rcBuildPolyMesh(
            &context,
            *contourSet,
            config.maxVertsPerPoly, //1つのポリゴンに使用できる最大頂点数
            *polyMesh))
        {
            std::cerr << "Failed to build poly mesh." << std::endl;

            return false;
        }

        //生成成功したらログ出力
        std::cout << "Poly mesh build succeeded." << std::endl;

        std::cout << "Poly mesh vertices: " << polyMesh->nverts << std::endl;

        std::cout << "Poly mesh polygons: " << polyMesh->npolys << std::endl;    //npolysが最終的なNavMeshポリゴン数

        // PolyMesh生成後はContourSetを使用しないため解放する
        contourSet.reset();

        //rcPolyMeshDetailを確保する
        NavObjectPtr<rcPolyMeshDetail, rcFreePolyMeshDetail> detailMesh(rcAllocPolyMeshDetail());

        if (!detailMesh)
        {
            std::cerr << "Failed to allocate detail mesh" << std::endl;

            return false;
        }

        //DetailMeshを生成する
        //DetailMesh:rcPolyMeshの各ポリゴンに、地面の細かな高さ情報を追加した三角形メッシュ
        if (!rcBuildPolyMeshDetail(
            &context,
            *polyMesh,
            compactHeightfield,
            config.detailSampleDist,
            config.detailSampleMaxError,
            *detailMesh
        ))
        {
            std::cerr << "Failed to build detail mesh" << std::endl;

            return false;
        }

        std::cout
            << "Detail mesh build succeeded."
            << std::endl;

        std::cout
            << "Detail meshes: "
            << detailMesh->nmeshes
            << std::endl;

        std::cout
            << "Detail vertices: "
            << detailMesh->nverts
            << std::endl;

        std::cout
            << "Detail triangles: "
            << detailMesh->ntris
            << std::endl;

        outPolyMesh = std::move(polyMesh);
        outDetailMesh = std::move(detailMesh);
        return true;
    }

    /**
     * @brief 障害物の境界で分かれたポリゴンを障害物ごとに記録し、全ポリゴンを普通の歩行面へ戻す
     *
     * MarkObstacleAreasで付けたareaは、Recastにポリゴンを障害物の境界で分けさせるための一時的な印。
     * 分割が済んだら、どの障害物がどのポリゴンを塞ぐかを記録したうえで、移動コストなどが他の床と変わらないよう普通の床に戻す。
     * 実行時の通行止めは、areaではなくポリゴンのフラグで切り替える。
     * @param polyMesh 障害物の印が付いたポリゴンメッシュ。areaとflagsを書き換える
     * @param coverage areaごとに、その床を塞ぐ障害物の添字を記録した配列
     * @param obstacleCount 障害物の数
     * @param groundArea 戻す先の、普通の床を表すarea
     * @param walkFlags 戻す先の、歩いて通れることを表すフラグ
     * @return 障害物の添字ごとの、その障害物が塞ぐポリゴンの番号
     */
    std::vector<std::vector<int>> TakeObstaclePolygonIndices(
        rcPolyMesh& polyMesh,
        const ObstacleCoverage& coverage,
        std::size_t obstacleCount,
        unsigned char groundArea,
        unsigned short walkFlags)
    {
        std::vector<std::vector<int>> obstaclePolyIndices(obstacleCount);

        for (int i = 0; i < polyMesh.npolys; ++i)
        {
            const unsigned char area = polyMesh.areas[i];

            // 普通の床はRC_WALKABLE_AREAのままなので、それより小さいareaは障害物の組み合わせの印。
            if (area < RC_WALKABLE_AREA)
            {
                //AreaIDからどのオブジェクトかを取得してポリゴンと紐づける
                for (std::size_t obstacleIndex : coverage[area])
                {
                    obstaclePolyIndices[obstacleIndex].push_back(i);
                }
            }
            polyMesh.areas[i] = groundArea;
            polyMesh.flags[i] = walkFlags;
        }
        return obstaclePolyIndices;
    }

    /**
     * @brief Recastのポリゴンから、Detourが経路探索に使うNavMeshを作る
     * @param polyMesh 歩行面に戻したポリゴンメッシュ
     * @param detailMesh ポリゴンごとの細かな高さを持つDetail Mesh
     * @param settings エージェントの大きさを取り出すNavMesh生成の設定
     * @param outNavMesh 作成したNavMeshの格納先
     * @param outNavDataSize 作成したDetourデータのバイト数。ログに使う
     * @return 作成できた場合はtrue
     */
    bool CreateDetourNavMesh(
        const rcPolyMesh& polyMesh,
        const rcPolyMeshDetail& detailMesh,
        const NavigationBuildSetting& settings,
        NavObjectPtr<dtNavMesh, dtFreeNavMesh>& outNavMesh,
        int& outNavDataSize)
    {
        //dtNavMeshCreateParamsを作成
        //dtNavMeshCreateParams :Recastで作成したデータを、Detourが使用できるNavMeshデータに変換するためにまとめる設定
        dtNavMeshCreateParams params{};

        //// rcPolyMesh
        params.verts = polyMesh.verts;
        params.vertCount = polyMesh.nverts;
        params.polys = polyMesh.polys;
        params.polyAreas = polyMesh.areas;
        params.polyFlags = polyMesh.flags;
        params.polyCount = polyMesh.npolys;
        params.nvp = polyMesh.nvp;

        // rcPolyMeshDetail
        params.detailMeshes = detailMesh.meshes;
        params.detailVerts = detailMesh.verts;
        params.detailVertsCount = detailMesh.nverts;
        params.detailTris = detailMesh.tris;
        params.detailTriCount = detailMesh.ntris;

        // エージェント情報
        params.walkableHeight = settings.agentHeight;
        params.walkableRadius = settings.agentRadius;
        params.walkableClimb = settings.agentMaxClimb;

        //ナビメッシュの範囲
        rcVcopy(params.bmin, polyMesh.bmin);
        rcVcopy(params.bmax, polyMesh.bmax);

        //ボクセルサイズ
        params.cs = polyMesh.cs;
        params.ch = polyMesh.ch;

        //検索高速化用データを作成
        params.buildBvTree = true;

        //Detourバイナリを生成する
        //Detourバイナリ：Dtour用に整理されたナビメッシュのバイト列
        unsigned char* rawNavData = nullptr;
        int navDataSize = 0;

        if (!dtCreateNavMeshData(   //dtNavMeshCreateParamsの設定をDetourが読み込める形式に変換し、1つの連続したメモリ領域へまとめる
            &params,
            &rawNavData,
            &navDataSize))
        {
            std::cerr << "Failed to create Detour navmesh data" << std::endl;

            return false;
        }
        // NavMeshへ登録できるまでは自分で解放する。途中で失敗して戻っても解放漏れが起きないよう、すぐに包む。
        NavDataPtr navData(rawNavData);

        //dtNavMeshを生成する
        //dtNavMesh:Detourがゲーム実行中に使用する、ビルド済みのナビメッシュを保持・管理するクラス
        //Detourバイナリを管理し、利用できる状態にするクラス
        NavObjectPtr<dtNavMesh, dtFreeNavMesh> navMesh(dtAllocNavMesh());

        if (!navMesh)
        {
            return false;
        }

        //dtStatus:Detourの関数が返す処理結果を成功・失敗・処理中のどれなのかと、その詳しい理由をビットフラグでまとめた戻り値の型
        const dtStatus status = navMesh->init(navData.get(), navDataSize, DT_TILE_FREE_DATA);

        if (dtStatusFailed(status))
        {
            // init失敗時はnavMeshへ所有権が移っていないため、navDataが解放する
            return false;
        }
        // DT_TILE_FREE_DATAを指定して初期化できたため、以降はnavMeshがデータを解放する。二重解放を防ぐため手放す。
        navData.release();

        outNavMesh = std::move(navMesh);
        outNavDataSize = navDataSize;
        return true;
    }
}


dtQueryFilter NavigationSystem::CreateWalkableFilter()
{
    dtQueryFilter filter; //dtQueryFilter なビメッシュ上のどのポリゴンを検索対象にするかを決めるフィルター

    filter.setIncludeFlags(NavFlagWalk);  //NavFlagWalkフラグを持つポリゴンだけ含める
    filter.setExcludeFlags(NavFlagBlocked); // 障害物が残っている面は経路・位置検索の両方から除く

    return filter;
}

NavigationSystem::~NavigationSystem()
{
    Clear();
}

/** @brief メッシュと、それに属するポリゴン参照をまとめて破棄する */
void NavigationSystem::Clear()
{
    if (mNavMeshQuery)
    {
        dtFreeNavMeshQuery(mNavMeshQuery);
        mNavMeshQuery = nullptr;
    }

    if (mNavMesh)
    {
        dtFreeNavMesh(mNavMesh);
        mNavMesh = nullptr;
    }

    // BuildとLoadNavMeshは新しいNavMeshへ差し替える直前に必ずここを通るため、
    // 破棄と差し替えの両方をこの1か所で派生データの作り直しのきっかけにできる。
    ++mNavMeshGeneration;
    ++mPathRevision;
    mObstaclePolygons.clear();
    mBlockingObstacles.clear();
    mBlockCounts.clear();
}


/**
 * @brief ゲーム実行中に通行可否を変更する
 */
void NavigationSystem::SetObstacleBlocked(const std::string& ownerID, bool blocked)
{
    const auto obstacle = mObstaclePolygons.find(ownerID);
    if (obstacle == mObstaclePolygons.end())
    {
        return;
    }
    // 同じ障害物を2回塞ぐ・2回外す呼び出しで、ポリゴンごとの遮断数がずれないよう、障害物の状態が変わるときだけ数え直す。
    bool changed;

    if (blocked)
    {
        changed =  mBlockingObstacles.insert(ownerID).second;
    }
    else
    {
        changed =  mBlockingObstacles.erase(ownerID) != 0;
    }

    if (!changed)
    {
        return;
    }

    bool pathChanged = false;

    for (dtPolyRef ref : obstacle->second)
    {
        // 他の障害物がまだ塞いでいる、または他の障害物が先に塞いでいたポリゴンは、通行可否が変わらないのでフラグを触らない。
        if (!UpdateBlockCount(ref, blocked))
        {
            continue;
        }

        //現在のポリゴンのフラグを取得
        unsigned short flags = 0;
        mNavMesh->getPolyFlags(ref, &flags);                                                          //指定したポリゴンが持っている現在のフラグを取得

        //遮断フラグを変更
        if (blocked)
        {
            mNavMesh->setPolyFlags(ref, flags | NavFlagBlocked);    //OR演算で遮断フラグを追加
        }
        else
        {
            mNavMesh->setPolyFlags( ref,flags & ~NavFlagBlocked);  //AND演算で遮断フラグを解除
        }
        pathChanged = true;
    }

    // 通行可否が変わったポリゴンが1枚でもあれば、経路を引き直させるためにリビジョンをちょうど1回だけ進める。
    if (pathChanged)
    {
        ++mPathRevision;
    }
}

bool NavigationSystem::UpdateBlockCount(dtPolyRef ref, bool blocked)
{
    // 最初の遮断と最後の解除だけが通行可否を変える。途中の増減では経路を再探索する必要がない。
    unsigned int& count = mBlockCounts[ref];
    if (blocked)
    {
        ++count;

        // 0→1になったときだけ、通行可能から通行不可に変わる。
        return count == 1;
    }

    --count;

    // 1→0になったときだけ、通行不可から通行可能に戻る。
    if (count != 0)
    {
        return false;
    }

    // 0件の項目を残さないことで、「何も塞いでいない」をmBlockCountsが空かどうかで判定できる（保存時に使う）。
    mBlockCounts.erase(ref);
    return true;
}

bool NavigationSystem::HasObstaclePolygons(const std::string& ownerID) const
{
    return mObstaclePolygons.contains(ownerID);
}


void NavigationSystem::CollectBlockedObstacleEdges(const std::string& ownerID,
    std::vector<DirectX::SimpleMath::Vector3>& outEdges) const
{
    outEdges.clear();
    const auto obstacle = mObstaclePolygons.find(ownerID);
    if (obstacle == mObstaclePolygons.end())
    {
        return;
    }

    //ポリゴン情報を取得する ref(ポリゴン参照値)
    for (dtPolyRef ref : obstacle->second)
    {
        const dtMeshTile* tile = nullptr;       //ポリゴンが所属するタイル
        const dtPoly* polygon = nullptr;        //ポリゴンそのものの情報

        //ポリゴン取得失敗　または遮断フラグが設定されていな場合
        if (dtStatusFailed(mNavMesh->getTileAndPolyByRef(ref, &tile, &polygon)) || !(polygon->flags & NavFlagBlocked))
        {
            continue;
        }

        //ポリゴンの頂点座標を取得する
        for (int i = 0; i < polygon->vertCount; ++i)
        {
            //各辺の情報を格納する
            outEdges.emplace_back(&tile->verts[polygon->verts[i] * 3]);
            outEdges.emplace_back(&tile->verts[polygon->verts[(i + 1) % polygon->vertCount] * 3]);
        }
    }
}
/**
 * @brief StaticMeshをRecastが受け取れる形式へ変換・統合する
 *
 * @param sources    　NavMesh生成に使うモデル一覧（床や壁をまとめてNavMeshへ使用できる)
 * @param outVertices 出力頂点 x, y, z, x, y, z, x, y, z ...の順
 * @param outIndices  出力インデックス
 * @return  有効な三角形データを生成できた場合true
 */
bool NavigationSystem::CollectGeometry(
    const std::vector<NavigationBuildSource>& sources,
    std::vector<float>& outVertices,
    std::vector<int>& outIndices)
{
    //出力を初期化
    outVertices.clear();
    outIndices.clear();

    for (const NavigationBuildSource& source : sources)
    {
        if (!source.mesh)continue;

        const std::vector<Vertex3D>& vertices = source.mesh->GetVertices();
        const std::vector<unsigned int>& indices = source.mesh->GetIndices();
        const std::vector<Subset>& subsets = source.mesh->GetSubsets();

        // すでに出力配列へ追加されている頂点数。
        // 複数のStaticMeshを1つのRecast入力へ統合する際の補正値。
        //outVerticesは1頂点につきx, y, zの3要素なので、3で割ると追加済み頂点数になる
        const size_t outputVertexOffset = outVertices.size() / 3;

        // StaticMeshの描画用頂点から位置情報だけを取り出し、
        // ワールド座標へ変換してRecast用配列に格納する
        for (const Vertex3D& vertex : vertices)
        {
            //モデル内のローカル座標の頂点を、ワールド座標に変換
            const DirectX::SimpleMath::Vector3 worldPosition =
                DirectX::SimpleMath::Vector3::Transform //行列変換
                (
                    vertex.position,
                    source.worldMatrix
                );

            outVertices.push_back(worldPosition.x);
            outVertices.push_back(worldPosition.y);
            outVertices.push_back(worldPosition.z);
        }

        // 各サブセットのローカルインデックスを、
        // StaticMesh全体の頂点を参照するグローバルインデックスへ変換する。
        // サブセットごとにvertexBaseが異なるため、Subset単位で処理する。
        // 例：
        // 床のローカルインデックス   : 0, 1, 2
        // 階段のローカルインデックス : 0, 1, 2
        //
        // 階段のvertexBaseが100の場合、変換後は次のようになる。
        // 床   : 0,   1,   2
        // 階段 : 100, 101, 102
        // にする
        for (const Subset& subset : subsets)
        {
            //subsetが使うインデックス範囲の終端を計算  subset.indexBase = 6 subset.indexNum = 3ならindeEnd = 9
            const size_t indexEnd = static_cast<size_t>(subset.indexBase) + subset.indexNum;

            //範囲外アクセス防止
            if (indexEnd > indices.size())
            {
                return false;
            }

            for (size_t i = subset.indexBase; i < indexEnd; ++i)
            {
                //出力先で使用する頂点番号を計算
                const size_t globalIndex = outputVertexOffset + subset.vertexBase + indices[i];
                const size_t intMax = static_cast<size_t>( (std::numeric_limits<int>::max)());
                //globalIndexがint型の最大値を超えているか？
                if (globalIndex > intMax)
                {
                    return false;
                }

                outIndices.push_back(static_cast<int>(globalIndex));
            }
        }
    }

    return !outVertices.empty() && !outIndices.empty() && outIndices.size() % 3 == 0 ;
}

bool NavigationSystem::Build(const std::vector<float>& vertices, const std::vector<int>& indices, const NavigationBuildSetting& settings,
    const std::vector<DirectX::SimpleMath::Vector3>& seedPositions, const std::vector<NavigationObstacleVolume>& obstacles)
{
    if (vertices.empty() ||
        indices.empty() ||
        vertices.size() % 3 != 0 ||
        indices.size() % 3 != 0)
    {
        std::cerr << "NavigationSystem: Invalid geometry."  << std::endl;
        return false;

    }

    if (settings.cellSize <= 0.0f ||
        settings.cellHeight <= 0.0f)
    {
        std::cerr
            << "NavigationSystem: Invalid cell size."
            << std::endl;

        return false;
    }

    // 保存も実行時の登録も障害物のUUID単位なので、使えない長さのIDや重複したIDがあると、どの範囲を外すのか決められない。
    std::unordered_set<std::string> obstacleIDs;
    for (const NavigationObstacleVolume& obstacle : obstacles)
    {
        if (!IsValidObstacleIDLength(obstacle.ownerID.size()) ||
            !obstacleIDs.insert(obstacle.ownerID).second)
        {
            std::cerr << "NavigationSystem: Invalid or duplicate obstacle ID." << std::endl;
            return false;
        }
    }

    const rcConfig config = CreateRecastConfig(settings, vertices);

    rcContext context{};    //Recastのログや処理時間計測に使う

    // 三角形をボクセル化し、壁から削り、基準点から届かない床を消して、距離場を作るところまで進める。
    const NavObjectPtr<rcCompactHeightfield, rcFreeCompactHeightfield> compactHeightfield = BuildCompactHeightfield(context, config, vertices, indices, seedPositions);
    if (!compactHeightfield)
    {
        return false;
    }

    // 障害物の下の床も種別を変えるだけで残す。印を付ける位置は「距離場の後、領域分けの前」でなければならない。
    // ・領域分けより前：Recastはareaが違う床を同じ領域にしないため、ここで印を付けると障害物の境目でポリゴンが分かれる。
    // ・距離場より後：距離場は隣とareaが違う床を境界として扱うため、先に印を付けると同じareaの隣が減り、距離場が変わる。
    // 壁からの削りと到達範囲の整理を済ませた後なので、障害物の範囲（敵の半径ぶん広げ済み）の周りが二重に削られることもない。
    ObstacleCoverage obstacleCoverage;
    if (!MarkObstacleAreas(*compactHeightfield, obstacles, obstacleCoverage))
    {
        std::cerr << "NavigationSystem: Too many distinct obstacle coverage areas for Recast." << std::endl;
        return false;
    }

    // 領域分けからDetail Meshまでを行い、Detourへ渡すポリゴンを作る。
    NavObjectPtr<rcPolyMesh, rcFreePolyMesh> polyMesh;
    NavObjectPtr<rcPolyMeshDetail, rcFreePolyMeshDetail> detailMesh;
    if (!BuildPolyMeshes(context, config, *compactHeightfield, polyMesh, detailMesh))
    {
        return false;
    }

    // Recastが障害物の境界で分割したポリゴンを、元の障害物ごとに記録してから通常の歩行面へ戻す。
    const std::vector<std::vector<int>> obstaclePolyIndices =
        TakeObstaclePolygonIndices(*polyMesh, obstacleCoverage, obstacles.size(), NavAreaGround, NavFlagWalk);

    NavObjectPtr<dtNavMesh, dtFreeNavMesh> newNavMesh;
    int navDataSize = 0;
    if (!CreateDetourNavMesh(*polyMesh, *detailMesh, settings, newNavMesh, navDataSize))
    {
        return false;
    }

    //Queryを作成する。確保と初期化のどちらで失敗したかが分かるよう、ログを分ける
    NavObjectPtr<dtNavMeshQuery, dtFreeNavMeshQuery> newNavMeshQuery;
    const QueryCreateResult queryResult = CreateNavMeshQuery(*newNavMesh, MaxQueryNodes, newNavMeshQuery);
    if (queryResult == QueryCreateResult::AllocationFailed)
    {
        std::cerr  << "Failed to allocate Detour navmesh query." << std::endl;

        return false;
    }
    if (queryResult == QueryCreateResult::InitializationFailed)
    {
        std::cerr << "Failed to initialize Detour navmesh query" << std::endl;

        return false;
    }

    ObstaclePolygons obstaclePolygons = ToObstaclePolygons(*newNavMesh, obstaclePolyIndices, obstacles);

    //すべて成功してからメンバーへ移す
    ReplaceNavMesh(newNavMesh.release(), newNavMeshQuery.release(), std::move(obstaclePolygons));

    std::cout
        << "Detour navmesh query initialization succeeded."
        << std::endl;

    std::cout
        << "Navigation system is ready: "
        << std::boolalpha
        << IsReady()
        << std::endl;
    std::cout << "Detour navmesh build succeeded."<< std::endl;

    std::cout << "Detour navmesh data size: "  << navDataSize  << " bytes" << std::endl;

    return true;

}

NavigationSystem::ObstaclePolygons NavigationSystem::ToObstaclePolygons(
    const dtNavMesh& navMesh,
    const std::vector<std::vector<int>>& obstaclePolyIndices,
    const std::vector<NavigationObstacleVolume>& obstacles)
{
    // DetourはRecastのポリゴン順を保つため、タイル内の添字をビルド済みメッシュの参照へ変換できる。
    // NavMeshは1タイルで焼くため、0番のタイルを基準にする。タイルを分けるようになったら、ここを見直す必要がある。

    //dtPolyRef Detourがポリゴンを識別するために使用する参照値 Salt(世代識別情報)  Tile(タイル番号) Polygon(ポリゴン番号)を持つ
    const dtPolyRef baseRef = navMesh.getPolyRefBase(navMesh.getTile(0)); //指定したタイルのSaltとTileの情報を持ち、ポリゴン番号部分が0になっている参照値を取得
    ObstaclePolygons obstaclePolygons;                                    //オブジェクトとポリゴン参照値を紐づけるmapを作成する

    //全てのオブジェクトを順番に調べる
    for (std::size_t i = 0; i < obstacles.size(); ++i)
    {
        //対応するポリゴンが存在するか確認
        if (obstaclePolyIndices[i].empty())
        {
            continue;
        }

        //オブジェクトのUUIDをキーとしてvectorを取得する
        std::vector<dtPolyRef>& refs = obstaclePolygons[obstacles[i].ownerID];

        //ポリゴン番号をdtPolyRefへ変換する
        for (int index : obstaclePolyIndices[i])
        {
            //baseRef が持つSalt・Tile情報に、ポリゴン番号を組み合わせるためOR演算
            refs.push_back(baseRef | static_cast<dtPolyRef>(index));
        }
    }
    return obstaclePolygons;
}

void NavigationSystem::ReplaceNavMesh(dtNavMesh* navMesh, dtNavMeshQuery* navMeshQuery, ObstaclePolygons obstaclePolygons)
{
    // Clearは世代番号と経路リビジョンを進めて、遮断の状態も消す。
    // 新しいデータをすべて用意し終えてから1回だけ呼ぶことで、途中で失敗した場合は今のNavMeshと遮断の状態がそのまま残る。
    Clear();
    mNavMesh = navMesh;
    mNavMeshQuery = navMeshQuery;
    mObstaclePolygons = std::move(obstaclePolygons);
}


/**
 * @brief DetourのNavMeshをDirectXでデバッグ描画できる配列へ変換する
 *
 * Detourが管理している全タイルを走査し、通常ポリゴンの輪郭線と
 * DetailMeshの三角形を取り出して、1つの頂点・インデックス配列へ統合する。
 * 経路探索用データ自体は変更せず、描画用データのコピーだけを生成する。
 *
 * @param outVertices 頂点座標をx, y, zの順で格納する配列
 * @param outLineIndices 2要素で1本のNavMesh輪郭線を表すインデックス配列
 * @param outTriangleIndices 3要素で1個の塗りつぶし三角形を表すインデックス配列
 * @return 有効な頂点、輪郭線、塗りつぶし三角形を生成できた場合true
 */
bool NavigationSystem::CollectNavMeshDebugGeometry
(
    std::vector<float>& outVertices,
    std::vector<unsigned int>& outLineIndices,
    std::vector<unsigned int>& outTriangleIndices
)const
{
    // 呼び出し側へ以前の結果を残さないよう、すべての出力を初期化する。
    outVertices.clear();
    outLineIndices.clear();
    outTriangleIndices.clear();



    // NavMeshがまだビルドされていない場合は取り出すデータがない。
    if (!mNavMesh)
    {
        return false;
    }

    // この関数ではNavMeshを変更しないためconstポインタとして参照する。
    const dtNavMesh* navMesh = mNavMesh;

    // Vector3をx, y, zの連続したfloat配列へ追加する補助処理。
    // 出力配列にしか依存しないため、三角形ごとに作り直さず関数の先頭で一度だけ用意する。
    auto appendVertex = [&](const DirectX::SimpleMath::Vector3& position)
        {
            outVertices.push_back(position.x);
            outVertices.push_back(position.y);
            outVertices.push_back(position.z);
        };

    // Detour NavMeshを構成するすべてのタイルを走査する。
    for (int tileIndex = 0; tileIndex < navMesh->getMaxTiles();++tileIndex)
    {
        const dtMeshTile* tile = navMesh->getTile(tileIndex);



        // 未使用タイルまたはデバッグ形状の生成に必要な配列がないタイルは除外する。
        if (!tile ||
            !tile->header ||
            !tile->verts ||
            !tile->polys ||
            !tile->detailMeshes ||
            !tile->detailTris)
        {
            continue;
        }

        // このタイルを追加する前に、既にoutVerticesへ格納されている頂点数。
        // タイル内のローカル頂点番号を、統合後の頂点番号へ変換するために使う。
        const unsigned int outputVertexOffset =  static_cast<unsigned int>( outVertices.size() / 3 );

        // タイルが持つ基礎頂点をx, y, zの連続配列として追加する。
        for (int vertexIndex = 0; vertexIndex < tile->header->vertCount; ++vertexIndex)
        {
            outVertices.push_back(tile->verts[vertexIndex * 3 + 0]);
            outVertices.push_back(tile->verts[vertexIndex * 3 + 1]);
            outVertices.push_back(tile->verts[vertexIndex * 3 + 2]);

        }

        // タイル内の全ポリゴンから輪郭線と塗りつぶし三角形を取得する。
        for (int polyIndex = 0; polyIndex < tile->header->polyCount; ++polyIndex)
        {
            const dtPoly& poly = tile->polys[polyIndex];


            // Off-Mesh Connectionは通常の歩行面ではなく、DetailMeshを持たないため除外する。
            // detailMeshes[polyIndex]へアクセスする前に必ず判定する。
            if (poly.getType() == DT_POLYTYPE_OFFMESH_CONNECTION)
            {
                continue;
            }

            // Detourが持つ細かな地表形状をDirectXのTRIANGLELIST用データへ変換する。
            {
                // 現在のNavMeshポリゴンに対応するDetailMeshの範囲情報を取得する。
                const dtPolyDetail& detail = tile->detailMeshes[polyIndex];

                // DetailMesh内のローカル頂点番号から、実際のワールド座標を取得する。
                // DetailMeshでは元ポリゴンの頂点と追加頂点の2種類が使われる。
                // tile・poly・detailに依存するため、ポリゴンごとに用意し、三角形ごとには作り直さない。
                auto getDetailVertex = [&](unsigned char detailVertexIndex)
                    {
                        DirectX::SimpleMath::Vector3 position;


                        // poly.vertCount未満なら、元のNavMeshポリゴンが持つ頂点を参照する。
                        if (detailVertexIndex < poly.vertCount)
                        {
                            // poly.vertsはポリゴン内番号からタイル全体の頂点番号へ変換する。
                            const unsigned short tileVertexIndex = poly.verts[detailVertexIndex];

                            position.x = tile->verts[tileVertexIndex * 3 + 0];
                            position.y = tile->verts[tileVertexIndex * 3 + 1];
                            position.z = tile->verts[tileVertexIndex * 3 + 2];
                        }
                        // poly.vertCount以上なら、DetailMesh専用の追加頂点を参照する。
                        else
                        {
                            // ローカル番号から元ポリゴン頂点数を引き、
                            // detail.vertBaseを足してdetailVerts全体での頂点番号へ変換する。
                            const int additionalVertexIndex =
                                detail.vertBase +
                                detailVertexIndex -
                                poly.vertCount;

                            position.x = tile->detailVerts[additionalVertexIndex * 3 + 0];

                            position.y = tile->detailVerts[additionalVertexIndex * 3 + 1];

                            position.z = tile->detailVerts[additionalVertexIndex * 3 + 2];
                        }

                        return position;
                    };

                // DetailMeshを構成する三角形を1個ずつ処理する。
                for (int triangleIndex = 0; triangleIndex < detail.triCount; ++triangleIndex)
                {
                    // detailTrisは4要素で1三角形を表す。
                    // [頂点0, 頂点1, 頂点2, 辺フラグ]のため、描画には最初の3要素を使う。
                    const unsigned char* triangle = &tile->detailTris[(detail.triBase + triangleIndex) * 4];

                    // DetailMesh内で三角形を構成する3つのローカル頂点番号。
                    const unsigned char i0 = triangle[0];
                    const unsigned char i1 = triangle[1];
                    const unsigned char i2 = triangle[2];

                    // 三角形を構成する3頂点の座標を解決する。
                    const DirectX::SimpleMath::Vector3 p0 = getDetailVertex(i0);
                    const DirectX::SimpleMath::Vector3 p1 = getDetailVertex(i1);
                    const DirectX::SimpleMath::Vector3 p2 = getDetailVertex(i2);

                    // 追加前の頂点数が、今回追加する三角形の先頭頂点番号になる。
                    const unsigned int triangleVertexBase = static_cast<unsigned int>(outVertices.size() / 3);

                    // デバッグ描画を単純にするため頂点共有を行わず、1三角形につき3頂点を追加する。
                    appendVertex(p0);
                    appendVertex(p1);
                    appendVertex(p2);

                    // DirectXのTRIANGLELISTが参照する3つの頂点番号を追加する。
                    outTriangleIndices.push_back(triangleVertexBase + 0);
                    outTriangleIndices.push_back(triangleVertexBase + 1);
                    outTriangleIndices.push_back(triangleVertexBase + 2);


                }

            }


          

            // NavMeshポリゴンの各頂点と次の頂点を結び、外周線を作る。
            for (int edge = 0; edge < poly.vertCount; ++edge)
            {
                // 最後の頂点では0番へ戻し、ポリゴンの輪郭を閉じる。
                const int nextEdge = (edge + 1) % poly.vertCount;

                // タイル内の頂点番号へオフセットを加え、統合配列全体の頂点番号にする。
                const unsigned int index0 = outputVertexOffset + poly.verts[edge];

                const unsigned int index1 = outputVertexOffset + poly.verts[nextEdge];

                outLineIndices.push_back(index0);
                outLineIndices.push_back(index1);

            }
        }
    }


    // 3インデックスで1三角形なので、生成結果を3で割ってログへ表示する。
    std::cout << "NavMesh triangle count: " << outTriangleIndices.size() / 3 << std::endl;

    // 各配列が空でなく、描画プリミティブの要素数として整合していることを確認する。
    return
        !outVertices.empty() &&
        !outLineIndices.empty() &&
        !outTriangleIndices.empty() &&
        outVertices.size() % 3 == 0 &&
        outLineIndices.size() % 2 == 0 &&
        outTriangleIndices.size() % 3 == 0;
}

/**
 * @brief 指定座標を中心に、検索範囲内で最も近い通行可能なNavMesh地点とポリゴンを探す
 * @param position 検索の基準となるワールド座標
 * @param outNearestPosition 見つかったNavMesh上の最寄り座標
 * @param outPolyRef 見つかったポリゴンの参照ID
 * @return 地点を取得できた場合true
 */
bool NavigationSystem::FindNearestPoint(
    const DirectX::SimpleMath::Vector3& position,
    DirectX::SimpleMath::Vector3& outNearestPosition,
    dtPolyRef& outPolyRef) const
{
    return FindNearestPointInBounds(position, outNearestPosition, outPolyRef, mSearchExtents);
}

/**
 * @brief 指定した検索範囲内で最寄りの通行可能なNavMesh地点を探す
 * @param position 検索の基準となるワールド座標
 * @param outNearestPosition 見つかったNavMesh上の最寄り座標
 * @param outPolyRef 見つかったポリゴンの参照ID
 * @param searchBounds X・Y・Z各方向の検索範囲
 * @return 地点を取得できた場合true
 */
bool NavigationSystem::FindNearestPointInBounds(
    const DirectX::SimpleMath::Vector3& position,
    DirectX::SimpleMath::Vector3& outNearestPosition,
    dtPolyRef& outPolyRef,
    const DirectX::SimpleMath::Vector3& searchBounds) const
{
    outNearestPosition =  DirectX::SimpleMath::Vector3::Zero;

    outPolyRef = 0;

    if (!mNavMesh || !mNavMeshQuery)
    {
        return false;
    }

    // 検索対象に含めるポリゴンを設定する
    const dtQueryFilter filter = CreateWalkableFilter();

    // 入力位置の周囲だけを検索し、別フロアや遠方のポリゴンへ誤って吸着するのを防ぐ。
    const std::array<float, 3> searchBoundsArray = ToDetourPosition(searchBounds);

    //Vector3を3要素のfloat配列のDetour形式へ変換する
    const std::array<float, 3> inputPosition = ToDetourPosition(position);

    float nearestPosition[3]{}; //最寄り座標を受け取る配列を用意

    //最寄りポリゴンを検索する
    const dtStatus status = mNavMeshQuery->findNearestPoly
    (
            inputPosition.data(),
            searchBoundsArray.data(),
            &filter,
            &outPolyRef,
            nearestPosition
    );

    //Detourの処理自体が失敗したまたは、有効なポリゴンが見つからなかったら処理を返す
    if (dtStatusFailed(status) || outPolyRef == 0)
    {
        return false;
    }

    //Detourの座標をVector3へ変換する
    outNearestPosition = DirectX::SimpleMath::Vector3(
            nearestPosition[0],
            nearestPosition[1],
            nearestPosition[2]);

    return true;
}

bool NavigationSystem::GetNavMeshBounds(DirectX::SimpleMath::Vector3& outMin, DirectX::SimpleMath::Vector3& outMax) const
{
    outMin = DirectX::SimpleMath::Vector3::Zero;
    outMax = DirectX::SimpleMath::Vector3::Zero;

    if (!mNavMesh)
    {
        return false;
    }

    const dtNavMesh* navMesh = mNavMesh;
    bool hasTile = false;

    for (int tileIndex = 0; tileIndex < navMesh->getMaxTiles(); ++tileIndex)
    {
        const dtMeshTile* tile = navMesh->getTile(tileIndex);

        // 未使用のタイルや、ポリゴンを持たないタイルの範囲を含めると、歩けない場所までグリッドが広がるため除外する。
        if (!tile || !tile->header || tile->header->polyCount <= 0)
        {
            continue;
        }

        const DirectX::SimpleMath::Vector3 tileMin(tile->header->bmin[0], tile->header->bmin[1], tile->header->bmin[2]);
        const DirectX::SimpleMath::Vector3 tileMax(tile->header->bmax[0], tile->header->bmax[1], tile->header->bmax[2]);

        if (!hasTile)
        {
            outMin = tileMin;
            outMax = tileMax;
            hasTile = true;
            continue;
        }

        outMin = DirectX::SimpleMath::Vector3::Min(outMin, tileMin);
        outMax = DirectX::SimpleMath::Vector3::Max(outMax, tileMax);
    }

    return hasTile;
}

float NavigationSystem::GetBakedAgentRadius() const
{
    if (!mNavMesh)
    {
        return 0.0f;
    }

    const dtNavMesh* navMesh = mNavMesh;
    for (int tileIndex = 0; tileIndex < navMesh->getMaxTiles(); ++tileIndex)
    {
        const dtMeshTile* tile = navMesh->getTile(tileIndex);
        // 全タイルは同じ設定で焼かれるため、データを持つ最初のタイルの値を代表として返す。
        // 未使用のタイルはheaderがnullptrなので飛ばす。
        if (tile && tile->header)
        {
            return tile->header->walkableRadius;
        }
    }
    return 0.0f;
}

bool NavigationSystem::FindNearestPointWithinExtents(
    const DirectX::SimpleMath::Vector3& position,
    const DirectX::SimpleMath::Vector3& halfExtents,
    DirectX::SimpleMath::Vector3& outNearestPosition) const
{
    // 呼び出し側にDetourのポリゴンIDを見せないよう、IDは内部で受け取って捨てる。
    dtPolyRef polyRef = 0;
    return FindNearestPointInBounds(position, outNearestPosition, polyRef, halfExtents);
}

bool NavigationSystem::IsStraightWalkable(const DirectX::SimpleMath::Vector3& from, const DirectX::SimpleMath::Vector3& to) const
{
    if (!mNavMesh || !mNavMeshQuery)
    {
        return false;
    }

    // Detourの直進判定は開始ポリゴンを起点にたどるため、開始座標が属するポリゴンを先に求める。
    DirectX::SimpleMath::Vector3 startPosition;
    dtPolyRef startRef = 0;
    if (!FindNearestPointInBounds(from, startPosition, startRef, mSearchExtents))
    {
        return false;
    }

    const dtQueryFilter filter = CreateWalkableFilter();
    const std::array<float, 3> start = ToDetourPosition(startPosition);
    const std::array<float, 3> end = ToDetourPosition(to);

    float hitParameter = 0.0f;
    float hitNormal[3]{};
    std::array<dtPolyRef, MaxStraightWalkPolygons> visitedPolygons{};
    int visitedCount = 0;

    const dtStatus status = mNavMeshQuery->raycast(
        startRef,
        start.data(),
        end.data(),
        &filter,
        &hitParameter,
        hitNormal,
        visitedPolygons.data(),
        &visitedCount,
        MaxStraightWalkPolygons);

    // 通過したポリゴンを記録しきれなかった場合は、最後に到達したポリゴンが分からず面の確認ができないため直進できない扱いにする。
    if (dtStatusFailed(status) || dtStatusDetail(status, DT_BUFFER_TOO_SMALL) || visitedCount <= 0)
    {
        return false;
    }

    // Detourは縁にぶつからず目的座標まで届いた場合だけ、衝突位置の割合にFLT_MAXを返す。
    // Windowsのmaxマクロに置き換えられないよう、関数名を括弧で囲む。
    if (hitParameter < (std::numeric_limits<float>::max)())
    {
        return false;
    }

    // Detourの直進判定は水平面上で行われるため、目的座標の真下や真上にある別の面へ届いたことになる場合がある。
    // 最後に通過したポリゴン上で目的座標に最も近い点の高さを比べ、同じ面へ届いたかを確かめる。
    const dtPolyRef lastRef = visitedPolygons[visitedCount - 1];
    float closestOnLast[3]{};
    if (dtStatusFailed(mNavMeshQuery->closestPointOnPoly(lastRef, end.data(), closestOnLast, nullptr)))
    {
        return false;
    }

    const dtMeshTile* lastTile = nullptr;
    const dtPoly* lastPoly = nullptr;
    if (dtStatusFailed(mNavMesh->getTileAndPolyByRef(lastRef, &lastTile, &lastPoly)) || !lastTile->header)
    {
        return false;
    }

    // 上下に重なる2つの面は、下の面を歩けるようエージェントの高さ以上離れている。
    // その半分を超える高低差があれば、目的座標とは別の面へ届いたと判断する。
    const float maxHeightGap = lastTile->header->walkableHeight * 0.5f;
    return std::fabs(closestOnLast[1] - to.y) <= maxHeightGap;
}

bool NavigationSystem::IsWalkableWithin(const DirectX::SimpleMath::Vector3& from, const DirectX::SimpleMath::Vector3& to, float maxPathLength) const
{
    if (!mNavMesh || !mNavMeshQuery || maxPathLength <= 0.0f)
    {
        return false;
    }

    DirectX::SimpleMath::Vector3 startPosition;
    DirectX::SimpleMath::Vector3 endPosition;
    dtPolyRef startRef = 0;
    dtPolyRef endRef = 0;
    if (!FindNearestPointInBounds(from, startPosition, startRef, mSearchExtents) ||
        !FindNearestPointInBounds(to, endPosition, endRef, mSearchExtents))
    {
        return false;
    }

    const dtQueryFilter filter = CreateWalkableFilter();
    const std::array<float, 3> start = ToDetourPosition(startPosition);
    const std::array<float, 3> end = ToDetourPosition(endPosition);

    // findPathは目的のポリゴンへ届かないと、つながっている範囲をすべて調べてから諦めるため、壁の向こう側の判定が重くなる。
    // 長さmaxPathLength以内の経路は開始座標から半径maxPathLengthの円を出ないので、
    // 先に円の内側だけをたどり、目的のポリゴンが見つからなければ経路探索をせずに打ち切る。
    std::array<dtPolyRef, MaxNearbyPolygons> nearbyPolygons{};
    int nearbyCount = 0;
    const dtStatus aroundStatus = mNavMeshQuery->findPolysAroundCircle(
        startRef,
        start.data(),
        maxPathLength,
        &filter,
        nearbyPolygons.data(),
        nullptr,
        nullptr,
        &nearbyCount,
        MaxNearbyPolygons);
    if (dtStatusFailed(aroundStatus))
    {
        return false;
    }

    bool isEndNearby = false;
    for (int index = 0; index < nearbyCount && !isEndNearby; ++index)
    {
        isEndNearby = nearbyPolygons[index] == endRef;
    }

    // 記録しきれずに打ち切られた場合は、円の内側にあっても見落としている可能性があるため、経路探索で確かめる。
    if (!isEndNearby && !dtStatusDetail(aroundStatus, DT_BUFFER_TOO_SMALL))
    {
        return false;
    }

    std::array<dtPolyRef, MaxShortPathPolygons> polygonPath{};
    int polygonCount = 0;
    const dtStatus pathStatus = mNavMeshQuery->findPath(
        startRef,
        endRef,
        start.data(),
        end.data(),
        &filter,
        polygonPath.data(),
        &polygonCount,
        MaxShortPathPolygons);

    // 目的のポリゴンの手前で止まった途中までの経路は、目的座標へ移動できることを表さない。
    if (dtStatusFailed(pathStatus) || polygonCount <= 0 || polygonPath[polygonCount - 1] != endRef)
    {
        return false;
    }

    // ポリゴンの並びだけでは実際に歩く長さが分からないため、角を結ぶ通過点の列に直して長さを測る。
    std::array<float, MaxShortPathPolygons * 3> straightPath{};
    int straightCount = 0;
    const dtStatus straightStatus = mNavMeshQuery->findStraightPath(
        start.data(),
        end.data(),
        polygonPath.data(),
        polygonCount,
        straightPath.data(),
        nullptr,
        nullptr,
        &straightCount,
        MaxShortPathPolygons);
    // 通過点を記録しきれなかった場合は途中までの長さしか測れず短く見積もってしまうため、許容距離を超える経路とみなす。
    if (dtStatusFailed(straightStatus) || dtStatusDetail(straightStatus, DT_BUFFER_TOO_SMALL) || straightCount <= 0)
    {
        return false;
    }

    float pathLength = 0.0f;
    for (int index = 1; index < straightCount; ++index)
    {
        const DirectX::SimpleMath::Vector3 previous(straightPath[(index - 1) * 3 + 0], straightPath[(index - 1) * 3 + 1], straightPath[(index - 1) * 3 + 2]);
        const DirectX::SimpleMath::Vector3 current(straightPath[index * 3 + 0], straightPath[index * 3 + 1], straightPath[index * 3 + 2]);
        pathLength += DirectX::SimpleMath::Vector3::Distance(previous, current);
    }

    return pathLength <= maxPathLength;
}

/**
 * @brief 指定位置を中心として、到達可能なNavMesh上のランダム地点を取得する
 *
 * @param centerPosition 検索中心となるワールド座標
 * @param radius 検索半径
 * @param outRandomPosition 見つかったNavMesh上の座標
 * @return 地点を取得できた場合true
 */
bool NavigationSystem::FindRandomPointAround(
	const DirectX::SimpleMath::Vector3& centerPosition,
	float radius,
	DirectX::SimpleMath::Vector3& outRandomPosition) const
{
	outRandomPosition = DirectX::SimpleMath::Vector3::Zero;

	if (!mNavMesh || !mNavMeshQuery || radius <= 0.0f)
	{
		return false;
	}

	DirectX::SimpleMath::Vector3 nearestCenter; //NavMesh上へ補正された中心座標
	dtPolyRef startPolyRef = 0;                 //その座標が所属するNavMeshポリゴンのID

    //指定座標に最も近いNavMesh上の位置を探す
	if (!FindNearestPoint(centerPosition, nearestCenter, startPolyRef))
	{
		return false;
	}

	const dtQueryFilter filter = CreateWalkableFilter();

    //Detour用のfloat[3]座標形式へ変換する
	const std::array<float, 3> center = ToDetourPosition(nearestCenter);

    //検索結果を受け取る変数
	dtPolyRef randomPolyRef = 0;    //見つかった地点が所属するNavMeshポリゴンのID格納
	float randomPosition[3]{};      //見つかった座標が入る

    //findRandomPointAroundCircle:単純な円内の座標ではなく、開始ポリゴンから到達可能なNavMesh領域をたどって地点を選ぶ
	const dtStatus status = mNavMeshQuery->findRandomPointAroundCircle(
		startPolyRef,
		center.data(),
		radius,
		&filter,
		// Detourは地点の選択に0以上1未満の乱数を返す関数を要求するため、共有の乱数をそのまま渡す。
		RandomUtility::Float01,
		&randomPolyRef,
		randomPosition);

	if (dtStatusFailed(status) || randomPolyRef == 0)
	{
		return false;
	}

	outRandomPosition = DirectX::SimpleMath::Vector3(
		randomPosition[0],
		randomPosition[1],
		randomPosition[2]);

	return true;
}

/**
 * @brief 開始ポリゴンから目的ポリゴンまでのポリゴン経路を取得
 * @param startPosition 元の開始座標
 * @param endPosition 元の目的座標
 * @param outPolygonPath 通過するNavMeshポリゴンIDの配列
 * @param outNearestStart NavMesh上へ補正した開始座標
 * @param outNearestEnd NavMesh上へ補正した目的座標
 * @param policy 目的地へそのまま到達できない場合の扱い
 * @return 経路の両端となるポリゴンを取得できた場合true
 */
bool NavigationSystem::FindPolygonPath(const DirectX::SimpleMath::Vector3& startPosition, const DirectX::SimpleMath::Vector3& endPosition, std::vector<dtPolyRef>& outPolygonPath, DirectX::SimpleMath::Vector3& outNearestStart, DirectX::SimpleMath::Vector3& outNearestEnd, PathGoalPolicy policy) const
{
    outPolygonPath.clear();

    outNearestStart = DirectX::SimpleMath::Vector3::Zero;
    outNearestEnd = DirectX::SimpleMath::Vector3::Zero;

    if (!mNavMesh || !mNavMeshQuery)
    {
        return false;
    }

    //開始地点をNavMesh上へ補正する
    dtPolyRef startPolyRef = 0; // dtPolyRef : dtNavMesh内の特定のポリゴンを識別するための参照値

    if (!FindNearestPoint(startPosition,outNearestStart,startPolyRef))
    {
        std::cerr << "Start polygon was not found."<< std::endl;

        return false;
    }

    // 目的地がNavMeshの端から少し外れても、敵が近くの通行可能地点まで進めるよう通常範囲で先に探す。
    dtPolyRef endPolyRef = 0;

    if (!FindNearestPoint(endPosition, outNearestEnd, endPolyRef))
    {
        // プレイヤーや音源がNavMesh外に出た場合、目的地だけ検索幅を広げて最寄りの床へ誘導する。
        // ClosestReachableでは目的地の周囲に床が無くても諦めず、聞こえる距離の範囲で最寄りの床を探す。
        const bool isEndPolygonFound =
            FindNearestPointInBounds(endPosition, outNearestEnd, endPolyRef, mFallbackSearchExtents) ||
            (policy == PathGoalPolicy::ClosestReachable &&
                FindNearestPointInBounds(endPosition, outNearestEnd, endPolyRef, mReachableSearchExtents));
        if (!isEndPolygonFound)
        {
            std::cerr << "End polygon was not found." << std::endl;

            return false;
        }
    }

  

    const dtQueryFilter filter = CreateWalkableFilter();

    //Detour形式の座標へ変換する
    const std::array<float, 3> nearestStart = ToDetourPosition(outNearestStart);
    const std::array<float, 3> nearestEnd = ToDetourPosition(outNearestEnd);

    //経路を受け取る固定配列を用意

    constexpr int MaxPathPolygons = 256;      //経路へ格納出来る最大数
    dtPolyRef polygonPath[MaxPathPolygons]{}; //通過するポリゴンID
    int polygonPathCount = 0;                   //実際に取得できたポリゴン数

    //startPolyRefからendPolyRefまでNavFlagWalkフラグを持つポリゴンだけを通り最大256ポリゴンまで検索する
    const dtStatus status = mNavMeshQuery->findPath
    (
            startPolyRef,
            endPolyRef,
            nearestStart.data(),
            nearestEnd.data(),
            &filter,
            polygonPath,
            &polygonPathCount,
            MaxPathPolygons
    );

    //結果を確認する
    if (dtStatusFailed(status) ||polygonPathCount <= 0)
    {
        std::cerr << "Polygon path was not found." << std::endl;

        return false;
    }

    //findPathで得られたポリゴン経路が、本当に目的地のポリゴンまで到達しているか確認
    if (polygonPath[polygonPathCount - 1] != endPolyRef)
    {
        if (policy != PathGoalPolicy::ClosestReachable)
        {
            std::cerr << "Only a partial polygon path was found."<< std::endl;

            return false;
        }

        // 家具の上面など通路とつながっていないポリゴンが選ばれた場合、Detourは到達できた範囲で最も近い所までの経路を返す。
        // 終点が経路の外に残るとfindStraightPathが正しい座標列を作れないため、最後のポリゴン上へ移す。
        float reachableEnd[3]{};
        if (dtStatusFailed(mNavMeshQuery->closestPointOnPoly(polygonPath[polygonPathCount - 1], nearestEnd.data(), reachableEnd, nullptr)))
        {
            std::cerr << "Closest reachable point was not found." << std::endl;

            return false;
        }
        outNearestEnd = DirectX::SimpleMath::Vector3(reachableEnd[0], reachableEnd[1], reachableEnd[2]);
    }

    //polygonPath配列の先頭からpolygonPathCount個の要素をoutPolygonPathへコピーする
    outPolygonPath.assign(polygonPath,polygonPath + polygonPathCount);  

    return true;
}

/**
 * @brief 開始座標から目的座標までのポリゴン経路を取得し、それをキャラクターが実際に通る座標列へ変換する
 *
 * @param startPosition 経路探索の開始座標
 * @param endPosition   経路探索の目的座標
 * @param outPath       取得した移動用の座標列を返す配列
 * @return 
 */
bool NavigationSystem::FindPath(const DirectX::SimpleMath::Vector3& startPosition, const DirectX::SimpleMath::Vector3& endPosition, std::vector<DirectX::SimpleMath::Vector3>& outPath) const
{
    return FindPathWithPolicy(startPosition, endPosition, PathGoalPolicy::Exact, outPath);
}

bool NavigationSystem::FindPathToClosestReachablePoint(const DirectX::SimpleMath::Vector3& startPosition, const DirectX::SimpleMath::Vector3& endPosition, std::vector<DirectX::SimpleMath::Vector3>& outPath) const
{
    return FindPathWithPolicy(startPosition, endPosition, PathGoalPolicy::ClosestReachable, outPath);
}

bool NavigationSystem::FindPathWithPolicy(const DirectX::SimpleMath::Vector3& startPosition, const DirectX::SimpleMath::Vector3& endPosition, PathGoalPolicy policy, std::vector<DirectX::SimpleMath::Vector3>& outPath) const
{
    outPath.clear();
    if (!mNavMesh || !mNavMeshQuery)
    {
        return false;
    }

    std::vector<dtPolyRef> polygonPath; //dtPolyRef : dtNavMesh内の特定のポリゴンを識別するための参照値

    DirectX::SimpleMath::Vector3 nearestStart;
    DirectX::SimpleMath::Vector3 nearestEnd;

    if (!FindPolygonPath(
        startPosition,
        endPosition,
        polygonPath,
        nearestStart,
        nearestEnd,
        policy))
    {
        return false;
    }

    //Detour形式の座標へ変換する
    const std::array<float, 3> start = ToDetourPosition(nearestStart);
    const std::array<float, 3> end = ToDetourPosition(nearestEnd);

    constexpr int MaxStraightPathPoints = 256;

    float straightPath[MaxStraightPathPoints * 3]{};             //通過地点の座標

    unsigned char straightPathFlags[MaxStraightPathPoints]{};    //開始地点、終了地点、Off-Mesh接続などの種類

    dtPolyRef straightPathRefs[MaxStraightPathPoints]{};         //各通過地点が所属するポリゴン     

    int straightPathCount = 0;                                      //実際に取得できた通過地点数

    const dtStatus status = mNavMeshQuery->findStraightPath         //ポリゴンの通過経路を、キャラクターが実際に移動するための座標列へ変換する関数
    (
        start.data(),
        end.data(),
        polygonPath.data(),
        static_cast<int>(polygonPath.size()),
        straightPath,
        straightPathFlags,
        straightPathRefs,
        &straightPathCount,
        MaxStraightPathPoints,
        0
    );


    //結果を確認
    if (dtStatusFailed(status) || straightPathCount <= 0)
    {
        std::cerr << "Straight path was not found." << std::endl;

        return false;
    }

    outPath.reserve(straightPathCount); //出力Vectorの容量を確保する

    for (int i = 0; i < straightPathCount;++i)
    {
        //floatからVector3に変換
        outPath.emplace_back(straightPath[i * 3 + 0],straightPath[i * 3 + 1],straightPath[i * 3 + 2]);
    }

    return true;

}

/**
 * @brief 現在のDetour NavMeshをバイナリファイルへ保存する
 *
 * mNavMeshが保持している初期化パラメーターと、
 * 有効なすべてのNavMeshタイルを指定されたファイルへ書き込む。
 *
 * @param filePath NavMeshデータの保存先ファイルパス
 * @return 保存に成功した場合true、失敗した場合false
 */
bool NavigationSystem::SaveNavMesh(const std::string& filePath) const
{
    //入力を検証する
    if (!mNavMesh || filePath.empty())
    {
        return false;
    }

    const std::filesystem::path navMeshPath(filePath);                  //ファイルパスとして扱いやすいstd::filesystem::pathへ変換
    const std::filesystem::path parentPath = navMeshPath.parent_path(); //保存先から、ファイル名を除いたフォルダ部分だけを取得  assets/NavMesh/Stage.navmesh -> assets/NavMesh


    if (!parentPath.empty())
    {
        std::error_code errorCode;  

        std::filesystem::create_directories(parentPath,errorCode);      //指定した複数階層のディレクトリ（フォルダ）を一度に作成する

        if (errorCode)
        {
            return false;
        }
    }

    //バイナリファイルを開く
    //std::ofstreamはC++でファイルに書き込をする
    std::ofstream file(navMeshPath, std::ios::binary | std::ios::trunc);    //NavMeshPathで指定されたファイルを、バイナリ書き込み用として開く処理
    //NavMeshPath        保存先のファイルパス
    //std::ios::binary   ファイルをバイナリモードで開きます。
    //std::ios::trunc    すでに同名のファイルが存在する場合、中身をすべて削除して最初から書き直す指定

    if (!file)
    {
        return false;
    }

    //有効なタイルを数える
    const dtNavMesh* navMesh = mNavMesh;

    //NavMesh全体の基本情報をヘッダー構造体にまとめて、ファイルの先頭へ保存
    NavMeshFileHeader header{};
    header.magic = NavMeshFileMagic;        
    header.version = NavMeshFileVersion;      
    header.params = *navMesh->getParams();      

    //NavMeshTileHeaderは各タイル1個分の情報を保存する
    //NavMeshの中にある有効なタイルの個数を数える
    for (int i = 0; i < navMesh->getMaxTiles(); ++i)
    {
        // 書き込む側のループと同じ条件で数えないと、ヘッダーのタイル数と実際に書いた数がずれる。
        if (IsSavableTile(navMesh->getTile(i)))
        {
            ++header.tileCount; //有効なタイルが見つかるたびに、タイル数を1増やす
        }
    }

    //完成したheader構造体を、ファイルへバイナリ形式で書き込む
    file.write
    (
        reinterpret_cast<const char*>(&header),     //アドレスをconst char*に変換
        sizeof(header)                              //バイト数を指定
    );

    //dtNavMeshが持っている有効なタイルを1つずつバイナリファイルへ保存
    for (int i = 0; i < navMesh->getMaxTiles(); ++i)
    {
        const dtMeshTile* tile = navMesh->getTile(i);

        if (!IsSavableTile(tile))
        {
            continue;
        }

        NavMeshTileHeader tileHeader{};
        tileHeader.tileRef = navMesh->getTileRef(tile); //タイル識別子を保存する
        tileHeader.dataSize = tile->dataSize;           //タイルデータのサイズを保存する

        file.write(reinterpret_cast<const char*>(&tileHeader),sizeof(tileHeader));  //タイル情報を保存

        //各ポリゴンが何個の障害物によって遮断されているかを管理
        if (mBlockCounts.empty())
        {
            file.write(reinterpret_cast<const char*>(tile->data), tile->dataSize); // タイル本体を保存
            continue;
        }

        // タイルには実行時フラグも含まれる。保存用コピーからだけ遮断を外し、次のシーン開始時に障害物の状態から登録し直す。
        std::vector<unsigned char> data(tile->data, tile->data + tile->dataSize);

        //タイル内のすべてのポリゴンを調べる
        for (int polygonIndex = 0; polygonIndex < tile->header->polyCount; ++polygonIndex)
        {
            const dtPoly& polygon = tile->polys[polygonIndex];

            //現在のポリゴンに遮断フラグが設定されているかを、ビットAND演算で確認
            if (polygon.flags & NavFlagBlocked)
            {
                //フラグが格納されているメモリ位置を求める。 タイルデータの先頭から、現在のポリゴンのflagsが何バイト目に存在しているのかを求める
                const std::ptrdiff_t flagOffset = reinterpret_cast<const unsigned char*>(&polygon.flags) - tile->data;
                const unsigned short flags = polygon.flags & ~NavFlagBlocked;   //遮断フラグを取り除いた値を作成する
                std::memcpy(data.data() + flagOffset, &flags, sizeof(flags));
            }
        }
        //すべてのポリゴンについて遮断フラグを取り除いた後、コピーしたタイルデータをファイルに書き込む
        //NavMeshファイルに保存するのは、基本となる歩行面の情報のため遮断フラグは保存しない
        file.write(reinterpret_cast<const char*>(data.data()), tile->dataSize);
    }

    //オブジェクトの総数を取得
    const uint32_t obstacleCount = static_cast<std::uint32_t>(mObstaclePolygons.size());
    file.write(reinterpret_cast<const char*>(&obstacleCount), sizeof(obstacleCount));
    for (const auto& [id, refs] : mObstaclePolygons)
    {
        const uint32_t idLength = static_cast<std::uint32_t>(id.size());
        const uint32_t refCount = static_cast<std::uint32_t>(refs.size());
        file.write(reinterpret_cast<const char*>(&idLength), sizeof(idLength));                 //UUIDの長さを保存する
        file.write(id.data(), idLength);                                                        //UUID本体を保存する
        file.write(reinterpret_cast<const char*>(&refCount), sizeof(refCount));                 //現在のオブジェクトが担当するポリゴン数を保存                  
        file.write(reinterpret_cast<const char*>(refs.data()), refCount * sizeof(dtPolyRef));   //ポリゴン参照値をすべて保存する
    }

    return file.good(); //書き込み結果を返す
}


/**
 * @brief 保存済みタイルと障害物の対応を読み込み、すべて検証できた場合に現在のメッシュと差し替える
 * @param filePath NavMeshの保存先
 * @return 読み込めた場合はtrue。旧形式では障害物の対応を空として読み込む
 */
bool NavigationSystem::LoadNavMesh(const std::string& filePath)
{
    std::ifstream file(filePath, std::ios::binary); // std::ifstream　ファイルから読み込み

    if (!file)
    {
        return false;
    }

    NavMeshFileHeader header{}; //読み込んだファイルヘッダーを入れる変数

    file.read(reinterpret_cast<char*>(&header),sizeof(header));

    //ヘッダーを検証する
    if (!file ||
        header.magic != NavMeshFileMagic ||
        (header.version != LegacyNavMeshFileVersion && header.version != NavMeshFileVersion) ||
        header.tileCount <= 0)
    {
        return false;
    }

    NavObjectPtr<dtNavMesh, dtFreeNavMesh> newNavMesh(dtAllocNavMesh());

    if (!newNavMesh)
    {
        return false;
    }

    //読み込んだNavMeshの設定を使って、新しいNavMeshを初期化
    const dtStatus initStatus = newNavMesh->init(&header.params);

    //初期化が失敗したか検証
    if (dtStatusFailed(initStatus))
    {
        return false;
    }

    //タイルを読み込む
    std::size_t polygonCount = 0;
    for (int tileIndex = 0; tileIndex < header.tileCount; ++tileIndex)
    {
        NavMeshTileHeader tileHeader{};

        file.read(reinterpret_cast<char*>(&tileHeader), sizeof(tileHeader));    //タイル情報を読む。タイル本体を読む準備

        if (!file ||
            tileHeader.tileRef == 0 ||
            tileHeader.dataSize <= 0)
        {
            return false;
        }

        //dtAlloc:detourのメモリ確保関数
        //タイル本体のバイナリデータを読み込むために、必要なサイズのメモリを確保　タイルごとにデータ違うため
        //NavMeshへ登録できるまでは自分で解放する。途中で失敗して戻っても解放漏れが起きないよう、確保してすぐに包む。
        NavDataPtr tileData(static_cast<unsigned char*>(dtAlloc(tileHeader.dataSize, DT_ALLOC_PERM)));

        if (!tileData)
        {
            return false;
        }

        file.read(reinterpret_cast<char*>(tileData.get()), tileHeader.dataSize);  //tileDataに tileHeader.dataSize分だけ読み込む

        // ファイルが途中で切れていると、確保したメモリの残りが不定のままDetourに渡されてしまうため、読み切れたかを確かめる。
        if (!file)
        {
            return false;
        }


        //Detourへタイルを登録する
        const dtStatus addTileStatus = newNavMesh->addTile(tileData.get(), tileHeader.dataSize, DT_TILE_FREE_DATA, tileHeader.tileRef, nullptr);

        if (dtStatusFailed(addTileStatus))
        {
            return false;
        }
        //DT_TILE_FREE_DATAを指定して登録できたため、以降はnewNavMeshがデータを解放する。二重解放を防ぐため手放す。
        tileData.release();

        polygonCount += newNavMesh->getTileByRef(tileHeader.tileRef)->header->polyCount;
    }


    ObstaclePolygons obstaclePolygons;

    //保存しオブうジェクトのUUIDとポリゴン参照値の対応関係を復元する
    if (header.version == NavMeshFileVersion)
    {
        std::uint32_t obstacleCount = 0;
        file.read(reinterpret_cast<char*>(&obstacleCount), sizeof(obstacleCount));  //障害物の総数を読み込む

        for (std::uint32_t i = 0; file && i < obstacleCount; ++i)
        {
            std::uint32_t idLength = 0;
            file.read(reinterpret_cast<char*>(&idLength), sizeof(idLength));
            if (!file || !IsValidObstacleIDLength(idLength))
            {
                return false;
            }
            std::string id(idLength, '\0');
            file.read(id.data(), idLength);

            //ポリゴンの個数を読み込む
            std::uint32_t refCount = 0;
            file.read(reinterpret_cast<char*>(&refCount), sizeof(refCount));

            //mapにオブジェクトのUUIDを登録する
            auto [entry, inserted] = obstaclePolygons.try_emplace(std::move(id));
            if (!file || !inserted || refCount == 0 || refCount > polygonCount)
            {
                return false;
            }
            std::vector<dtPolyRef>& refs = entry->second;
            refs.resize(refCount);
            file.read(reinterpret_cast<char*>(refs.data()), refCount * sizeof(dtPolyRef));
            if (!file)
            {
                return false;
            }
            // 参照は今読んだタイルだけに属する。重複があると一つの障害物を二重に数えるため受け付けない。
            std::sort(refs.begin(), refs.end());
            if (std::adjacent_find(refs.begin(), refs.end()) != refs.end() ||
                !std::all_of(refs.begin(), refs.end(), [&](dtPolyRef ref) { return newNavMesh->isValidPolyRef(ref); }))
            {
                return false;
            }
        }
        if (!file)
        {
            return false;
        }
    }

    //dtNavMeshQueryを再生成する  dtNavMeshQueryは、dtNavMesh に対して経路探索や位置検索を行うためのクラス
    //読み込みの失敗はログを出さずにfalseで伝えるため、どの工程で失敗したかは区別しない
    NavObjectPtr<dtNavMeshQuery, dtFreeNavMeshQuery> newNavMeshQuery;
    if (CreateNavMeshQuery(*newNavMesh, MaxQueryNodes, newNavMeshQuery) != QueryCreateResult::Success)
    {
        return false;
    }

    //成功後に現在のNavMeshと交換する
    ReplaceNavMesh(newNavMesh.release(), newNavMeshQuery.release(), std::move(obstaclePolygons));

    return true;
}
