#include "WindowManager.h"
#include "SceneManager.h"
#include "PlatformWindows.h"
#include <iostream>
#include "Scene.h"
#include "Debugger.h"
#include "InputSystem.h"
#include <algorithm>
#include <cmath>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

 std::vector<WindowManager*> WindowManager::sWindows;

/**
 * @brief 作業領域に収まるクライアントサイズと外寸を求めてウィンドウを生成する
 * @details
 * - ウィンドウの種類（名前・メッセージを受け取る関数・アイコンなど）をWindowsへ登録する
 * - マウスカーソルがあるモニターの、タスクバーを除いた作業領域を調べる
 * - DPI（画面の拡大率）を知るため、1x1の大きさでウィンドウを仮に作る
 * - 希望の大きさが作業領域に収まらなければ、縦横比を保って縮める
 * - タイトルバーと枠の分を足した外側の大きさと位置を決めて、ウィンドウを置き直す
 * - 実際の描画領域の大きさを記録し、作成時に表示する指定があればウィンドウを表示する
 * - その大きさで描画先（SwapChainなど）を作り、作成済みウィンドウの一覧へ加える
 * @param windowDesc 希望するクライアントサイズとウィンドウ設定
 * @return ウィンドウを生成できた場合はtrue
 */
bool WindowManager::MakeWindow(WindowDesc windowDesc)
{
	mWindowDesc = windowDesc;
	//インスタンスハンドルを取得
	HMODULE hInst = GetModuleHandle(nullptr);

	if (hInst == nullptr)
	{
		return false;
	}

	// Windowsへ登録するウィンドウの種類の名前に、タイトルをそのまま使う。
	// 同じ名前は二度登録できないため、ウィンドウごとにタイトルを変える必要がある。
	std::string className = std::string(mWindowDesc.title.begin(), mWindowDesc.title.end());


	//ウィンドウの設定
	WNDCLASSEX wc = {};

	
	wc.cbSize = sizeof(WNDCLASSEX);							//この構造体のサイズ
	wc.style = CS_HREDRAW | CS_VREDRAW;						//サイズ変更が起きたときに描画しなおし
	wc.lpfnWndProc = WndProc;								//ウィンドウに来るメッセージを処理する関数を指定
	wc.hIcon = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの大きいアイコン？を設定
	wc.hCursor = LoadCursor(hInst, IDC_ARROW);				//ウィンドウで使うカーソルを指定、アプリ独自カーソルを使うことも
	wc.hbrBackground = GetSysColorBrush(COLOR_BACKGROUND);	//ウィンドウの背景色を指定
	wc.lpszMenuName = nullptr;								//ウィンドウにメニューを持たせるかどうか
	wc.lpszClassName = className.c_str();					//ウィンドウクラスのナマエ
	wc.hIconSm = LoadIcon(hInst, IDI_APPLICATION);			//ウィンドウの小さいアイコンを設定します

	
	// ウィンドウの登録
	if (!RegisterClassEx(&wc))
	{
		return false;
	}

	// インスタンスハンドル設定
	mHInstance = hInst;

	//現在のマウスのスクリーン座標を取得
	POINT cursorPosition{};
	GetCursorPos(&cursorPosition);

	//カーソルがある位置から、対応するモニターを取得
	// モニターが複数あるとき、ユーザーが今見ている画面にウィンドウを出すため。
	// rcWorkはタスクバーを除いた範囲で、ウィンドウがタスクバーの下に隠れないようにこちらを使う。
	MONITORINFO monitorInfo{ sizeof(MONITORINFO) };
	const HMONITOR monitor = MonitorFromPoint(cursorPosition, MONITOR_DEFAULTTOPRIMARY);
	RECT workArea{};
	if (monitor && GetMonitorInfo(monitor, &monitorInfo))
	{
		workArea = monitorInfo.rcWork;
	}
	else if (!SystemParametersInfo(SPI_GETWORKAREA, 0, &workArea, 0))
	{
		return false;
	}

	const int workWidth = workArea.right - workArea.left;
	const int workHeight = workArea.bottom - workArea.top;
	if (workWidth <= 0 || workHeight <= 0)
	{
		return false;
	}

	// 基本はタイトルバーと閉じるボタンだけを持つ見た目にする。
	DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU;
	// 大きさの変更を許可するウィンドウだけ、枠のドラッグで大きさを変えられる枠と、最大化ボタンを付ける。
	// 大きさが変わったときは、WndProcのWM_SIZEで描画先が新しい大きさで作り直される。
	// 下の枠の太さの計算もこのstyleで行うため、枠を付けた分の太さも含めて外側の大きさが決まる。
	if (mWindowDesc.resizable)
	{
		style |= WS_THICKFRAME | WS_MAXIMIZEBOX;
	}
	constexpr DWORD ExtendedStyle = 0;
	const int monitorCenterX = workArea.left + workWidth / 2;
	const int monitorCenterY = workArea.top + workHeight / 2;

	// DPIはウィンドウ作成後に確定するため、対象モニターの中央に非表示で仮作成する。
	mHwnd = CreateWindowEx
	(
		ExtendedStyle,
		//        WS_EX_TOPMOST,
		className.c_str(),
		className.c_str(),
		style,
		monitorCenterX,
		monitorCenterY,
		1,
		1,
		nullptr,
		nullptr,
		mHInstance,
		// 作成中に届くWM_NCCREATEでこのWindowManagerを受け取り、ウィンドウと結び付けるために渡す（WndProcを参照）。
		this		//ここかえた
	);

	//SetWindowLongPtr(mHwnd, GWLP_USERDATA, (LONG_PTR)this);	//ここ追加しt

	if (mHwnd == nullptr)
	{
		return false;
	}

	// 拡大率150%の画面なら144のように、モニターの拡大率に応じた値が返る。取得できなければ等倍（96）として扱う。
	const UINT windowDpi = GetDpiForWindow(mHwnd);
	const UINT dpi = windowDpi != 0 ? windowDpi : USER_DEFAULT_SCREEN_DPI;
	// 描画領域が1x1のときの外側の大きさを求め、そこから1を引いて、タイトルバーと枠だけの太さを求める。
	// 拡大率が大きい画面ほどタイトルバーも太くなるため、DPIに合わせて計算する。
	RECT unitClient{ 0, 0, 1, 1 };
	if (!AdjustWindowRectExForDpi(&unitClient, style, FALSE, ExtendedStyle, dpi))
	{
		// DPI別の枠計算が失敗した場合も、同じスタイルの枠寸法は取得する。
		unitClient = { 0, 0, 1, 1 };
		AdjustWindowRectEx(&unitClient, style, FALSE, ExtendedStyle);
	}
	const int frameWidth = unitClient.right - unitClient.left - 1;
	const int frameHeight = unitClient.bottom - unitClient.top - 1;
	// 作業領域の端にぴったり付かないよう、上下左右に空ける余白。等倍で48ピクセルとし、拡大率に合わせて広げる。
	// 描画領域の最大の大きさは、作業領域から余白2つ分と枠の太さを引いたものになる。
	const int margin = MulDiv(48, dpi, USER_DEFAULT_SCREEN_DPI);
	const int maxClientWidth = (std::max)(1, workWidth - 2 * margin - frameWidth);
	const int maxClientHeight = (std::max)(1, workHeight - 2 * margin - frameHeight);
	const uint32_t requestedWidth = (std::max)(1u, mWindowDesc.width);
	const uint32_t requestedHeight = (std::max)(1u, mWindowDesc.height);

	// 幅と高さを同率で縮め、1920x1080等の希望サイズより小さい画面でも縦横比を保つ。
	const double scale = (std::min)({
		1.0,
		static_cast<double>(maxClientWidth) / requestedWidth,
		static_cast<double>(maxClientHeight) / requestedHeight
	});
	const int clientWidth = (std::max)(1, static_cast<int>(std::floor(requestedWidth * scale)));
	const int clientHeight = (std::max)(1, static_cast<int>(std::floor(requestedHeight * scale)));
	// 決まった描画領域の大きさに、タイトルバーと枠の分を足して、ウィンドウ全体の大きさを求める。
	RECT windowRect{ 0, 0, clientWidth, clientHeight };
	if (!AdjustWindowRectExForDpi(&windowRect, style, FALSE, ExtendedStyle, dpi))
	{
		windowRect = { 0, 0, clientWidth, clientHeight };
		AdjustWindowRectEx(&windowRect, style, FALSE, ExtendedStyle);
	}
	const int outerWidth = windowRect.right - windowRect.left;
	const int outerHeight = windowRect.bottom - windowRect.top;
	// 作業領域の中央に置く。ウィンドウが作業領域より大きい場合は、左上を作業領域の内側へ押し戻す。
	const int windowX = std::clamp(workArea.left + (workWidth - outerWidth) / 2,
		workArea.left, (std::max)(workArea.left, workArea.right - outerWidth));
	const int windowY = std::clamp(workArea.top + (workHeight - outerHeight) / 2,
		workArea.top, (std::max)(workArea.top, workArea.bottom - outerHeight));
	if (!SetWindowPos(mHwnd, nullptr, windowX, windowY, outerWidth, outerHeight,
		SWP_NOZORDER | SWP_NOACTIVATE))
	{
		return false;
	}

	// 実際のクライアント寸法を描画先へ渡し、SwapChainとViewportの大きさを一致させる。
	RECT actualClient{};
	if (!GetClientRect(mHwnd, &actualClient) || actualClient.right <= 0 || actualClient.bottom <= 0)
	{
		return false;
	}
	mWindowDesc.width = static_cast<uint32_t>(actualClient.right);
	mWindowDesc.height = static_cast<uint32_t>(actualClient.bottom);

	// 必要になるまで隠しておくウィンドウ（SceneViewなど）は、表示もフォーカスの設定もせず、SetVisibleで表示されるのを待つ。
	// 描画先は下で作っておき、表示した瞬間から描けるようにする。
	if (mWindowDesc.showOnCreate)
	{
		// ウィンドウを表示
		ShowWindow(mHwnd, SW_SHOWNORMAL);

		// ウィンドウを更新
		UpdateWindow(mHwnd);

		// ウィンドウにフォーカスを設定
		SetFocus(mHwnd);
	}

	//描画初期化
	if (FAILED(mRenderer.InitWindow(mWindowDesc.width, mWindowDesc.height, mHwnd)))
	{
		return false;
	}
	mRendererReady = true;

	// GetFocusedWindowで探せるよう、作成済みウィンドウの一覧へ加える。同じウィンドウを二重に加えないよう、未登録のときだけ加える。
	if (std::find(sWindows.begin(), sWindows.end(), this) == sWindows.end())
	{
		sWindows.push_back(this);
	}
	
	
	return true;
}

