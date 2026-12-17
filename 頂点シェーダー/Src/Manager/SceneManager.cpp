#include <chrono>
#include <DxLib.h>
#include <EffekseerForDXLib.h>
#include "../Application.h"
#include "../Common/Fader.h"
#include "../Scene/TitleScene.h"
#include "../Scene/GameScene.h"
#include "../Scene/GameClear.h"
#include "../Scene/GameOverScene.h"
#include "../Scene/PauseScene.h"
#include "Camera.h"
#include "Padinput.h"
#include "ResourceManager.h"
#include "InputManager.h"
#include "SceneManager.h"

SceneManager* SceneManager::instance_ = nullptr;

void SceneManager::CreateInstance()
{
	if (instance_ == nullptr)
	{
		instance_ = new SceneManager();
	}
	instance_->Init();
}

SceneManager& SceneManager::GetInstance(void)
{
	return *instance_;
}

void SceneManager::Init(void)
{
	sceneId_ = SCENE_ID::TITLE;
	waitSceneId_ = SCENE_ID::NONE;

	fader_ = std::make_unique<Fader>();
	fader_->Init();

	// カメラ
	camera_ = std::make_unique<Camera>();
	camera_->Init();

	isSceneChanging_ = false;

	// デルタタイム
	preTime_ = std::chrono::system_clock::now();

	// メインスクリーン
	mainScreen_ = MakeScreen(
		Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y, true);

	// 3D用の設定
	Init3D();

	// 初期シーンの設定
	DoChangeScene(SCENE_ID::TITLE);
}

void SceneManager::Init3D(void)
{
	// 背景色設定
	SetBackgroundColor(0, 139, 139);

	// Zバッファを有効にする
	SetUseZBuffer3D(true);

	// Zバッファへの書き込みを有効にする
	SetWriteZBuffer3D(true);

	// バックカリングを有効にする
	SetUseBackCulling(true);

	// ライトの設定
	SetUseLighting(true);
	
	// ライトの設定
	ChangeLightTypeDir({ 0.3f, -0.7f, 0.8f });

	// フォグ設定
	SetFogEnable(true);
	SetFogColor(5, 5, 5);
	SetFogStartEnd(10000.0f, 20000.0f);
}

void SceneManager::Update(void)
{
	if (scene_ == nullptr)
	{
		return;
	}

	// デルタタイム
	auto nowTime = std::chrono::system_clock::now();
	deltaTime_ = static_cast<float>(
		std::chrono::duration_cast<std::chrono::nanoseconds>(nowTime - preTime_).count() / 1000000000.0);
	preTime_ = nowTime;

	// ゲーム実行時間
	totalTime_ += deltaTime_;

	PadInput::Update();

	fader_->Update();
	if (isSceneChanging_)
	{
		Fade();
	}
	else
	{
		// ESCでポーズトグル（ゲームシーンのみ）
		if (InputManager::GetInstance().IsTrgDown(KEY_INPUT_ESCAPE))
		{
			isPaused_ = !isPaused_;
			if (isPaused_)
			{
				pauseScene_ = std::make_unique<PauseScene>();
				pauseScene_->SetIsGameScene(sceneId_ == SCENE_ID::GAME);
				pauseScene_->SetShowTitleOption(sceneId_ != SCENE_ID::TITLE);
				pauseScene_->Init();
				camera_->SetRotLocked(true);
			}
			else
			{
				pauseScene_.reset();
				camera_->SetRotLocked(false);
			}
		}

		else if (isPaused_)
		{
			pauseScene_->Update();
			if (pauseScene_->IsResume())
			{
				isPaused_ = false;
				pauseScene_.reset();
				camera_->SetRotLocked(false);
			}
			else if (pauseScene_->IsGotoTitle())
			{
				isPaused_ = false;
				pauseScene_.reset();
				// ポーズ中に掛けたカメラの回転ロックを解除してから遷移する
				camera_->SetRotLocked(false);
				ChangeScene(SCENE_ID::TITLE);
			}
			else if (pauseScene_->IsExit())
			{
				PostQuitMessage(0);
			}
		}
		else
		{
			scene_->Update();
		}
	}

	// カメラ更新
	if (!isPaused_) camera_->Update();
}

