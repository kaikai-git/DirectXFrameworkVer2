#include "NavigationMeshSource.h"

#include <assimp/Importer.hpp>
#include <assimp/postprocess.h>
#include <assimp/scene.h>

#include <algorithm>
#include <cctype>
#include <limits>

namespace
{
	bool HasObjExtension(const std::string& filePath)
	{
		const std::size_t dotPosition = filePath.find_last_of('.');
		if (dotPosition == std::string::npos)
		{
			return false;
		}

		std::string extension = filePath.substr(dotPosition);
		std::transform(extension.begin(), extension.end(), extension.begin(),
			[](unsigned char character)
			{
				return static_cast<char>(std::tolower(character));
			});

		return extension == ".obj";
	}
}

bool NavigationMeshSource::LoadFromObj(
	const std::string& filePath,
	const DirectX::SimpleMath::Matrix& world)
{
	Clear();

	if (!HasObjExtension(filePath))
	{
		mLastError = "NavigationMeshSource supports OBJ files only: " + filePath;
		return false;
	}

	Assimp::Importer importer;
	const aiScene* scene = importer.ReadFile(
		filePath,
		aiProcess_ConvertToLeftHanded |
		aiProcess_Triangulate |
		aiProcess_PreTransformVertices |
		aiProcess_SortByPType);

	if (scene == nullptr || (scene->mFlags & AI_SCENE_FLAGS_INCOMPLETE) != 0)
	{
		mLastError = "Failed to load navigation source '" + filePath + "': " +
			importer.GetErrorString();
		return false;
	}

	std::size_t totalVertexCount = 0;
	std::size_t totalIndexCount = 0;
	for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
	{
		const aiMesh* mesh = scene->mMeshes[meshIndex];
		if ((mesh->mPrimitiveTypes & aiPrimitiveType_TRIANGLE) == 0)
		{
			continue;
		}

		totalVertexCount += mesh->mNumVertices;
		totalIndexCount += static_cast<std::size_t>(mesh->mNumFaces) * 3;
	}

	if (totalVertexCount > static_cast<std::size_t>((std::numeric_limits<int>::max)()))
	{
		mLastError = "Navigation source has too many vertices: " + filePath;
		return false;
	}

	mVertices.reserve(totalVertexCount * 3);
	mIndices.reserve(totalIndexCount);

	for (unsigned int meshIndex = 0; meshIndex < scene->mNumMeshes; ++meshIndex)
	{
		const aiMesh* mesh = scene->mMeshes[meshIndex];
		if ((mesh->mPrimitiveTypes & aiPrimitiveType_TRIANGLE) == 0)
		{
			continue;
		}

		const int vertexOffset = static_cast<int>(mVertices.size() / 3);

		for (unsigned int vertexIndex = 0; vertexIndex < mesh->mNumVertices; ++vertexIndex)
		{
			const aiVector3D& sourcePosition = mesh->mVertices[vertexIndex];
			const DirectX::SimpleMath::Vector3 localPosition(
				sourcePosition.x,
				sourcePosition.y,
				sourcePosition.z);
			const DirectX::SimpleMath::Vector3 worldPosition =
				DirectX::SimpleMath::Vector3::Transform(localPosition, world);

			mVertices.push_back(worldPosition.x);
			mVertices.push_back(worldPosition.y);
			mVertices.push_back(worldPosition.z);
		}

		for (unsigned int faceIndex = 0; faceIndex < mesh->mNumFaces; ++faceIndex)
		{
			const aiFace& face = mesh->mFaces[faceIndex];
			if (face.mNumIndices != 3)
			{
				continue;
			}

			mIndices.push_back(vertexOffset + static_cast<int>(face.mIndices[0]));
			mIndices.push_back(vertexOffset + static_cast<int>(face.mIndices[1]));
			mIndices.push_back(vertexOffset + static_cast<int>(face.mIndices[2]));
		}
	}

	if (IsEmpty())
	{
		const std::string error = "Navigation source contains no triangles: " + filePath;
		Clear();
		mLastError = error;
		return false;
	}

	return true;
}

void NavigationMeshSource::Clear()
{
	mVertices.clear();
	mIndices.clear();
	mLastError.clear();
}