/**
 * @brief ユーザーが最後にクリックしたウィンドウを返す
 * @details
 * - 今キーボードの入力が届くウィンドウの識別番号（HWND）をWindowsから受け取る
 * - 作成済みウィンドウの一覧から、同じ識別番号のWindowManagerを探して返す
 * - 見つからなければnullptrを返す
 * @return エンジンのウィンドウが選ばれていればそのWindowManager。ImGuiの分離ウィンドウや他のアプリが選ばれている場合はnullptr
 */
WindowManager* WindowManager::GetFocusedWindow()
{
	// GetForegroundWindowは、このアプリ以外のウィンドウ（Visual Studioやブラウザなど）が選ばれていればそのHWNDを返す。
	// Windowsが教えてくれるのは識別番号だけなので、どのWindowManagerかは作成済みの一覧と照らし合わせて調べる。
	const HWND foregroundWindow = ::GetForegroundWindow();
	for (WindowManager* window : sWindows)
	{
		if (window->GetWindowHandle() == foregroundWindow)
		{
			return window;
		}
	}	
	return nullptr;
}

bool WindowManager::IsVisible() const
{
	return mHwnd && IsWindowVisible(mHwnd);
}

void WindowManager::SetVisible(bool isVisible)
{
	if (!mHwnd)
	{
		return;
	}

	// SW_SHOWNAは、表示してもアクティブにしない。プレイ中にF4でSceneViewを出したとき、
	// キーボードとマウスがGameViewに残り、そのままプレイヤーを操作し続けられるようにする。
	ShowWindow(mHwnd, isVisible ? SW_SHOWNA : SW_HIDE);
}

