#pragma once
#include <d3d11.h>
// 本番のTexture.cppをWARPデバイスに接続し、ウィンドウなしで実GPUリソースを検証する。
class Renderer
{
public:
    inline static ID3D11Device* sDevice = nullptr;
    inline static ID3D11DeviceContext* sContext = nullptr;
    static ID3D11Device* GetDevice() { return sDevice; }
    static ID3D11DeviceContext* GetDeviceContext() { return sContext; }
};
