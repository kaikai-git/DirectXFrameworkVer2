#pragma once
#include <memory>
#include <map>
#include <cassert>
#include <string>
#include "Texture.h"

class Texture;
class ResourseManager
{
private:
	static std::map<std::string, std::shared_ptr<Texture>>textureCashe;

public:
	static std::shared_ptr<Texture> LoadTexture(const std::string& path)
	{
        auto it = textureCashe.find(path);
        if (it != textureCashe.end()) return it->second;
        //キャッシュされていなかったらロード
        auto texture = std::make_shared<Texture>();

        // テクスチャロード
        bool sts = texture->Load(path);
        assert(sts == true);
        textureCashe[path] = texture;
        return texture;
	}
};
