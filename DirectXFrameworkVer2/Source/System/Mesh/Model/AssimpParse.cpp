#include "AssimpParse.h"
#include "Asset/AssetRegistry.h"
#include "ResourceManager.h"
#include <filesystem>
#include <iostream>
#include <cassert>
#include <system_error>
#ifdef _DEBUG
// Debugは従来どおり、デバッグ版assimpのDLLを使う。
#pragma comment (lib,"assimp-vc143-mtd.lib")
#else
// デバッグ版assimpのDLLはVisual Studioを入れたPCにしか無いデバッグ用ランタイムに依存し、配布先で起動できない。
// そのためReleaseは/MTでビルドした静的版をexeへ組み込み、DLLもランタイムも同梱せずに起動できるようにする。
#pragma comment (lib,"assimp-vc143-mt.lib")
#pragma comment (lib,"zlibstatic.lib")	//静的版assimpは圧縮データの展開にzlibを使うため、一緒にリンクする
#endif

std::vector<std::vector<AssimpParse::Vertex>> AssimpParse::sVertices;
std::vector<std::vector<unsigned int>> AssimpParse::sIndices;
std::vector<AssimpParse::Subset> AssimpParse::sSubsets;
std::vector<AssimpParse::MaterialData> AssimpParse::sMaterials;
std::vector<std::shared_ptr<Texture::TextureType>> AssimpParse::sTextures;

// ディフューズTxtureコンテナを返す
const std::vector<std::shared_ptr<Texture::TextureType>>& AssimpParse::GetTextures()
{
	return sTextures;
}

/**
 * @details
 * - マテリアルごとに色と光沢を取得し、未指定の項目には既定値を設定する
 * - 内蔵画像はモデルから展開し、外部画像は参照先を解決して共有する。画像が無い場合は代替画像を使う
 * - 描画側が同じ番号で材質と画像を取得できるように、読み込み順に記録する
 */
