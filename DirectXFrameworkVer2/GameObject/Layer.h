#pragma once
enum class Layer : uint8_t  ////8ƒrƒbƒg•„†‚È‚µ®”
{
    DEFAULT,
    GAME_OBJECT,
    A,
    UI,
    MAX
};

inline std::string LayerToString(Layer layer)
{
    switch (layer) 
    {
        case Layer::DEFAULT:     return "Default";
        case Layer::GAME_OBJECT: return "GameObject";
        case Layer::A:           return "A";
        case Layer::UI:          return "UI";
        default:                 return "Unknown";
    }
}