#include <algorithm>
#include <DxLib.h>
#include "../Application.h"
#include "../Utility/AsoUtility.h"
#include "../Manager/SceneManager.h"
#include "../Manager/Camera.h"
#include "../Manager/InputManager.h"
#include "../Object/Common/Capsule.h"
#include "../Object/Common/Collider.h"
#include "../Object/SkyDome.h"
#include "../Object/Stage.h"
#include "../Object/Player.h"
#include "../Object/Planet.h"
#include "../Object/Enemy.h"
#include "../Object/Sword.h"
#include "../Object/CutEffect.h"
#include "../Renderer/PixelMaterial.h"
#include "../Renderer/PixelRenderer.h"
#include "../Renderer/SlashGlow.h"
#include "../Renderer/Shockwave.h"
#include "../Renderer/BladeTint.h"
#include "GameScene.h"

namespace
{
	// ウェーブ(敵の数を並べる。数を増やせばウェーブも増える)
	// BOSS_WAVE はボス1体のウェーブ。最後に置いて最終ウェーブをボス戦にする
	constexpr int BOSS_WAVE = -1;
	constexpr int WAVE_ENEMY_NUM[] = { 3, 5, BOSS_WAVE };
	constexpr int WAVE_NUM = sizeof(WAVE_ENEMY_NUM) / sizeof(WAVE_ENEMY_NUM[0]);

	// ボス
	constexpr int BOSS_CORE_DAMAGE = 3;          // 弱点に当てた時のダメージ(即死はしない)
	constexpr float BOSS_GAGE_WIDTH = 600.0f;    // 画面上部のHPバーの幅
	constexpr int WAVE_SPAWN_DELAY = 120;   // 「WAVE n」を出してから敵が出るまで(フレーム)
	constexpr int WAVE_MSG_FADE = 20;       // 表示のフェード(フレーム)

	constexpr float MAX_GAGE_POS = 150.0f;

	// ラインモードの射程 = 剣の長さ + この余裕(腕の長さぶん)
	// 振る前でも同じ値になるよう、構えに関係しない剣の長さを使う
	constexpr float LINE_HIT_RANGE_MARGIN = 100.0f;

	// 斬撃ラインの光(敵の上に出す線の半分の長さ)
	constexpr float SLASH_GLOW_HALF_LENGTH = 90.0f;

	constexpr float BODY_HEIGHT = 80.0f;   // 要調整

	constexpr float LINE_HIT_RADIUS = 50.0f;

	constexpr VECTOR ENEMY_CENTER_POS = { 0.0f, -10.0f, 600.0f };   // 敵の列の中心
	constexpr float  ENEMY_SPACING = 200.0f;

	// 斬撃
	constexpr float SLASH_HIT_RADIUS = 100.0f;   // 通常攻撃の当たり半径
	constexpr float CORE_HIT_RADIUS = 40.0f;     // 弱点の当たり半径
	constexpr int   HIT_STOP_CUT = 6;            // 切断時のヒットストップ
	constexpr int   HIT_STOP_DAMAGE = 3;         // ダメージ時のヒットストップ
	constexpr int   HIT_STOP_ENEMY_PARRY = 8;    // ボスに攻撃をシノギされた時のヒットストップ
	constexpr float ENEMY_PARRY_SPARK_DIST = 50.0f;   // シノギの火花を敵の中心からプレイヤー側へずらす距離

	// 被弾
	constexpr int HIT_EFFECT_FRAME = 20;
	constexpr int HIT_STOP_DAMAGED = 4;

	// スロー
	constexpr float SLOW_SCALE = 0.2f;

	// ジャストシノギ後のスロー
	constexpr int   PARRY_SLOW_FRAME = 45;     // スローの長さ(実時間フレーム)
	constexpr int   PARRY_SLOW_EASE = 15;      // 最後の何フレームで等速に戻すか
	constexpr float PARRY_SLOW_SCALE = 0.25f;  // スロー中の速さ

	// 開幕演出のフィルライト(顔を正面から照らす補助光)
	// プレイヤーのローカル座標での位置(正面やや左上。カメラは右斜め前)
	constexpr VECTOR FILL_LIGHT_LOCAL_POS = { -50.0f, 150.0f, 150.0f };
	constexpr float FILL_LIGHT_RANGE = 500.0f;
	// 距離減衰(1 / (A0 + A1*d + A2*d*d))
	constexpr float FILL_LIGHT_ATTEN0 = 0.4f;
	constexpr float FILL_LIGHT_ATTEN1 = 0.002f;
	constexpr float FILL_LIGHT_ATTEN2 = 0.0f;
	// 明るさと色(少し暖色)
	constexpr float FILL_LIGHT_POWER = 0.6f;
	constexpr COLOR_F FILL_LIGHT_COLOR = { 1.0f, 0.95f, 0.88f, 1.0f };

