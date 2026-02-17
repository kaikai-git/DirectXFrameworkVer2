#pragma once
#include "GameObject.h"
class Scene
{

public:
	void Instantiate(GameObject* gameObject);	//ê∂ê¨
	void Destroy(GameObject* gameobject);

	void Update(float deltaTime);
	void Draw();

};

