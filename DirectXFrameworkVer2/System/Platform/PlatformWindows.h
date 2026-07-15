#pragma once

//ウィンドウズ環境特有の設定

#include <windows.h>	//HWND HINSTANCEなどの機能
#pragma comment (lib,"winmm.lib")	//Windows マルチメディア API　サウンドやタイマー
#pragma warning(push)
#pragma warning(disable:4005)

#pragma warning(pop)