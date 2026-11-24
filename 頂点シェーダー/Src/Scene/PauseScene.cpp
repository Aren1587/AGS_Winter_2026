#include <DxLib.h>
#include "../Application.h"
#include "../Manager/InputManager.h"
#include "../Common/RisingUI.h"
#include "PauseScene.h"

PauseScene::PauseScene()
	: selectItem_(MENU_ITEM::RESUME)
	, isResume_(false), isGotoTitle_(false), isExit_(false)
	, isGameScene_(true), showTitleOption_(true)
{
}

PauseScene::~PauseScene()
{
	if (fontHead_ != -1) DeleteFontToHandle(fontHead_);
	if (fontItem_ != -1) DeleteFontToHandle(fontItem_);
}

void PauseScene::Init(void)
{
	selectItem_ = MENU_ITEM::RESUME;
	isResume_ = false;
	isGotoTitle_ = false;
	isExit_ = false;

	timer_ = 0;
	for (float& a : anim_) a = 0.0f;

	if (fontHead_ == -1) fontHead_ = CreateFontToHandle(NULL, 36, 3, DX_FONTTYPE_ANTIALIASING, -1);
	if (fontItem_ == -1) fontItem_ = CreateFontToHandle(NULL, 26, 2, DX_FONTTYPE_ANTIALIASING, -1);
}

void PauseScene::Update(void)
{
	timer_++;

	for (int i = 0; i < static_cast<int>(MENU_ITEM::MAX); i++)
	{
		anim_[i] = RisingUI::Approach(anim_[i], (static_cast<int>(selectItem_) == i) ? 1.0f : 0.0f, 0.22f);
	}

	InputManager& ins = InputManager::GetInstance();

	using PAD = InputManager::JOYPAD_NO;
	using BTN = InputManager::JOYPAD_BTN;
	using DIR = InputManager::JOYPAD_DIR;

	// キャンセル:ESC / パッド右ボタン(B / 〇)
	if (ins.IsTrgDown(KEY_INPUT_ESCAPE) ||
		ins.IsPadBtnTrgDown(PAD::PAD1, BTN::RIGHT))
	{
		isResume_ = true;
		return;
	}

	const int menuCount = static_cast<int>(MENU_ITEM::MAX);

	auto skipItem = [&](int idx) -> bool {
		return !showTitleOption_ && static_cast<MENU_ITEM>(idx) == MENU_ITEM::TITLE;
		};

	// 上:↑ / 十字キー上 / 左スティック上
	if (ins.IsTrgDown(KEY_INPUT_UP) || ins.IsPadDirTrgDown(PAD::PAD1, DIR::UP))
	{
		int idx = static_cast<int>(selectItem_) - 1;
		if (idx < 0) idx = menuCount - 1;
		if (skipItem(idx)) { idx--; if (idx < 0) idx = menuCount - 1; }
		selectItem_ = static_cast<MENU_ITEM>(idx);
	}
	// 下:↓ / 十字キー下 / 左スティック下
	if (ins.IsTrgDown(KEY_INPUT_DOWN) || ins.IsPadDirTrgDown(PAD::PAD1, DIR::DOWN))
	{
		int idx = static_cast<int>(selectItem_) + 1;
		if (idx >= menuCount) idx = 0;
		if (skipItem(idx)) { idx++; if (idx >= menuCount) idx = 0; }
		selectItem_ = static_cast<MENU_ITEM>(idx);
	}

	// 決定:Enter / パッド下ボタン(A / ×)
	if (ins.IsTrgDown(KEY_INPUT_RETURN) ||
		ins.IsPadBtnTrgDown(PAD::PAD1, BTN::DOWN))
	{
		switch (selectItem_)
		{
		case MENU_ITEM::RESUME: isResume_ = true; break;
		case MENU_ITEM::TITLE:  if (showTitleOption_) isGotoTitle_ = true; break;
		case MENU_ITEM::EXIT:   isExit_ = true; break;
		}
	}
}

void PauseScene::Draw(void)
{
	const int W = Application::SCREEN_SIZE_X;
	const int H = Application::SCREEN_SIZE_Y;
	const int cx = W / 2;
	const int cy = H / 2;

	RisingUI::DrawOverlay(W, H, timer_);

	const int barW = 460;
	const int barH = 60;
	const int step = 80;

	const int barX = cx - barW / 2 - RisingUI::SKEW / 2;

	RisingUI::DrawHeader(barX, cy - 190, 300, 64, "PAUSE", fontHead_, timer_);

	const char* labels[] = {
		isGameScene_ ? "ゲームに戻る" : "戻る",
		"タイトルに戻る",
		"ゲーム終了",
	};

	const int menuCount = static_cast<int>(MENU_ITEM::MAX);
	int visibleIdx = 0;

	for (int i = 0; i < menuCount; i++)
	{
		if (!showTitleOption_ && static_cast<MENU_ITEM>(i) == MENU_ITEM::TITLE) continue;

		RisingUI::DrawMenuItem(
			barX, cy - 90 + visibleIdx * step, barW, barH,
			labels[i], fontItem_, anim_[i], static_cast<int>(selectItem_) == i, timer_);
		visibleIdx++;
	}
}