	// 敵の押しのけ
	constexpr float ENEMY_SEP_RADIUS = 80.0f;

	// ゴールメッセージ
	constexpr int GOAL_MSG_FRAME = 240;
	constexpr int GOAL_MSG_FADE = 30;

	// シャドウマップ
	constexpr int SHADOW_MAP_SIZE = 8192;
	constexpr VECTOR SHADOW_LIGHT_DIR = { 0.3f, -0.7f, -0.8f };
	constexpr VECTOR SHADOW_AREA_MIN = { -5000.0f, -1000.0f, -5000.0f };
	constexpr VECTOR SHADOW_AREA_MAX = { 5000.0f,  1000.0f,  5000.0f };

	// ラインモードの切断面(向きはライン、通る位置はプレイヤーの胴)
	// 肩越しカメラはプレイヤーより右後ろにあるため、カメラを通る面のままだと
	// プレイヤーの正面(剣の届く範囲)で面が横へずれて敵に当たらない。
	bool MakeLinePlane(const Player& player, VECTOR& origin, VECTOR& normal)
	{
		if (!player.GetSlashPlane(origin, normal)) return false;
		origin = VAdd(player.GetTransform().pos, VGet(0.0f, player.GetChestHeight(), 0.0f));
		return true;
	}

	// ラインモードの射程
	float GetLineReach(const Player& player)
	{
		const auto& sword = player.GetSword();
		return VSize(VSub(sword->GetTip(), sword->GetHilt())) + LINE_HIT_RANGE_MARGIN;
	}

	// ラインが敵に当たるか(振る前の表示と、振った時の判定の両方で使う)
	// size は通常の敵を1とした大きさ(大きい敵ほど当たりやすくする)
	bool IsLineHit(const VECTOR& center, const VECTOR& origin, const VECTOR& normal,
		const VECTOR& camFront, const VECTOR& playerPos, float reach, float size)
	{
		// 体が大きいぶん、ラインの幅と射程を広げる
		reach += LINE_HIT_RANGE_MARGIN * (size - 1.0f);

		// 敵の中心が切断面から一定距離以内で、前方かつ剣の届く範囲
		VECTOR toCenter = VSub(center, origin);
		float planeDist = fabsf(VDot(toCenter, normal));
		bool inFront = VDot(toCenter, camFront) > 0.0f;

		// 高さは無視して水平距離で比べる
		VECTOR toEnemy = VSub(center, playerPos);
		toEnemy.y = 0.0f;
		bool inRange = VSize(toEnemy) < reach;

		return planeDist < LINE_HIT_RADIUS * size && inFront && inRange;
	}
}

GameScene::GameScene(void)
	:
	player_(nullptr),
	skyDome_(nullptr),
	stage_(nullptr),
	mode_(MODE::MAIN),
	shadowMapHandle_(-1)
{
}

GameScene::~GameScene(void)
{
	if (goalFontHandle_ != -1) DeleteFontToHandle(goalFontHandle_);

	DeleteFillLight();

	// シャドウマップ削除
	if (shadowMapHandle_ != -1)
	{
		DeleteShadowMap(shadowMapHandle_);
		shadowMapHandle_ = -1;
	}
}

void GameScene::Init(void)
{
	InitPlayer();
	InitEnemies();
	InitStage();

	cutEffect_ = std::make_unique<CutEffect>();
	slashGlow_ = std::make_unique<SlashGlow>();
	shockwave_ = std::make_unique<Shockwave>();
	bladeTint_ = std::make_unique<BladeTint>();

	InitCamera();

	InitShadow();

	goalFontHandle_ = CreateFontToHandle(nullptr, 60, 3, DX_FONTTYPE_ANTIALIASING);
	goalMessageFrame_ = 0;
}

void GameScene::InitPlayer(void)
{
	// 木を切断できるようにしたい
	player_ = std::make_unique<Player>();
	player_->Init();
}

void GameScene::InitEnemies(void)
{
	// 敵はウェーブごとに出す(最初のウェーブは開幕演出のあと)
	enemys_.clear();
	waveIndex_ = 0;
	waveFrame_ = 0;
	waveSpawned_ = false;
}

