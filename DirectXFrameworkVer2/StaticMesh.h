#pragma once
#include "Mesh.h"
#include <string>
#include <memory>
#include "Texture.h"
//ファイルからロードする
class StaticMesh : public Mesh
{

private:
	std::vector<MATERIAL> materials;		//マテリアル情報
	std::vector<SUBSET>	  subsets;			// サブセット情報
	std::vector<std::string> textureNames;			// テクスチャ名
	std::vector<std::shared_ptr<Texture::TextureType>> textures;	// テクスチャ群


public:
	void Load(std::string fileName, std::string textureDirectory = "");

	const std::vector<MATERIAL>& GetMaterials()
	{
		return materials;
	}

	const std::vector<SUBSET>& GetSubsets()
	{
		return subsets;
	}

	const std::vector<std::string>& GetTextureNames()
	{
		return textureNames;
	}

	const std::vector<std::shared_ptr<Texture::TextureType>>& GetTextures()
	{
		return textures;
	}
};