/**
 * @brief ウィンドウの入力とサイズ通知を対象インスタンスへ振り分ける
 * @details
 * - ウィンドウの作成中なら、渡されたWindowManagerをウィンドウに結び付けて終了する
 * - ウィンドウに結び付けたWindowManagerを取り出す
 * - キーやマウスのメッセージを入力システムへ渡す
 * - F11かAlt+Enterが押されたら、フルスクリーンを切り替えて終了する
 * - 大きさが変わったら、描画先をその大きさで作り直す
 * - ImGuiを表示している間は、ImGuiを載せたウィンドウへのメッセージをImGuiへ渡し、ImGuiが処理した場合は終了する
 * - 閉じる操作なら、SceneViewは隠すだけにして終了し、それ以外はウィンドウを破棄してアプリを終了させる
 * - それ以外はWindows標準の処理に任せる
 * @param hWnd 通知元ウィンドウ
 * @param uMsg Win32メッセージ
 * @param wParam メッセージ固有の値
 * @param lParam メッセージ固有の値
 * @return 各メッセージに応じたWin32処理結果
 */
LRESULT CALLBACK WindowManager::WndProc(HWND hWnd, UINT uMsg, WPARAM wParam, LPARAM lParam)
{
	if (uMsg == WM_NCCREATE)
	{
		// 生成直後から各メッセージを正しいWindowManagerへ届けるため、作成引数を結び付ける。
		CREATESTRUCT* create = reinterpret_cast<CREATESTRUCT*>(lParam);
		SetWindowLongPtr(hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(create->lpCreateParams));
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
	}

	// WndProcはstatic関数で、どのWindowManager宛てのメッセージかを自分では知らない。
	// WM_NCCREATEで結び付けておいたWindowManagerを、ウィンドウから取り出して使う。
	WindowManager* window = reinterpret_cast<WindowManager*>(GetWindowLongPtr(hWnd, GWLP_USERDATA));

	//具体的な入力デバイスへ直接依存せず、入力システムへメッセージを渡す
	if (InputSystem* inputSystem = InputSystem::GetCurrent())
	{
		inputSystem->ProcessWindowMessage(hWnd, uMsg, wParam, lParam);
	}

	// ImGuiが入力を受け取る場合も、キーを受け取ったウィンドウ自身の表示切り替えを優先する。
	// lParamの30ビット目は「前からキーが押されていたか」。押しっぱなしの自動連打で何度も切り替わらないよう、押した瞬間だけ反応する。
	// Alt+Enterは、Altを押しながらのキー入力として届く（WM_SYSKEYDOWN）。lParamの29ビット目でAltが押されているかを確かめる。
	if (window &&
		!(lParam & (static_cast<LPARAM>(1) << 30)) &&
		((uMsg == WM_KEYDOWN && wParam == VK_F11) ||
			(uMsg == WM_SYSKEYDOWN && wParam == VK_RETURN && (lParam & (static_cast<LPARAM>(1) << 29)))))
	{
		window->SetFullscreen(!window->IsFullscreen());
		return 0;
	}

	// 生成中と最小化中は有効な描画寸法を持たないため、再生成を待つ。
	if (uMsg == WM_SIZE && window && window->mRendererReady && wParam != SIZE_MINIMIZED)
	{
		RECT clientRect{};
		if (GetClientRect(hWnd, &clientRect) && clientRect.right > 0 && clientRect.bottom > 0)
		{
			// Win32の実クライアント寸法を唯一の描画サイズとして使う。
			if (SUCCEEDED(window->mRenderer.ResizeWindow(clientRect.right, clientRect.bottom)))
			{
				window->mWindowDesc.width = static_cast<uint32_t>(clientRect.right);
				window->mWindowDesc.height = static_cast<uint32_t>(clientRect.bottom);
			}
		}
		// ImGuiの複数Viewportにもサイズ通知が必要なので、後続のメッセージ処理へ渡す。
	}

	// F1でImGuiを隠している間はImGuiのフレームも止めているため、メッセージを渡さない。
	// 渡し続けると、止まっている間の入力がImGuiのイベントキューに溜まり、再表示したときにまとめて処理されてしまう。
	const Debugger& debugger = Debugger::GetInstance();
	if (debugger.IsHostWindow(hWnd) && debugger.IsVisible() &&
		ImGui_ImplWin32_WndProcHandler(hWnd, uMsg, wParam, lParam))
		return true;

	switch (uMsg)
	{
	case WM_CLOSE:
		// SceneViewは確認のために出し入れするウィンドウなので、閉じるボタンではアプリを終了せずに隠すだけにする。
		// 破棄すると、もう一度出すときに描画先とカメラの割り当てを作り直す必要があるため、隠して残しておく。
		if (window && window->IsSceneView())
		{
			window->SetVisible(false);
			return 0;
		}
		//閉じるボタンでは、まず対象のWin32ウィンドウを正式に破棄する。
		DestroyWindow(hWnd);
		return 0;

	case WM_DESTROY:// ウィンドウ破棄のメッセージ
		// ウィンドウを閉じたら、アプリ全体を終了する。
		// WM_QUITを受け取ったApplication::MainLoopがループを抜け、終了処理へ進む。
		PostQuitMessage(0);// 「WM_QUIT」メッセージを送る　→　アプリ終了
		return 0;
	default:
		// 受け取ったメッセージに対してデフォルトの処理を実行、これがなかったらウィンドウ出てこない
		return DefWindowProc(hWnd, uMsg, wParam, lParam);
		break;
	}
	return 0;
}

