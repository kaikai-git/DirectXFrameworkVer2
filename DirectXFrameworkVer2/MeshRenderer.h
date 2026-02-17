#pragma once
#include "Component.h"
#include <SimpleMath.h>
#include "VertexBuffer.h"
#include "IndexBuffer.h"
#include "Shader.h"
using namespace DirectX::SimpleMath;

class MeshRenderer :
    public Component
{

private:
    //頂点データ
   // std::vector<VERTEX_3D> m_Vertices;


public:
    MeshRenderer(GameObject* owner, const int& updateOrder);

};