void GameScene::UpdateWave(void)
{
	// 次のウェーブの表示中。待ち終わったら敵を出す
	if (!waveSpawned_)
	{
		++waveFrame_;
		if (waveFrame_ >= WAVE_SPAWN_DELAY)
		{
			SpawnWave(waveIndex_);
			waveSpawned_ = true;
		}
		return;
	}

	// 全滅させたら次のウェーブへ(最後のウェーブなら CheckGameEnd でクリア)
	if (enemys_.empty() && waveIndex_ + 1 < WAVE_NUM)
	{
		++waveIndex_;
		waveFrame_ = 0;
		waveSpawned_ = false;
	}
}

void GameScene::SpawnWave(int wave)
{
	const int num = WAVE_ENEMY_NUM[wave];

	// 地面の当たり判定(重力用)
	auto planet = stage_->GetPlanet(Stage::NAME::MACHINE_CITY).lock();

	// ボスのウェーブは中央にボスを1体だけ出す
	if (num == BOSS_WAVE)
	{
		auto boss = std::make_unique<Enemy>(*player_);
		boss->Init(ENEMY_CENTER_POS, Enemy::TYPE::BOSS);
		if (planet) boss->AddCollider(planet->GetTransform().collider);
		enemys_.emplace_back(std::move(boss));
		return;
	}

	// ENEMY_CENTER_POS を中心に横一列に並べる
	const float startX = ENEMY_CENTER_POS.x - ENEMY_SPACING * (num - 1) * 0.5f;
	for (int i = 0; i < num; i++)
	{
		auto e = std::make_unique<Enemy>(*player_);

		VECTOR pos = ENEMY_CENTER_POS;
		pos.x = startX + ENEMY_SPACING * i;

		e->Init(pos);
		if (planet) e->AddCollider(planet->GetTransform().collider);
		enemys_.emplace_back(std::move(e));
	}
}

void GameScene::InitStage(void)
{
	// ステージ
	stage_ = std::make_unique<Stage>(*player_);
	stage_->Init();
	stage_->ChangeStage(Stage::NAME::MACHINE_CITY);

	// スカイドーム
	skyDome_ = std::make_unique<SkyDome>(player_->GetTransform());
	skyDome_->Init();
}

void GameScene::InitCamera(void)
{
	mainCamera.SetFollow(&player_->GetTransform());
	mainCamera.ChangeMode(Camera::MODE::FOLLOW);

	// 開幕演出(顔アップ → プレイ視点)
	mainCamera.StartIntro();
}

void GameScene::InitShadow(void)
{
	// シャドウマップ作成
	shadowMapHandle_ = MakeShadowMap(SHADOW_MAP_SIZE, SHADOW_MAP_SIZE);
#ifdef _DEBUG
	if (shadowMapHandle_ == -1) { printfDx("ShadowMap 作成失敗\n"); }
#endif

	// ライトの方向 
	SetShadowMapLightDirection(shadowMapHandle_, SHADOW_LIGHT_DIR);

	// 影を描画する空間範囲
	SetShadowMapDrawArea(shadowMapHandle_, SHADOW_AREA_MIN, SHADOW_AREA_MAX);
}

void GameScene::Update(void)
{
	InputManager& ins = InputManager::GetInstance();

	UpdateDebugInput(ins);
	CheckGameEnd();
	UpdateModeChange(ins);

	// 開幕演出中はプレイヤーも敵も止める(背景とアニメーションだけ進める)
	if (mainCamera.IsIntro())
	{
		player_->UpdateIntro();
		skyDome_->Update();
		stage_->Update();
		return;
	}

	// ヒットストップ中はここで終了(演出だけ進める)
	// 衝撃波は実時間で進める(ヒットストップ・スロー中も止めない)
	shockwave_->Update();
	bladeTint_->Update(player_->IsBladeMode());

	if (UpdateHitStop()) return;

	UpdateWorld();

	// ジャストシノギが起きたらスロー開始＋衝撃波
	if (player_->ConsumeJustParry())
	{
		parrySlowFrame_ = PARRY_SLOW_FRAME;
		shockwave_->Start(player_->GetParryEffectPos());
	}

	UpdateTimers();
	CheckPlayerDamage();
	SeparateEnemies();
	UpdateSlash();
	RemoveEnemies();
	UpdateWave();

	cutEffect_->Update();
}

