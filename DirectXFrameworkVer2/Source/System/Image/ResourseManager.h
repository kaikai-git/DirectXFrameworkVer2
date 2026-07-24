#pragma once
#include <memory>
#include <map>
#include <cassert>
#include <string>
#include "Texture.h"
#include "StaticMesh.h"



class Texture;
class ResourseManager
{
private:
	static std::map<std::string, std::shared_ptr<Texture>>mTextureCashe;
    static std::map<std::string, std::shared_ptr<StaticMesh>>mStaticMeshCashe;

public:
	static std::shared_ptr<Texture> LoadTexture(const std::string& path)
	{
        auto it = mTextureCashe.find(path);
        if (it != mTextureCashe.end()) return it->second;
        //キャッシュされていなかったらロード
        auto texture = std::make_shared<Texture>();

        // テクスチャロード
        bool sts = texture->Load(path);
        assert(sts == true);
        mTextureCashe
            
            [path] = texture;
        return texture;
	}

    static std::shared_ptr<StaticMesh>LoadStaticMesh(const std::string& path, const std::string& textureDirectory)
    {
        auto it = mStaticMeshCashe.find(path);

        //見つかれば返す
        if (it != mStaticMeshCashe.end())return it->second;

        auto mesh = std::make_shared<StaticMesh>();
        mesh->Load(path, textureDirectory);

        mStaticMeshCashe[path] = mesh;
        return mesh;
    }

};