void AssimpParse::GetMaterialData(const aiScene* pScene, std::string textureDirectory)
{
	//マテリアル数分テクスチャ格納エリアを用意する
	sTextures.resize(pScene->mNumMaterials);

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
		//取得出来なかった場合
		else 
		{
			diffuse = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);	//白色
		}

		// スペキュラ
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_SPECULAR, &specular)) {}
		//取得出来なかった場合
		else {
			specular = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// エミッション
		if (AI_SUCCESS == aiGetMaterialColor(material, AI_MATKEY_COLOR_EMISSIVE, &emission)) {
		}
		//取得出来なかった場合

		else 
		{
			emission = aiColor4D(0.0f, 0.0f, 0.0f, 0.0f);
		}

		// シャイネス
		if (AI_SUCCESS == aiGetMaterialFloat(material, AI_MATKEY_SHININESS, &shiness)) {
		}
		//取得出来なかった場合

		else {
			shiness = 0.0f;
		}

		std::vector<std::string> texPaths{};

		unsigned int diffuseTexCount = material->GetTextureCount(aiTextureType_DIFFUSE);

		//ディフューズテクスチャがマテリアル情報に一枚もない場合
		if (diffuseTexCount == 0)
		{
			if (std::shared_ptr<Texture> texture = ResourceManager::LoadTexture(AssetRegistry::GetInstance().GetSpritePath("error")))
			{
				if (!sTextures[m])sTextures[m] = std::make_unique<Texture::TextureType>();
				sTextures[m]->diffuse = std::move(texture);

				texPaths.push_back("error.png");		//エラー画像を追加
			}
		}
		else
		{
			//このマテリアルに紐づいているディフューズテクスチャ数分ループ

			for (unsigned int t = 0; t < diffuseTexCount; t++)
			{
				aiString path{};

				//aiTextureType_DIFFUSEのt番目のテクスチャパス取得	見つかった場合pathにファイルパスが書き込まれる
				if (AI_SUCCESS == material->Get(AI_MATKEY_TEXTURE(aiTextureType_DIFFUSE, t), path))
				{
					// Assimpが返す参照先は絶対パスにも相対パスにもなるため、パスとして扱う。
					std::filesystem::path referencedTexturePath(path.C_Str());
					if (referencedTexturePath.is_absolute())
					{
						// 現在の環境でも有効な絶対パスなら、相対パスへ変換せずそのまま保持する。
						std::error_code errorCode;
						if (!std::filesystem::exists(referencedTexturePath, errorCode))
						{
							// 他の環境の絶対パスが無効でも、ファイル名を残せばアセット内を探し直せる。
							referencedTexturePath = referencedTexturePath.filename();
						}
					}
					// この参照名はマテリアル情報にも保存し、GPUへ送るテクスチャとの対応を保つ。
					const std::string texpath = referencedTexturePath.string();
					texPaths.push_back(texpath);

					std::shared_ptr<Texture> texture;

					//内蔵テクスチャかどうかを判断する  GetEmbeddedTextureはFBX等の内部に画像データが埋め込まれている場合そのデータを取り出す。
					if (const aiTexture* tex = pScene->GetEmbeddedTexture(path.C_Str()))
					{
						//内蔵テクスチャの場合
						// 内蔵画像の番号はモデルごとに異なるため、外部ファイルのキャッシュには登録しない。
						texture = std::make_shared<Texture>();
						if (!texture->LoadFromMemory(reinterpret_cast<const unsigned char*>(tex->pcData), tex->mWidth))
						{
							texture.reset();
						}
					}
					else
					{
						// 外部テクスチャは、Assimpが返した参照先から実ファイルの場所を解決する。
						const std::filesystem::path textureReferencePath(texpath);
						std::filesystem::path resolvedTexturePath;

						if (textureReferencePath.is_absolute())
						{
							// 有効な絶対パスなら、検索ディレクトリを付け足さずそのまま読み込む。
							resolvedTexturePath = textureReferencePath;
						}
						else
						{
							std::filesystem::path searchDirectory(textureDirectory);
							std::error_code errorCode;

							// OBJの隣で見つからない場合は、MTLが置かれた親階層のテクスチャも使えるよう上へたどる。
							// existsのエラーコード版を使い、候補の存在確認でエラーが起きても次の階層を調べる。
							while (!searchDirectory.empty())
							{
								const std::filesystem::path candidatePath =
									searchDirectory / textureReferencePath;

								// 最も近い階層で見つかったファイルを採用し、同名ファイルの誤選択を避ける。
								if (std::filesystem::exists(candidatePath, errorCode))
								{
									resolvedTexturePath = candidatePath;
									break;
								}

								const std::filesystem::path parentDirectory = searchDirectory.parent_path();
								// 親が自分自身ならファイルシステムの最上位なので、それ以上は探索できない。
								if (parentDirectory == searchDirectory)
								{
									break;
								}
								searchDirectory = parentDirectory;
							}
						}

						if (resolvedTexturePath.empty())
						{
							// 見つからない場合も従来の検索位置を渡し、下の共通エラー画像処理へ進める。
							resolvedTexturePath = std::filesystem::path(textureDirectory) / textureReferencePath;
						}

						texture = ResourceManager::LoadTexture(resolvedTexturePath.generic_string());
					}

					//読み込みに失敗した場合
					if (!texture)
					{
						std::cout << "Load failed. Fallback to error image." << std::endl;
						texture = ResourceManager::LoadTexture(AssetRegistry::GetInstance().GetSpritePath("error"));
					}


					//最終的に成功していれば格納
					if (texture)
					{
						if (!sTextures[m])sTextures[m] = std::make_unique<Texture::TextureType>();

						//ディフューズを更新
						sTextures[m]->diffuse = std::move(texture);
					}

				}
			}


		}

		// マテリアル情報を保存
		AssimpParse::MaterialData mtrl{};
		mtrl.mtrlName = mtriName;
		mtrl.ambient = ambient;
		mtrl.diffuse = diffuse;
		mtrl.specular = specular;
		mtrl.emission = emission;
		mtrl.shininess = shiness;

		if (texPaths.size() == 0)
		{
			mtrl.textureName = "";
		}
		else
		{
			mtrl.textureName = texPaths[0];
		}
		sMaterials.push_back(mtrl);
	}
}

/**
 * @details
 * - 前回の解析結果を消してから、モデルを左手座標系に変換し、静的メッシュにノードの変換を焼き込む
 * - 参照される材質だけを読み込み、メッシュごとに頂点属性と三角形のインデックスを取り出す
 * - 頂点とインデックスの開始位置を累積し、描画と当たり判定で共有するサブセットを作る
 */
