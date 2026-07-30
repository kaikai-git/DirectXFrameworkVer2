#include "NavigationSystem.h"
#include "StaticMesh.h"
#include <limits>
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

        const auto& vertices = source.mesh->GetVertices();
        const auto& indices = source.mesh->GetIndices();
        const auto& subsets = source.mesh->GetSubsets();

        // すでに出力配列へ追加されている頂点数。
        // 複数のStaticMeshを1つのRecast入力へ統合する際の補正値。
        //outVerticesは1頂点につきx, y, zの3要素なので、3で割ると追加済み頂点数になる
        const size_t outputVertexOffset = outVertices.size() / 3;

        // StaticMeshの描画用頂点から位置情報だけを取り出し、
        // ワールド座標へ変換してRecast用配列に格納する
        for (const VERTEX_3D& vertex : vertices)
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
        // サブセットごとにvertexBaseが異なるため、SUBSET単位で処理する。
        // 例：
        // 床のローカルインデックス   : 0, 1, 2
        // 階段のローカルインデックス : 0, 1, 2
        //
        // 階段のvertexBaseが100の場合、変換後は次のようになる。
        // 床   : 0,   1,   2
        // 階段 : 100, 101, 102
        // にする
        for (const SUBSET& subset : subsets)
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

    return !outVertices.empty() && !outIndices.empty() && outIndices.size() % 3 == 0;
}
