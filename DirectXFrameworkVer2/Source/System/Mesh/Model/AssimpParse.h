#pragma once
#include	<assimp/Importer.hpp>		//ファイルを解析する
#include	<assimp/scene.h>			//読み込んだデータを格納する構造（aiScene)
#include	<assimp/postprocess.h>		//三角化や法線を生成する仕上げ用のオプション
#include	<assimp/cimport.h>			//C言語用
#include	<vector>
#include	<memory>
#include	"Texture.h"

//モデルデータを解析するクラス
class AssimpParse
{
public:
	//メッシュ単位の頂点データ
	struct Vertex
	{
		std::string meshName;	//メッシュ名
		aiVector3D  pos;		//位置
		aiVector3D  normal;		//法線
		aiColor4D   color;		//頂点カラー
		aiVector3D  texcoord;	//テクスチャ座標
		int	materialIndex;		//マテリアルインデックス
		std::string mtrlName;	//マテリアル名
	};
	//Meshをポリゴンごとに分割したデータ

	struct Subset
	{
		std::string meshName;	//メッシュ名
		int	materialIndex;		//マテリアルインデックス
		unsigned int vertexBase;//頂点バッファのベース
		unsigned int vertexNum;	//頂点数
		unsigned int indexBase;	//インデックスバッファのベース
		unsigned int indexNum;	//インデックス数
		std::string mtrlName;		//マテリアル名
	};

	struct MaterialData
	{
		std::string mtrlName;	//マテリアル名
		aiColor4D	ambient;	//アンビエント
		aiColor4D	diffuse;	//ディフューズ
		aiColor4D   specular;	//スぺキュラ
		aiColor4D	emission;	//エミッション
		float		shininess;	//シャイネス
		std::string textureName;//テクスチャ名
	};

	static const std::vector<std::shared_ptr<Texture::TextureType>>& GetTextures();
	static void GetMaterialData(const aiScene* pScene, std::string textureDirectory);
	static void GetModelData(std::string fileName, std::string texureDirectory);
	static std::vector<Subset>GetSubsets();
	static std::vector<std::vector<Vertex>> GetVertices();
	static std::vector<std::vector<unsigned int>> GetIndices();
	static 	std::vector<MaterialData> GetMaterials();

private:
	
	static std::vector <std::vector<Vertex>>sVertices;				//頂点データ(メッシュ単位)
	static std::vector <std::vector<unsigned int>>sIndices;			//インデックスデータ
	static std::vector<Subset>	sSubsets;								//サブセット情報
	static std::vector<MaterialData> sMaterials;							//マテリアル情報
	static std::vector<std::shared_ptr<Texture::TextureType>>sTextures;	//テクスチャ群



};


