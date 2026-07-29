#pragma once

#include <SimpleMath.h>

#include <cstddef>
#include <string>
#include <vector>

/**
 * @brief objファイルから三角形メッシュを読み込みRecastへ渡せる頂点配列とインデックス配列に変換するクラス
 */
class NavigationMeshSource
{
public:
	// Loads and combines all triangle meshes in an OBJ file.
	// The optional world matrix transforms vertices to world space.
	bool LoadFromObj(
		const std::string& filePath,
		const DirectX::SimpleMath::Matrix& world = DirectX::SimpleMath::Matrix::Identity);

	void Clear();

	const std::vector<float>& GetVertices() const { return mVertices; }
	const std::vector<int>& GetIndices() const { return mIndices; }
	const std::string& GetLastError() const { return mLastError; }

	std::size_t GetVertexCount() const { return mVertices.size() / 3; }
	std::size_t GetTriangleCount() const { return mIndices.size() / 3; }
	bool IsEmpty() const { return mVertices.empty() || mIndices.empty(); }

private:
	// Consecutive x, y, z coordinates expected by Recast.
	std::vector<float> mVertices;
	// Every three indices describe one triangle.
	std::vector<int> mIndices;
	std::string mLastError;
};
