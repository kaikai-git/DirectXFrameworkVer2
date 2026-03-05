#include "AssimpPerse.h"
#include <iostream>
#include <cassert>
#pragma comment (lib,"assimp-vc143-mtd.lib")	//ライブラリをリンク

std::vector<std::vector<AssimpPerse::VERTEX>> AssimpPerse::vertices;
std::vector<std::vector<unsigned int>> AssimpPerse::indices;
std::vector<AssimpPerse::SUBSET> AssimpPerse::subsets;
std::vector<AssimpPerse::MATERIAL> AssimpPerse::materials;
std::vector<std::shared_ptr<Texture::TextureType>> AssimpPerse::textures;

// ディフューズTxtureコンテナを返す
const std::vector<std::shared_ptr<Texture::TextureType>>& AssimpPerse::GetTextures()
{
	return textures;
}

//マテリアル情報をassimpを使用して取得する
void AssimpPerse::GetMaterialData(const aiScene* pScene, std::string textureDirectory)
{
	//マテリアル数分テクスチャ格納エリアを用意する
	textures.resize(pScene->mNumMaterials);

	//マテリアル数分ループ
	for (unsigned int m = 0; m < pScene->mNumMaterials; m++)
	{
		aiMaterial* material = pScene->mMaterials[m];

		//マテリアル名取得 aiString->char->stringに変換
		std::string mtriName = std::string(material->GetName().C_Str());
		std::cout << mtriName << std::endl;

		//マテリアル情報
		aiColor4D ambient;
		aiColor4D diffuse;
		aiColor4D specular;
		aiColor4D emission;

		float shiness;

		//アンビエント
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_AMBIENT, &ambient)){}
		//取得出来なかった場合
		else
		{
			ambient = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);	//黒色
		}

		// ディフューズ
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_DIFFUSE, &diffuse)) {}
		else 
		{
			diffuse = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);	//白色
		}

		// スペキュラ
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_SPECULAR, &specular)) {}
		else {
			specular = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// エミッション
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_EMISSIVE, &emission)) {
		}
		else {
			emission = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// シャイネス
		if (AI_SUCCESS == aiGetMaterialFloat(material, AI_MATKEY_SHININESS, &shiness)) {
		}
		else {
			shiness = 0.0f;
		}

		//このマテリアルに紐づいているディフューズテクスチャ数分ループ
		std::vector<std::string> texPaths{};

		for (unsigned int t = 0; t < material->GetTextureCount(aiTextureType_DIFFUSE); t++)
		{
			aiString path{};

			//aiTextureType_DIFFUSEのt番目のテクスチャパス取得	見つかった場合pathにファイルパスが書き込まれる
			if (AI_SUCCESS == material->Get(AI_MATKEY_TEXTURE(aiTextureType_DIFFUSE, t), path))
			{
				//テクスチャパス取得
				std::string texpath = std::string(path.C_Str());

				//テクスチャパスに[:]が含まれていれば絶対パスなのでパスを加工する(C:)
				if (texpath.find(':') != std::string::npos)
				{
					//スラッシュまたはバックスラッシュが最後に現れる位置を探す
					size_t pos = texpath.find_last_of("/\\");

					if (pos != std::string::npos)
					{
						//最後のスラッシュまたはバックスラッシュの次から文字列を返す
						texpath = texpath.substr(pos + 1);	//substr(pos + 1)でpos + 1文字目から最後までを切り出す（man.pngとかになる）
					}
				}
				texPaths.push_back(texpath);

				//内蔵テクスチャかどうかを判断する  GetEmbeddedTextureはFBX等の内部に画像データが埋め込まれている場合そのデータを取り出す。
				if (auto tex = pScene->GetEmbeddedTexture(path.C_Str()))
				{
					std::unique_ptr<Texture> texture = std::make_unique<Texture>();
					//内蔵テクスチャの場合
					bool sts = texture->LoadFromMemory
					(

						)
				}

			}
		}



		//マテリアル情報を保存
	}
}

void AssimpPerse::GetModelData(std::string fileName, std::string texureDirectory)
{
	//データを一度クリア
	vertices.clear();	//頂点データ
	indices.clear();	//インデックスデータ
	subsets.clear();	//サブセット情報
	materials.clear();	//マテリアル
	textures.clear();	//ディフューズテクスチャ群


	//シーン情報構築
	Assimp::Importer importer;

	//aiSceneにはモデルデータの情報が格納される
	const aiScene* pScene = importer.ReadFile
	(
		fileName.c_str(),
		aiProcess_ConvertToLeftHanded |	//左手座標系に変換する
		aiProcess_Triangulate			//三角形化する
	);

	if (pScene == nullptr)
	{
		std::cout << "load error" << fileName.c_str() << importer.GetErrorString() << std::endl;
	}
	assert(pScene != nullptr);	//nullptrなら強制終了

	//マテリアル情報取得
	GetMaterialData(pScene, texureDirectory);


}
