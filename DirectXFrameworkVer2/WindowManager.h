#include <cstdint>  //uint32_t‚ðŽg—p
#include <string>



//32bit‚ª•Ö—˜‚ç‚µ‚¢
constexpr uint32_t SCREEN_WIDTH = 1280;
constexpr uint32_t SCREEN_HEIGHT = 720;


struct WindowDesc
{
    uint32_t width;
    uint32_t height;
    std::wstring title;
    bool resizable = true;
};

class WindowManager
{

public:
    void CreateWindow(WindowDesc windowDesc);
};
