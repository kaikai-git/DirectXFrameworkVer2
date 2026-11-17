#pragma once
//#pragma once
//#include <cstdint>
//#include <initializer_list>

enum class Layer : uint8_t  ////8ビット符号なし整数
{
    Default,
    GameObject,
    A,
    UI,
	Interactable,
    Max
};

inline std::string LayerToString(Layer layer)
{
    switch (layer) 
    {
        case Layer::Default:     return "Default";
        case Layer::GameObject: return "GameObject";
        case Layer::A:           return "A";
        case Layer::UI:          return "UI";
        case Layer::Interactable:          return "Interactable";

        default:                 return "Unknown";
    }
}


using LayerMask = uint32_t;	//符号なし32ビット整数型,最大32このレイヤーを表現可能
static constexpr LayerMask AllLayerMask = 0xFFFFFFFFu;
//initializer_listは可変長の要素をリストのようにまとめて渡す仕組み
inline LayerMask GetLayerMask(std::initializer_list<Layer> layers)
{
    LayerMask mask = 0;	//初期化、どのレイヤーも有効ではない
    for (Layer l : layers)
    {
        mask |= (1u << static_cast<uint32_t>(l));
    }
    return mask;
}
