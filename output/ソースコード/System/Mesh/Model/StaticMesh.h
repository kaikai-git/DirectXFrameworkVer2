#pragma once
#include "Mesh.h"
#include <string>
#include <memory>
#include "Texture.h"
//ファイルからロードする
class StaticMesh : public Mesh
{

private:
	std::vector<MaterialData> mMaterials;		//マテリアル情報
	std::vector<Subset>	  mSubsets;			// サブセット情報
	std::vector<std::string> mTextureNames;			// テクスチャ名
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;	// テクスチャ群
	MeshBounds mBounds;										// メッシュローカル空間のBounds
	std::vector<Vertex3D> mOutlineVertices;					// 輪郭の押し出し用に法線を平均した頂点


public:
	void Load(std::string fileName, std::string textureDirectory = "");
	const MeshBounds& GetBounds() const { return mBounds; }
	const std::vector<Vertex3D>& GetOutlineVertices() const { return mOutlineVertices; }

	const std::vector<MaterialData>& GetMaterials()const
	{
		return mMaterials;
	}

	const std::vector<Subset>& GetSubsets()const
	{
		return mSubsets;
	}

	const std::vector<std::string>& GetTextureNames()const
	{
		return mTextureNames;
	}

	const std::vector<std::shared_ptr<Texture::TextureType>>& GetTextures()const
	{
		return mTextures;
	}
};
