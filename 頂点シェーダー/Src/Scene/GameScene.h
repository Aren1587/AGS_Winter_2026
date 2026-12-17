#pragma once

#include <memory>
#include <vector>
#include <DxLib.h>
#include "SceneBase.h"
class Stage;
class SkyDome;
class Player;
class Enemy;
class PixelMaterial;
class PixelRenderer;
class CutEffect;
class SlashGlow;
class Shockwave;
class BladeTint;
class InputManager;

class GameScene : public SceneBase
{
public:

	// ポストエフェクトモード
	enum class MODE
	{
		MAIN,
		MONO,
		SCAN,
		LENS,
		VINE,
		MAX
	};

	// コンストラクタ
	GameScene(void);

	// デストラクタ
	~GameScene(void);

	void Init(void) override;
	void Update(void) override;
	void Draw(void) override;
	void DrawUI(void)const;

private:

	// 1回の斬撃判定で共通して使う情報
	struct SlashInfo
	{
		bool   useLine;      // ラインモードで判定するか
		VECTOR lineOrigin;   // ラインの切断面の原点
		VECTOR lineNormal;   // ラインの切断面の法線
		VECTOR tip;          // 剣先
		VECTOR hilt;         // 柄
		VECTOR camFront;     // カメラ前方
		VECTOR playerPos;    // プレイヤー位置
	};

	// 初期化
	void InitPlayer(void);
	void InitEnemies(void);
	void InitStage(void);
	void InitCamera(void);
	void InitShadow(void);

	// 更新
	void UpdateDebugInput(InputManager& ins);
	void CheckGameEnd(void);
	void UpdateModeChange(InputManager& ins);
	bool UpdateHitStop(void);
	void UpdateWorld(void);
	void UpdateTimers(void);
	void UpdateFillLight(void);
	void DeleteFillLight(void);
	void CheckPlayerDamage(void);
	void SeparateEnemies(void);

	// 斬撃
	void UpdateSlash(void);
	SlashInfo MakeSlashInfo(void) const;
	bool CheckSlashHit(Enemy& enemy, const SlashInfo& info, const VECTOR& center, VECTOR& origin, VECTOR& normal) const;
	void ApplySlashHit(Enemy& enemy, const SlashInfo& info, const VECTOR& center, const VECTOR& origin, const VECTOR& normal);

	void RemoveEnemies(void);

	// ウェーブ
	void UpdateWave(void);
	void SpawnWave(int wave);
	void DrawWaveMessage(void) const;

	// 描画
	void DrawWorld(void);
	void DrawWeakPoints(void) const;
	void DrawSlashGlow(void);
	void DrawHitFlash(void) const;

	// UI
	void DrawGauges(void) const;
	void DrawBossGauge(void) const;
	void DrawGoalMessage(void) const;
	void DrawHelp(void) const;

	// ステージ
	std::unique_ptr<Stage> stage_;

	// スカイドーム
	std::unique_ptr<SkyDome> skyDome_;

	// プレイヤー
	std::unique_ptr<Player> player_;
	std::vector<std::unique_ptr<Enemy>> enemys_;

	std::unique_ptr<CutEffect> cutEffect_;

	// 斬撃ラインが敵を横切る所を光らせる
	std::unique_ptr<SlashGlow> slashGlow_;
	std::unique_ptr<Shockwave> shockwave_;   // ジャストシノギの衝撃波
	std::unique_ptr<BladeTint> bladeTint_;   // 斬撃モード中の画面の色
	// ウェーブ
	int  waveIndex_ = 0;        // 今のウェーブ(0始まり)
	int  waveFrame_ = 0;        // ウェーブ開始からの経過フレーム
	bool waveSpawned_ = false;  // 今のウェーブの敵を出したか

	int hitStopFrame_ = 0;

	// ポストエフェクトモード
	MODE mode_;

	int shadowMapHandle_;
	int fillLight_ = -1;

	bool alreadyCutThisSwing_ = false;

	int playerHitEffectFrame_ = 0;
	int prevPlayerHp_ = 100;

	int goalFontHandle_ = -1;
	int goalMessageFrame_ = 0;

	float worldTimeAccum_ = 0.0f;   // プレイヤー以外の時間の貯金

	int parrySlowFrame_ = 0;        // ジャストシノギ後のスロー残りフレーム
};