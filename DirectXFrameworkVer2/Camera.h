#pragma once
#include "GameObject.h"
class Camera :
    public GameObject
{
    friend class Component;

public:
    Camera();
};