void AssimpParse::GetModelData(std::string fileName, std::string texureDirectory)
{
	//データを一度クリア
	sVertices.clear();	//頂点データ
	sIndices.clear();	//インデックスデータ
	sSubsets.clear();	//サブセット情報
	sMaterials.clear();	//マテリアル
	sTextures.clear();	//ディフューズテクスチャ群


	//シーン情報構築
	Assimp::Importer importer;

	//aiSceneにはモデルデータの情報が格納される
	const aiScene* pScene = importer.ReadFile
	(
		fileName.c_str(),
		aiProcess_ConvertToLeftHanded |	//左手座標系に変換する
		aiProcess_Triangulate |			//三角形化する
		// OBJが参照するMTLには他のモデルの材質も含まれる。未使用の画像をGPUへ転送する前に材質を整理する。
		aiProcess_RemoveRedundantMaterials |
		aiProcess_PreTransformVertices	// StaticMeshとして扱うため、FBXのノード階層にある位置・回転・スケールを各メッシュの頂点へ焼き込む
	);

	if (pScene == nullptr)
	{
		std::cout << "load error" << fileName.c_str() << importer.GetErrorString() << std::endl;
	}
	assert(pScene != nullptr);	//nullptrなら強制終了

	//マテリアル情報取得
	GetMaterialData(pScene, texureDirectory);

	//メッシュ数分ループ（マテリアルごとにメッシュを分割するように指定）
	sVertices.resize(pScene->mNumMeshes);

	for (unsigned int m = 0; m < pScene->mNumMeshes; m++)
	{
		aiMesh* mesh = pScene->mMeshes[m];

		//メッシュ名取得
		std::string meshName = std::string(mesh->mName.C_Str());

		//頂点数分ループ
		for (unsigned int vidx = 0; vidx < mesh->mNumVertices; vidx++)
		{
			//頂点データ
			Vertex v{};
			v.meshName = meshName;	//メッシュ名セット

			//座標
			v.pos = mesh->mVertices[vidx];

			//この頂点が使用しているマテリアルのインデックス番号（メッシュ内の）を使用してマテリアル名をセット
			v.materialIndex = mesh->mMaterialIndex;

			v.mtrlName = sMaterials[mesh->mMaterialIndex].mtrlName;

			//法線あり?
			if (mesh->HasNormals())
			{
				v.normal = mesh->mNormals[vidx];
			}
			else
			{
				v.normal = aiVector3D(0.0f, 0.0f, 0.0f);
			}

			//頂点カラー？(〇番目）
			if (mesh->HasVertexColors(0))
			{
				v.color = mesh->mColors[0][vidx];
			}
			else
			{
				v.color = aiColor4D(1.0f, 1.0f, 1.0f, 1.0f);
			}

			//テクスチャあり?(〇番目）
			if (mesh->HasTextureCoords(0))
			{
				v.texcoord = mesh->mTextureCoords[0][vidx];
			}
			else
			{
				v.texcoord = aiVector3D(0.0f, 0.0f, 0.0f);
			}

			//頂点データを追加
			sVertices[m].push_back(v);
		}
	}

	//メッシュ数分ルーㇷ゚
	//インデックスデータ作成
	sIndices.resize(pScene->mNumMeshes);

	for (unsigned int m = 0; m < pScene->mNumMeshes; m++)
	{
		aiMesh* mesh = pScene->mMeshes[m];

		//メッシュ名取得
		std::string meshName = std::string(mesh->mName.C_Str());

		//インデックス数分ループ
		for (unsigned int fidx = 0; fidx < mesh->mNumFaces; fidx++)
		{
			aiFace face = mesh->mFaces[fidx];

			assert(face.mNumIndices == 3);	//3角形のみ対応

			//インデックスデータを追加
			for (unsigned int i = 0; i < face.mNumIndices; i++)
			{
				sIndices[m].push_back(face.mIndices[i]);
			}
		}
	}

	//サブセット情報を生成
	sSubsets.resize(pScene->mNumMeshes);
	for (unsigned int m = 0; m < sSubsets.size(); m++)
	{
		sSubsets[m].indexNum	= (unsigned int)sIndices[m].size();
		sSubsets[m].vertexNum	= (unsigned int)sVertices[m].size();
		sSubsets[m].vertexBase	= 0;
		sSubsets[m].indexBase	= 0;
		sSubsets[m].meshName = sVertices[m][0].meshName;
		sSubsets[m].mtrlName = sVertices[m][0].mtrlName;
		sSubsets[m].materialIndex = sVertices[m][0].materialIndex;
	}

	//サブセット情報を相対的なものにする
	int currentVertexOffset = 0;
	int currentIndexOffset = 0;

	for (int m = 0; m < sSubsets.size(); m++)
	{
		sSubsets[m].vertexBase = currentVertexOffset;
		sSubsets[m].indexBase = currentIndexOffset;

		//次のメッシュのために、自分の個数を足す。
		currentVertexOffset += sSubsets[m].vertexNum;
		currentIndexOffset += sSubsets[m].indexNum;
	}
	
}

//サブセット情報
std::vector<AssimpParse::Subset> AssimpParse::GetSubsets()
{
	return sSubsets;
}

std::vector<std::vector<AssimpParse::Vertex>> AssimpParse::GetVertices()
{
	return sVertices;
}

std::vector<std::vector<unsigned int>> AssimpParse::GetIndices()
{
	return sIndices;
}

std::vector<AssimpParse::MaterialData> AssimpParse::GetMaterials()
{
	return sMaterials;
		
		; // マテリアル
}