void SceneManager::Draw(void)
{
	// 描画先グラフィック領域の指定
	// (３Ｄ描画で使用するカメラの設定などがリセットされる)
	SetDrawScreen(mainScreen_);

	// 画面を初期化
	ClearDrawScreen();

	// カメラ設定
	camera_->SetBeforeDraw();

	// Effekseerにより再生中のエフェクトを更新する。
	UpdateEffekseer3D();

	// 描画
	scene_->Draw();

	// ポーズオーバーレイ
	if (isPaused_ && pauseScene_ != nullptr)
	{
		pauseScene_->Draw();
	}

	// 主にポストエフェクト用
	camera_->Draw();

	// Effekseerにより再生中のエフェクトを描画する。
	DrawEffekseer3D();
	
	// 暗転・明転
	fader_->Draw();

	// 背面スクリーンにメインスクリーンを描画
	SetDrawScreen(DX_SCREEN_BACK);
	DrawGraph(0, 0, mainScreen_, true);
}

void SceneManager::Destroy(void)
{
	DeleteGraph(mainScreen_);

	delete instance_;
}

void SceneManager::ChangeScene(SCENE_ID nextId)
{
	// フェード処理が終わってからシーンを変える場合もあるため、
	// 遷移先シーンをメンバ変数に保持
	waitSceneId_ = nextId;

	// フェードアウト(暗転)を開始する
	fader_->SetFade(Fader::STATE::FADE_OUT);
	isSceneChanging_ = true;
}

SceneManager::SCENE_ID SceneManager::GetSceneID(void)
{
	return sceneId_;
}

float SceneManager::GetDeltaTime(void) const
{
	return deltaTime_;
}

Camera& SceneManager::GetCamera(void)
{
	return *camera_;
}

int SceneManager::GetMainScreen(void) const
{
	return mainScreen_;
}

float SceneManager::GetTotalTime(void) const
{
	return totalTime_;
}

void SceneManager::SetTimeScale(float scale)
{
	timeScale_ = scale;
}

float SceneManager::GetTimeScale(void) const
{
	return timeScale_;
}

SceneManager::SceneManager(void)
{
	sceneId_ = SCENE_ID::NONE;
	waitSceneId_ = SCENE_ID::NONE;

	scene_ = nullptr;
	fader_ = nullptr;

	isSceneChanging_ = false;

	// デルタタイム
	deltaTime_ = 1.0f / 60.0f;

	camera_ = nullptr;
	timeScale_ = 1.0f;
	totalTime_ = 0.0f;
	isPaused_ = false;
}

void SceneManager::ResetDeltaTime(void)
{
	deltaTime_ = 0.016f;
	preTime_ = std::chrono::system_clock::now();
}

void SceneManager::DoChangeScene(SCENE_ID sceneId)
{
	isPaused_ = false;
	sceneId_ = sceneId;

	// ポーズ画面が残っていれば破棄し、ポーズ中に掛けたカメラの回転ロックも外す
	pauseScene_.reset();
	if (camera_ != nullptr)
	{
		camera_->SetRotLocked(false);
	}

	// 現在のシーンを解放
	if (scene_ != nullptr)
	{
		scene_.reset();
	}

	// リソースの解放
	ResourceManager::GetInstance().Release();

	switch (sceneId_)
	{
	case SCENE_ID::TITLE:
		scene_ = std::make_unique<TitleScene>();
		break;
	case SCENE_ID::GAME:
		scene_ = std::make_unique<GameScene>();
		break;
	case SCENE_ID::CLEAR:
		scene_ = std::make_unique<GameClear>();
		break;
	case SCENE_ID::GAME_OVER:
		scene_ = std::make_unique<GameOverScene>();
		break;
	}

	scene_->Init();

	ResetDeltaTime();

	waitSceneId_ = SCENE_ID::NONE;
}

void SceneManager::Fade(void)
{
	Fader::STATE fState = fader_->GetState();
	switch (fState)
	{
	case Fader::STATE::FADE_IN:
		// 明転中
		if (fader_->IsEnd())
		{
			// 明転が終了したら、フェード処理終了
			fader_->SetFade(Fader::STATE::NONE);
			isSceneChanging_ = false;
		}
		break;
	case Fader::STATE::FADE_OUT:
		// 暗転中
		if (fader_->IsEnd())
		{
			// 完全に暗転してからシーン遷移
			DoChangeScene(waitSceneId_);
			// 暗転から明転へ
			fader_->SetFade(Fader::STATE::FADE_IN);
		}
		break;
	}
}


