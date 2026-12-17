#include <DxLib.h>
#include <EffekseerForDXLib.h>
#include "Manager/InputManager.h"
#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"
#include "Application.h"

Application* Application::instance_ = nullptr;

const std::string Application::PATH_IMAGE = "Data/Image/";
const std::string Application::PATH_MODEL = "Data/Model/";
const std::string Application::PATH_EFFECT = "Data/Effect/";
const std::string Application::PATH_SHADER = "Data/Shader/";

void Application::CreateInstance(void)
{
	if (instance_ == nullptr)
	{
		instance_ = new Application();
	}
	instance_->Init();
}

Application& Application::GetInstance(void)
{
	return *instance_;
}

void Application::Init(void)
{

	// アプリケーションの初期設定
	SetWindowText("3DAction");

	// ウィンドウサイズ
	SetGraphMode(SCREEN_SIZE_X, SCREEN_SIZE_Y, 32);
	ChangeWindowMode(true);

	// DxLibの初期化
	SetUseDirect3DVersion(DX_DIRECT3D_11);
	isInitFail_ = false;

	SetWaitVSyncFlag(FALSE);
	if (DxLib_Init() == -1)
	{
		isInitFail_ = true;
		return;
	}

	// Effekseerの初期化
	InitEffekseer();

	// キー制御初期化
	SetUseDirectInputFlag(true);
	InputManager::CreateInstance();

	// リソース管理初期化
	ResourceManager::CreateInstance();

	// シーン管理初期化
	SceneManager::CreateInstance();

}

void Application::Run(void)
{

	auto& inputManager = InputManager::GetInstance();
	auto& sceneManager = SceneManager::GetInstance();

	// ゲームループ
	while (ProcessMessage() == 0)
	{

		inputManager.Update();
		sceneManager.Update();

		sceneManager.Draw();

		#ifdef _DEBUG
		DrawFormatString(10, 10, GetColor(255, 255, 0), "FPS: %.1f", GetFPS());
		#endif

		ScreenFlip();

		// 60fps に固定する

		static LONGLONG nextFrame = GetNowHiPerformanceCount();

		constexpr LONGLONG FRAME_US = 1000000 / 60;

		nextFrame += FRAME_US;

		const LONGLONG now = GetNowHiPerformanceCount();

		if (now > nextFrame + FRAME_US * 3)
		{
			nextFrame = now;

		}

		LONGLONG remain = nextFrame - GetNowHiPerformanceCount();

		if (remain > 2000)
		{
			Sleep(static_cast<DWORD>((remain - 2000) / 1000));
		}

		while (GetNowHiPerformanceCount() < nextFrame)
		{

		}
	}

}

void Application::Destroy(void)
{

	// シーン(の中のオブジェクト)が ResourceManager を使って後始末するので、
	// 先に SceneManager を破棄してから ResourceManager を破棄する
	SceneManager::GetInstance().Destroy();
	ResourceManager::GetInstance().Destroy();
	InputManager::GetInstance().Destroy();

	// Effekseerを終了する。
	Effkseer_End();

	// DxLib終了
	if (DxLib_End() == -1)
	{
		isReleaseFail_ = true;
	}

	delete instance_;

}

bool Application::IsInitFail(void) const
{
	return isInitFail_;
}

bool Application::IsReleaseFail(void) const
{
	return isReleaseFail_;
}

Application::Application(void)
{
	isInitFail_ = false;
	isReleaseFail_ = false;
}

void Application::InitEffekseer(void)
{
	if (Effekseer_Init(8000) == -1)
	{
		DxLib_End();
	}

	SetChangeScreenModeGraphicsSystemResetFlag(FALSE);

	Effekseer_SetGraphicsDeviceLostCallbackFunctions();
}
