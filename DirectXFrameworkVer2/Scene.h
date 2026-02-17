#pragma once
#include "GameObject.h"
class Scene
{

public:
	void Instantiate(GameObject* gameObject);	//ê∂ê¨
	void Destroy(GameObject* gameobject);

	virtual void Init();
	virtual void Update(float deltaTime);
	virtual void Draw();

};

