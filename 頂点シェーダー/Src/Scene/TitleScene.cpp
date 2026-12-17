#include <math.h>
#include <DxLib.h>
#include "../Application.h"
#include "../Manager/SceneManager.h"
#include "../Manager/InputManager.h"
#include "../Manager/Camera.h"
#include "../Common/RisingUI.h"
#include "TitleScene.h"

TitleScene::TitleScene(void)
{
	imgTitle_ = -1;
	fontSub_ = -1;
	timer_ = 0;
	select_ = 0;
	anim_[0] = anim_[1] = 0.0f;
}

TitleScene::~TitleScene(void)
{
	if (fontSub_ != -1) DeleteFontToHandle(fontSub_);
	if (imgTitle_ != -1) DeleteGraph(imgTitle_);
}

void TitleScene::Init(void)
{
	imgTitle_ = LoadGraph("Data/Image/Title.png");
	fontSub_ = CreateFontToHandle(NULL, 28, 1, DX_FONTTYPE_ANTIALIASING, -1);

	mainCamera.ChangeMode(Camera::MODE::FIXED_POINT);
}

void TitleScene::Update(void)
{
	timer_++;

	for (int i = 0; i < 2; i++)
	{
		anim_[i] = RisingUI::Approach(anim_[i], (select_ == i) ? 1.0f : 0.0f, 0.22f);
	}

	InputManager& ins = InputManager::GetInstance();

	using PAD = InputManager::JOYPAD_NO;
	using DIR = InputManager::JOYPAD_DIR;

	// 下:S / ↓ / 十字キー下 / 左スティック下
	if (ins.IsTrgDown(KEY_INPUT_S) || ins.IsTrgDown(KEY_INPUT_DOWN) ||
		ins.IsPadDirTrgDown(PAD::PAD1, DIR::DOWN))
	{
		select_ = (select_ + 1) % 2;
	}
	// 上:W / ↑ / 十字キー上 / 左スティック上
	if (ins.IsTrgDown(KEY_INPUT_W) || ins.IsTrgDown(KEY_INPUT_UP) ||
		ins.IsPadDirTrgDown(PAD::PAD1, DIR::UP))
	{
		select_ = (select_ + 1) % 2;
	}

	if (ins.IsTrgDown(KEY_INPUT_SPACE) || ins.IsTrgDown(KEY_INPUT_RETURN) ||
		ins.IsPadBtnNew(InputManager::JOYPAD_NO::PAD1, InputManager::JOYPAD_BTN::DOWN))
	{
		if (select_ == 0)
			SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::GAME);
		else
			PostQuitMessage(0);
	}
}

void TitleScene::Draw(void)
{
	const int CX = Application::SCREEN_SIZE_X / 2;
	const int SX = Application::SCREEN_SIZE_X;
	const int SY = Application::SCREEN_SIZE_Y;

	// Metal Gear Rising style background (black split by a red slash)
	RisingUI::DrawBackground(SX, SY, timer_);

	if (imgTitle_ != -1)
	{
		int imgW, imgH;
		GetGraphSize(imgTitle_, &imgW, &imgH);
		int drawW = imgW / 2;
		int drawH = imgH / 2;
		DrawExtendGraph(CX - drawW / 2, 60, CX + drawW / 2, 60 + drawH, imgTitle_, TRUE);
	}

	// Menu
	const char* items[2] = { "GAME START", "GAME EXIT" };
	const int barW = 420;
	const int barH = 56;
	const int menuY = 400;
	const int menuStep = 80;

	for (int i = 0; i < 2; i++)
	{
		RisingUI::DrawMenuItem(
			CX - barW / 2 - RisingUI::SKEW / 2, menuY + i * menuStep,
			barW, barH, items[i], fontSub_, anim_[i], select_ == i, timer_);
	}
}