void GameScene::UpdateDebugInput(InputManager& ins)
{
#ifdef _DEBUG
	// シーン遷移
	if (ins.IsTrgDown(KEY_INPUT_SPACE))
	{
		SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::TITLE);
	}

	if (ins.IsTrgDown(KEY_INPUT_V))
	{
		SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::CLEAR);
	}

	// B : ボスのウェーブへスキップ(今いる敵は消して「BOSS BATTLE」表示から始める)
	if (ins.IsTrgDown(KEY_INPUT_B))
	{
		for (int i = 0; i < WAVE_NUM; ++i)
		{
			if (WAVE_ENEMY_NUM[i] != BOSS_WAVE) continue;

			enemys_.clear();
			waveIndex_ = i;
			waveFrame_ = 0;
			waveSpawned_ = false;
			break;
		}
	}

	// P : 常にジャストシノギ の ON/OFF
	if (ins.IsTrgDown(KEY_INPUT_P))
	{
		player_->SetDebugAlwaysJustParry(!player_->IsDebugAlwaysJustParry());
	}
#endif // _DEBUG
}

void GameScene::CheckGameEnd(void)
{
	// 最後のウェーブの敵を全滅させたら終了
	if (waveSpawned_ && waveIndex_ + 1 >= WAVE_NUM && enemys_.empty())
	{
		SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::CLEAR);
	}
}

void GameScene::UpdateModeChange(InputManager& ins)
{
	if (!ins.IsTrgDown(KEY_INPUT_BACKSLASH)) return;

	int tmp = (int)mode_ + 1;
	if (tmp >= (int)MODE::MAX)
	{
		tmp = 0;
	}
	mode_ = (MODE)tmp;
}

bool GameScene::UpdateHitStop(void)
{
	// ヒットストップ中はプレイヤーと敵を止める(演出だけ進める)
	if (hitStopFrame_ <= 0) return false;

	hitStopFrame_--;
	cutEffect_->Update();
	return true;
}

void GameScene::UpdateWorld(void)
{
	// 肩越しの度合いに合わせて、プレイヤー以外の時間を遅くする
	const bool isSlow = SceneManager::GetInstance().GetTimeScale() < 1.0f;
	float worldTimeScale = isSlow
		? SLOW_SCALE
		: 1.0f + (SLOW_SCALE - 1.0f) * mainCamera.GetShoulderRate();

	// ジャストシノギ後はプレイヤーも含めて全体をスロー。最後は滑らかに等速へ戻す
	const bool parrySlow = parrySlowFrame_ > 0;
	if (parrySlow)
	{
		parrySlowFrame_--;
		float rate = (std::min)(1.0f, (float)parrySlowFrame_ / PARRY_SLOW_EASE);
		float scale = 1.0f + (PARRY_SLOW_SCALE - 1.0f) * rate;
		worldTimeScale = (std::min)(worldTimeScale, scale);
	}
	const bool playerSlow = isSlow || parrySlow;

	// スロー中はプレイヤーも worldTimeAccum_ 経由。通常時はプレイヤー常に等速
	if (!playerSlow)
	{
		player_->Update();
	}

	// それ以外はスケール分だけ進める
	worldTimeAccum_ += worldTimeScale;
	while (worldTimeAccum_ >= 1.0f)
	{
		worldTimeAccum_ -= 1.0f;
		if (playerSlow) player_->Update();
		skyDome_->Update();
		stage_->Update();
		for (const auto& enemy : enemys_)
		{
			enemy->Update();
		}
	}
}

