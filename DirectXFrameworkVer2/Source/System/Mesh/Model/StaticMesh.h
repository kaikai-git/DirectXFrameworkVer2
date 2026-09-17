#pragma once
#include "Mesh.h"
#include <string>
#include <memory>
#include "Texture.h"
//ファイルからロードする
class StaticMesh : public Mesh
{

private:
	std::vector<MATERIAL> mMaterials;		//マテリアル情報
	std::vector<SUBSET>	  mSubsets;			// サブセット情報
	std::vector<std::string> mTextureNames;			// テクスチャ名
	std::vector<std::shared_ptr<Texture::TextureType>> mTextures;	// テクスチャ群
	MeshBounds mBounds;										// メッシュローカル空間のBounds


public:
	void Load(std::string fileName, std::string textureDirectory = "");
	const MeshBounds& GetBounds() const { return mBounds; }

	const std::vector<MATERIAL>& GetMaterials()const
	{
		return mMaterials;
	}

	const std::vector<SUBSET>& GetSubsets()const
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
