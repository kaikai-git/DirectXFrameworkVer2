#pragma once

//ウィンドウズ環境特有の設定

#include <windows.h>	//HWND HINSTANCEなどの機能
#pragma comment (lib,"winmm.lib")	//Windows マルチメディア API　

//今はあっても意味ないけど置いておく
#pragma warning(push)			//今の警告の設定を保存する
#pragma warning(disable:4005)	//警告4005（「同じ名前のマクロを定義し直しています」）を出さないようにする
#pragma warning(pop)			//保存しておいた設定に戻す