void GameScene::UpdateFillLight(void)
{
	// 演出が終わったらライトを消す
	if (!mainCamera.IsIntro())
	{
		DeleteFillLight();
		return;
	}

	if (fillLight_ == -1)
	{
		fillLight_ = CreatePointLightHandle(AsoUtility::VECTOR_ZERO,
			FILL_LIGHT_RANGE, FILL_LIGHT_ATTEN0, FILL_LIGHT_ATTEN1, FILL_LIGHT_ATTEN2);
		// 拡散光だけにする(テカりと全体の底上げはしない)
		SetLightSpcColorHandle(fillLight_, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
		SetLightAmbColorHandle(fillLight_, GetColorF(0.0f, 0.0f, 0.0f, 0.0f));
	}

	// プレイヤーの向きに合わせて顔の正面に置く
	const Transform& t = player_->GetTransform();
	SetLightPositionHandle(fillLight_, VAdd(t.pos, t.quaRot.PosAxis(FILL_LIGHT_LOCAL_POS)));

	// カメラが離れていくのに合わせてフェードアウト
	const float rate = (1.0f - mainCamera.GetIntroProgress()) * FILL_LIGHT_POWER;
	SetLightDifColorHandle(fillLight_, GetColorF(
		FILL_LIGHT_COLOR.r * rate,
		FILL_LIGHT_COLOR.g * rate,
		FILL_LIGHT_COLOR.b * rate,
		1.0f));
}

void GameScene::DeleteFillLight(void)
{
	if (fillLight_ == -1) return;
	DeleteLightHandle(fillLight_);
	fillLight_ = -1;
}

void GameScene::UpdateTimers(void)
{
	// ゴールメッセージタイマー
	if (goalMessageFrame_ < GOAL_MSG_FRAME) ++goalMessageFrame_;

	// プレイヤー被弾エフェクト
	if (playerHitEffectFrame_ > 0) --playerHitEffectFrame_;
}

void GameScene::CheckPlayerDamage(void)
{
	// HPが減っていたら被弾演出
	int curHp = player_->GetStatus().hp_;
	if (curHp < prevPlayerHp_)
	{
		playerHitEffectFrame_ = HIT_EFFECT_FRAME;
		hitStopFrame_ = HIT_STOP_DAMAGED;
	}
	prevPlayerHp_ = curHp;
}

void GameScene::SeparateEnemies(void)
{
	// 敵同士が重ならないよう押しのける
	for (int si = 0; si < (int)enemys_.size(); si++)
	{
		for (int sj = si + 1; sj < (int)enemys_.size(); sj++)
		{
			VECTOR diff = VSub(enemys_[si]->GetTransform().pos, enemys_[sj]->GetTransform().pos);
			diff.y = 0.0f;
			float dist = VSize(diff);
			if (dist < ENEMY_SEP_RADIUS && dist > 0.001f)
			{
				float push = (ENEMY_SEP_RADIUS - dist) * 0.5f;
				VECTOR pushVec = VScale(VNorm(diff), push);
				enemys_[si]->Separate(pushVec);
				enemys_[sj]->Separate(VScale(pushVec, -1.0f));
			}
		}
	}
}

// 斬撃
void GameScene::UpdateSlash(void)
{
	if (!player_->IsSlashing())
	{
		alreadyCutThisSwing_ = false;  // 振り終わったらリセット
		return;
	}

	if (alreadyCutThisSwing_) return;

	const SlashInfo info = MakeSlashInfo();

	for (const auto& enemy : enemys_)
	{
		VECTOR center = enemy->GetTransform().pos;
		center.y += BODY_HEIGHT * enemy->GetSizeRate();

		VECTOR origin, normal;
		if (!CheckSlashHit(*enemy, info, center, origin, normal)) continue;

		ApplySlashHit(*enemy, info, center, origin, normal);

		// ボスにシノギされたら斬撃は止まるので、ほかの敵には当てない
		if (!player_->IsSlashing()) break;
	}
}

GameScene::SlashInfo GameScene::MakeSlashInfo(void) const
{
	SlashInfo info{};

	// ラインモードなら、ラインから切断面を作る
	info.lineOrigin = VGet(0, 0, 0);
	info.lineNormal = VGet(0, 0, 0);
	info.useLine =
		player_->IsLineAttack() &&
		MakeLinePlane(*player_, info.lineOrigin, info.lineNormal);

	info.tip = player_->GetSword()->GetTip();
	info.hilt = player_->GetSword()->GetHilt();
	info.camFront = GetCameraFrontVector();
	info.playerPos = player_->GetTransform().pos;

	return info;
}

bool GameScene::CheckSlashHit(Enemy& enemy, const SlashInfo& info,
	const VECTOR& center, VECTOR& origin, VECTOR& normal) const
{
	if (info.useLine)
	{
		origin = info.lineOrigin;
		normal = info.lineNormal;
		return IsLineHit(center, info.lineOrigin, info.lineNormal,
			info.camFront, info.playerPos, GetLineReach(*player_), enemy.GetSizeRate());
	}

	// 通常攻撃は剣の軌跡(大きい敵ほど当たり半径を広げる)
	return VSize(VSub(info.tip, center)) < SLASH_HIT_RADIUS * enemy.GetSizeRate() &&
		player_->GetSword()->ComputeSwingPlane(origin, normal);
}

void GameScene::ApplySlashHit(Enemy& enemy, const SlashInfo& info,
	const VECTOR& center, const VECTOR& origin, const VECTOR& normal)
{
	// ボスのシノギ：弾かれたらダメージを与えず、プレイヤーが仰け反る
	{
		VECTOR toPlayer = VSub(
			VAdd(info.playerPos, VGet(0.0f, player_->GetChestHeight(), 0.0f)), center);
		VECTOR sparkPos = center;
		if (VSize(toPlayer) > 0.001f)
		{
			sparkPos = VAdd(center, VScale(VNorm(toPlayer), ENEMY_PARRY_SPARK_DIST * enemy.GetSizeRate()));
		}

		if (enemy.TryParry(info.playerPos, sparkPos))
		{
			alreadyCutThisSwing_ = true;
			player_->Deflected(enemy.GetTransform().pos);
			hitStopFrame_ = HIT_STOP_ENEMY_PARRY;
			return;
		}
	}

	// 弱点(コア)への命中判定
	const VECTOR corePos = enemy.GetCorePos();
	const float coreDist = info.useLine
		? fabsf(VDot(VSub(corePos, info.lineOrigin), info.lineNormal))
		: VSize(VSub(info.tip, corePos));
	const bool hitCore = coreDist < CORE_HIT_RADIUS;

	player_->HitProcess();
	alreadyCutThisSwing_ = true;

	// 演出の中心 = 敵の中心を切断平面へ射影した点
	VECTOR toCenter = VSub(center, origin);
	VECTOR onPlane = VSub(center, VScale(normal, VDot(toCenter, normal)));

	// 演出の向き: ラインモードならライン方向、通常なら刃の向き
	VECTOR bladeDir = info.useLine
		? VNorm(VCross(normal, info.camFront))
		: VSub(info.tip, info.hilt);

	if (hitCore && !enemy.IsBoss())
	{
		// 弱点に当たったら即切断(ボスは大ダメージだけ)
		enemy.Cut(origin, normal);
		hitStopFrame_ = HIT_STOP_CUT;
	}
	else
	{
		enemy.TakeDamage(hitCore ? BOSS_CORE_DAMAGE : 1);

		if (enemy.IsDead())
		{
			enemy.Cut(origin, normal);
			hitStopFrame_ = HIT_STOP_CUT;
		}
		else
		{
			hitStopFrame_ = HIT_STOP_DAMAGE;
		}
	}

	cutEffect_->Start(onPlane, normal, bladeDir);
}

void GameScene::RemoveEnemies(void)
{
	// 消えてよい敵を配列から取り除く
	enemys_.erase(
		std::remove_if(enemys_.begin(), enemys_.end(),
			[](const std::unique_ptr<Enemy>& e) { return e->IsRemovable(); }),
		enemys_.end());
}

void GameScene::Draw(void)
{
	// 開幕演出のフィルライト(演出が終わったら消える)
	// フェードイン中は Update が呼ばれないが、カメラの演出は進むので Draw で更新する
	UpdateFillLight();

	// シャドウマップへ書き込み
	ShadowMap_DrawSetup(shadowMapHandle_);
	player_->Draw();
	stage_->Draw();
	for (const auto& enemy : enemys_) enemy->Draw();
	ShadowMap_DrawEnd();

	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	// スカイドームは影なし
	skyDome_->Draw();

	// 影を受けるもの
	SetUseShadowMap(0, shadowMapHandle_);
	stage_->Draw();
	for (const auto& enemy : enemys_) enemy->Draw();
	player_->Draw();
	SetUseShadowMap(0, -1);   // 必ず解除

	// 斬撃モード中は画面を青くする
	// (このあとに描く斬撃の光・火花・衝撃波は元の色のまま浮き上がる)
	bladeTint_->Draw();

	// 斬撃ラインが当たる敵の上だけ光らせる
	DrawSlashGlow();

	cutEffect_->Draw();

	// ジャストシノギの衝撃波(画面を歪ませるので、3Dを描き終えた後)
	shockwave_->Draw();

	// シノギ成功時の火花・フラッシュ
	player_->DrawParryEffect();
	for (const auto& enemy : enemys_) enemy->DrawParryEffect();

	// 敵の攻撃の予兆(キラッ)
	for (const auto& enemy : enemys_) enemy->DrawWarning();

	// 2D
	DrawUI();
	if (player_->IsBladeMode()) DrawWeakPoints();
	cutEffect_->DrawScreen();
	DrawHitFlash();

#ifdef _DEBUG
	// シャドウマップの中身を左上に表示（何も映っていなければ書き込みの段階で失敗）
	//TestDrawShadowMap(shadowMapHandle_, 0, 0, 256, 256);

	// 常にジャストシノギ が ON のときだけ表示
	if (player_->IsDebugAlwaysJustParry())
	{
		DrawString(10, 264, "[DEBUG] ALWAYS JUST PARRY (P)", 0xff4040);
	}
#endif
}

void GameScene::DrawWorld(void)
{
	SetUseZBuffer3D(TRUE);
	SetWriteZBuffer3D(TRUE);

	// 背景
	skyDome_->Draw();
	stage_->Draw();

	for (const auto& enemy : enemys_)
	{
		enemy->Draw();
	}

	cutEffect_->Draw();
}

void GameScene::DrawSlashGlow(void)
{
	// 斬撃モード中(と、ラインで振っている間)だけ
	if (!player_->IsBladeMode() && !player_->IsLineAttack()) return;

	VECTOR origin, normal;
	if (!MakeLinePlane(*player_, origin, normal)) return;

	const VECTOR camFront = GetCameraFrontVector();
	const VECTOR playerPos = player_->GetTransform().pos;
	const float reach = GetLineReach(*player_);

	// 線の向き = 切断面の中で画面に沿う向き
	const VECTOR lineDir = VNorm(VCross(normal, camFront));

	for (const auto& enemy : enemys_)
	{
		// 切られた後や消える直前は元のモデルを描いていないので光らせない
		if (enemy->GetIsCut() || enemy->IsRemovable()) continue;

		const int modelId = enemy->GetTransform().modelId;

		const float size = enemy->GetSizeRate();
		VECTOR center = enemy->GetTransform().pos;
		center.y += BODY_HEIGHT * size;
		if (!IsLineHit(center, origin, normal, camFront, playerPos, reach, size)) continue;

		// 光の中心 = 敵の中心を切断面へ射影した点
		const VECTOR onPlane = VSub(center, VScale(normal, VDot(VSub(center, origin), normal)));

		slashGlow_->Draw(modelId, origin, normal, onPlane, lineDir, SLASH_GLOW_HALF_LENGTH * size);
	}
}

void GameScene::DrawWeakPoints(void) const
{
	constexpr int X_SIZE = 10;
	constexpr int Y_SIZE = 10;

	for (const auto& enemy : enemys_)
	{
		auto weakPos = ConvWorldPosToScreenPos(enemy->GetCorePos());
		const auto x1 = weakPos.x - X_SIZE / 2;
		const auto x2 = weakPos.x + X_SIZE / 2;
		const auto y1 = weakPos.y - Y_SIZE / 2;
		const auto y2 = weakPos.y + Y_SIZE / 2;
		DrawBoxAA(x1, y1, x2, y2, 0xffffff, true);
	}
}

void GameScene::DrawHitFlash(void) const
{
	// 被弾赤フラッシュ
	if (playerHitEffectFrame_ <= 0) return;

	int alpha = (int)(180.0f * playerHitEffectFrame_ / HIT_EFFECT_FRAME);
	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	DrawBox(0, 0, Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y, GetColor(255, 0, 0), TRUE);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

// UI
void GameScene::DrawUI(void)const
{
	DrawGauges();
	DrawBossGauge();
	DrawGoalMessage();
	DrawWaveMessage();
	DrawHelp();
}

void GameScene::DrawGauges(void) const
{
	const float gageX = 10.0f;
	const auto backColor = GetColor(255, 255, 255);
	const auto hpColor = GetColor(160, 0, 0);
	const auto energyColor = GetColor(160, 160, 0);

	const auto& status = player_->GetStatus();

	// HP
	float hp_rate = (float)status.hp_ / Player::MAX_HP;                 // 0.0〜1.0
	hp_rate = std::clamp(hp_rate, 0.0f, 1.0f);
	DrawBoxAA(gageX, 5, gageX + MAX_GAGE_POS, 15, backColor, TRUE);
	DrawBoxAA(gageX, 5, gageX + MAX_GAGE_POS * hp_rate, 15, hpColor, TRUE);

	// エネルギー
	float energy_rate = (float)status.energy_ / Player::MAX_ENERGY;     // 0.0〜1.0
	energy_rate = std::clamp(energy_rate, 0.0f, 1.0f);
	DrawBoxAA(gageX, 20, gageX + MAX_GAGE_POS, 30, backColor, TRUE);
	DrawBoxAA(gageX, 20, gageX + MAX_GAGE_POS * energy_rate, 30, energyColor, TRUE);
}

void GameScene::DrawBossGauge(void) const
{
	// 生きているボスがいる間だけ、画面上部中央にHPバー
	for (const auto& enemy : enemys_)
	{
		if (!enemy->IsBoss() || enemy->IsDead() || enemy->GetIsCut()) continue;

		float rate = (float)enemy->GetHp() / enemy->GetMaxHp();
		rate = std::clamp(rate, 0.0f, 1.0f);

		const float x1 = (Application::SCREEN_SIZE_X - BOSS_GAGE_WIDTH) * 0.5f;
		const float x2 = x1 + BOSS_GAGE_WIDTH;
		const float y1 = 40.0f;
		const float y2 = 56.0f;

		DrawString((int)x1, (int)y1 - 20, "BOSS", GetColor(255, 80, 80));
		DrawBoxAA(x1 - 2, y1 - 2, x2 + 2, y2 + 2, GetColor(0, 0, 0), TRUE);
		DrawBoxAA(x1, y1, x2, y2, GetColor(60, 60, 60), TRUE);
		DrawBoxAA(x1, y1, x1 + BOSS_GAGE_WIDTH * rate, y2, GetColor(200, 30, 60), TRUE);
		return;
	}
}

void GameScene::DrawGoalMessage(void) const
{
	// ゴールメッセージ（最初の GOAL_MSG_FRAME フレーム）
	if (goalMessageFrame_ >= GOAL_MSG_FRAME || goalFontHandle_ == -1) return;

	// フェードイン・アウト
	int alpha = 255;
	if (goalMessageFrame_ < GOAL_MSG_FADE)
		alpha = goalMessageFrame_ * 255 / GOAL_MSG_FADE;
	else if (goalMessageFrame_ > GOAL_MSG_FRAME - GOAL_MSG_FADE)
		alpha = (GOAL_MSG_FRAME - goalMessageFrame_) * 255 / GOAL_MSG_FADE;

	const char* msg = "";//全ての敵を倒せ";
	int w = GetDrawStringWidthToHandle(msg, (int)strlen(msg), goalFontHandle_);
	int x = (Application::SCREEN_SIZE_X - w) / 2;
	int y = Application::SCREEN_SIZE_Y / 3;

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	DrawStringToHandle(x, y - 2, msg, GetColor(0, 0, 0), goalFontHandle_);   // 影
	DrawStringToHandle(x, y, msg, GetColor(255, 220, 50), goalFontHandle_);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void GameScene::DrawWaveMessage(void) const
{
	// 左上(ゲージの下)に今のウェーブ
	DrawFormatString(10, 36, GetColor(255, 255, 255), "WAVE %d / %d", waveIndex_ + 1, WAVE_NUM);

	// 次のウェーブの敵が出るまで、画面中央に大きく表示
	if (waveSpawned_ || goalFontHandle_ == -1) return;

	// フェードイン・アウト
	int alpha = 255;
	if (waveFrame_ < WAVE_MSG_FADE)
		alpha = waveFrame_ * 255 / WAVE_MSG_FADE;
	else if (waveFrame_ > WAVE_SPAWN_DELAY - WAVE_MSG_FADE)
		alpha = (WAVE_SPAWN_DELAY - waveFrame_) * 255 / WAVE_MSG_FADE;

	const bool isBoss = WAVE_ENEMY_NUM[waveIndex_] == BOSS_WAVE;

	char msg[32];
	if (isBoss)
		snprintf(msg, sizeof(msg), "BOSS BATTLE");
	else if (waveIndex_ + 1 >= WAVE_NUM)
		snprintf(msg, sizeof(msg), "FINAL WAVE");
	else
		snprintf(msg, sizeof(msg), "WAVE %d", waveIndex_ + 1);

	int w = GetDrawStringWidthToHandle(msg, (int)strlen(msg), goalFontHandle_);
	int x = (Application::SCREEN_SIZE_X - w) / 2;
	int y = Application::SCREEN_SIZE_Y / 3;

	// ボス戦は赤で表示
	const unsigned int color = isBoss ? GetColor(255, 60, 60) : GetColor(255, 220, 50);

	SetDrawBlendMode(DX_BLENDMODE_ALPHA, alpha);
	DrawStringToHandle(x, y - 2, msg, GetColor(0, 0, 0), goalFontHandle_);   // 影
	DrawStringToHandle(x, y, msg, color, goalFontHandle_);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void GameScene::DrawHelp(void) const
{
	DrawFormatString(840, 20, 0x000000, "移動　　 ： WASD");
	DrawFormatString(840, 40, 0x000000, "カメラ　 ： 矢印キー");
	DrawFormatString(840, 60, 0x000000, "ダッシュ ： 右Shift");
	DrawFormatString(840, 80, 0x000000, "ジャンプ ： ＼(バクスラ)");
}