/**
 * @brief 表示中のモニター全体へ枠なしで広げ、解除時は元の外寸と位置へ戻す
 * @details
 * - フルスクリーンにする場合は、今の位置・大きさと見た目の設定を覚えてから、枠を消してモニター全体へ広げる
 * - 解除する場合は、覚えておいた見た目の設定と位置・大きさへ戻す
 * - どちらも、ウィンドウの移動に失敗したら見た目の設定を元に戻し、状態を変えずに終了する
 * @param fullscreen 枠なしフルスクリーンにする場合はtrue
 */
void WindowManager::SetFullscreen(bool fullscreen)
{
	if (!mHwnd || !mRendererReady || mFullscreen == fullscreen)
	{
		return;
	}

	if (fullscreen)
	{
		MONITORINFO monitorInfo{ sizeof(MONITORINFO) };
		if (!GetMonitorInfo(MonitorFromWindow(mHwnd, MONITOR_DEFAULTTONEAREST), &monitorInfo) ||
			!GetWindowRect(mHwnd, &mWindowedRect))
		{
			return;
		}

		mWindowedStyle = static_cast<DWORD>(GetWindowLongPtr(mHwnd, GWL_STYLE));
		// 排他モードへ切り替えず、現在のモニターの画面全体を通常のWin32ウィンドウで覆う。
		SetWindowLongPtr(mHwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
		// rcWorkではなくrcMonitorを使い、タスクバーの上も含めたモニター全体を覆う。
		const RECT& monitorRect = monitorInfo.rcMonitor;
		if (!SetWindowPos(mHwnd, nullptr, monitorRect.left, monitorRect.top,
			monitorRect.right - monitorRect.left, monitorRect.bottom - monitorRect.top,
			SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED))
		{
			SetWindowLongPtr(mHwnd, GWL_STYLE, mWindowedStyle);
			return;
		}
	}
	else
	{
		SetWindowLongPtr(mHwnd, GWL_STYLE, mWindowedStyle);
		if (!SetWindowPos(mHwnd, nullptr, mWindowedRect.left, mWindowedRect.top,
			mWindowedRect.right - mWindowedRect.left,
			mWindowedRect.bottom - mWindowedRect.top,
			SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED))
		{
			SetWindowLongPtr(mHwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
			return;
		}
	}

	mFullscreen = fullscreen;
}


/**
 * @brief サイズ通知を止め、描画リソースを解放してからウィンドウを破棄する
 * @details
 * - 描画先の作り直しを止め、作成済みウィンドウの一覧から外す
 * - このウィンドウ専用の描画先を解放する
 * - まだ閉じられていなければ、ウィンドウを破棄する
 */
void WindowManager::UninitWindow()
{
	// ウィンドウの破棄中に届くサイズ変更の通知で、解放済みの描画先を作り直さないようにする。
	mRendererReady = false;
	sWindows.erase(
		std::remove(sWindows.begin(), sWindows.end(), this),
		sWindows.end());

	//ウィンドウ固有のDirectXリソースを先に解放する。
	mRenderer.UninitWindow();
	mGameCamera = nullptr;
	mSceneCamera = nullptr;

	//閉じるボタンで既に破棄済みの場合は、再度DestroyWindowしない。
	if (mHwnd && IsWindow(mHwnd))
	{
		DestroyWindow(mHwnd);
	}

	mHwnd = nullptr;
	mHInstance = nullptr;
}
