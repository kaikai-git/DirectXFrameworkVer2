#pragma once
#include <memory>
#include <map>
#include <cassert>
#include <string>
#include "Texture.h"
#include "StaticMesh.h"
#include "SkeletalMesh.h"



class Texture;
class ResourceManager
{
private:
	static std::map<std::string, std::shared_ptr<Texture>>sTextureCache;
    static std::map<std::string, std::shared_ptr<StaticMesh>>sStaticMeshCache;
    static std::map<std::string, std::shared_ptr<SkeletalMesh>>sSkeletalMeshCache;

public:
	//Deviceを破棄する前に、キャッシュが保持するGPUリソースを解放する
	static void Clear();

	static std::shared_ptr<Texture> LoadTexture(const std::string& path)
	{
        auto it = sTextureCache.find(path);
        if (it != sTextureCache.end()) return it->second;
        //キャッシュされていなかったらロード
        auto texture = std::make_shared<Texture>();

        // テクスチャロード
        bool sts = texture->Load(path);
        assert(sts == true);
        sTextureCache
            
            [path] = texture;
        return texture;
	}

    static std::shared_ptr<StaticMesh>LoadStaticMesh(const std::string& path, const std::string& textureDirectory)
    {
        auto it = sStaticMeshCache.find(path);

        //見つかれば返す
        if (it != sStaticMeshCache.end())return it->second;

        auto mesh = std::make_shared<StaticMesh>();
        mesh->Load(path, textureDirectory);

        sStaticMeshCache[path] = mesh;
        return mesh;
    }

    /**
     * @brief スケルタルメッシュを読み込み、パス単位でキャッシュする
     * @param path モデルファイルのパス
     * @param textureDirectory 外部テクスチャを検索するディレクトリ
     * @return 読み込んだスケルタルメッシュ。失敗時はnullptr
     */
    static std::shared_ptr<SkeletalMesh> LoadSkeletalMesh(
        const std::string& path,
        const std::string& textureDirectory
    )
    {
        auto it = sSkeletalMeshCache.find(path);
        if (it != sSkeletalMeshCache.end()) return it->second;

        auto mesh = std::make_shared<SkeletalMesh>();
        if (!mesh->Load(path, textureDirectory)) return nullptr;

        sSkeletalMeshCache[path] = mesh;
        return mesh;
    }

};
