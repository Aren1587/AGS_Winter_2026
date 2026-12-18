#include <algorithm>
#include <string>
#include "../Application.h"
#include "../Utility/AsoUtility.h"
#include "../Manager/InputManager.h"
#include "../Manager/SceneManager.h"
#include "../Manager/ResourceManager.h"
#include "../Manager/Camera.h"
#include "../MeshCutter/MeshCutter.h"
#include "Common/AnimationController.h"
#include "Common/Capsule.h"
#include "Common/Collider.h"
#include "Sword.h"
#include "Planet.h"
#include "Player.h"

namespace
{
	// スピード
	constexpr float SPEED_MOVE = 5.0f;
	constexpr float SPEED_RUN = 10.0f;

	// 回転完了までの時間
	constexpr float TIME_ROT = 1.0f;

	// ジャンプ力
	constexpr float POW_JUMP = 35.0f;

	// 最大値
	constexpr int MAX_HP = 100;
	constexpr int MAX_ENERGY = 100;

	// 初期値
	constexpr int INIT_HP = 100;
	constexpr int INIT_ENERGY = 50;

	// 減少速度
	constexpr float ENERGY_MINUS_NUM = 8.0f;

	constexpr VECTOR INIT_POS = { 0.0f, -30.0f, 0.0f };
	const VECTOR INIT_ROT = { 0.0f, AsoUtility::Deg2RadF(180.0f), 0.0f };

	constexpr VECTOR INIT_POS_TOP = { 0.0f, 110.0f, 0.0f };
	constexpr VECTOR INIT_POS_DOWN = { 0.0f, 30.0f, 0.0f };

	// ジャンプボタン長押し限界
	constexpr float JUMP_BUTTON_HOLD_MAX = 5.0f;

	// アニメーションの攻撃開始時間
	constexpr float ATTACK_TIME = 30.0f;

	// アニメーションの攻撃終了時間
	constexpr float ATTACK_END_TIME = 40.0f;

	// シノギ
	constexpr int   PARRY_WINDOW = 15;        // 攻撃入力から何フレーム以内に被弾すればシノギになるか
	constexpr int   PARRY_PERFECT_WINDOW = 5; // この範囲内ならジャストシノギ
	constexpr float PARRY_DOT = 0.5f;         // 入力方向と敵方向のずれ許容(cos60°)
	constexpr int   PARRY_EFFECT_FRAME = 12;  // エフェクトの表示フレーム

	// 敵にシノギされた時の弾かれ
	constexpr int   RECOIL_FRAME = 15;        // 弾かれている時間(この間は攻撃できない)
	constexpr float RECOIL_SPEED = 9.0f;      // 弾かれた瞬間の後退速度(だんだん遅くなる)

	constexpr float LINE_LENGTH = 1200.0f;     // ラインの長さ(画面サイズより長めに)
	constexpr float LINE_CENTER_OFFSET_X = -50.0f; // 
	constexpr float MOUSE_DEAD_ZONE = 3.0f;    // 角度を更新する最小マウス移動量
	constexpr int   LINE_COLOR_CORE = 0xE0FFFF; // 中心の白っぽい青
	constexpr int   LINE_COLOR_GLOW = 0x1E90FF; // 外側の青

	// 元の斬りアニメが画面上で何度(rad)に見えるか。実機で合わせる
	constexpr float ATTACK_BASE_ANGLE = 0.0f;

	constexpr float TRAIL_LIFE = 0.25f;        // 残像が消えるまでの時間(秒)
	constexpr size_t TRAIL_MAX_POINTS = 40;    // 記録する点の上限
	constexpr float TRAIL_ROOT_RATE = 0.3f;    // 手→切っ先の何割の位置を根元にするか(小さいほど幅が広い)

	constexpr float STICK_DEAD_ZONE = 0.3f;  // スティックの入力を無視する範囲(0~1)

	// 操作キー
	constexpr int MOVE_UP_KEY =		KEY_INPUT_W;
	constexpr int MOVE_LEFT_KEY =	KEY_INPUT_A;
	constexpr int MOVE_DOWN_KEY =	KEY_INPUT_S;
	constexpr int MOVE_RIGHT_KEY =	KEY_INPUT_D;
	constexpr int RUN_KEY =			KEY_INPUT_LSHIFT;
}

Player::Player(void)
	:
	animationController_(nullptr),
	state_(STATE::NONE),
	speed_(0.0f),
	moveDir_(AsoUtility::VECTOR_ZERO),
	movePow_(AsoUtility::VECTOR_ZERO),
	movedPos_(AsoUtility::VECTOR_ZERO),
	playerRotY_(Quaternion()),
	goalQuaRot_(Quaternion()),
	stepRotTime_(0.0f),
	jumpPow_(AsoUtility::VECTOR_ZERO),
	isJump_(false),
	isAttack_(false),
	stepJump_(0.0f),
	gravHitPosDown_(AsoUtility::VECTOR_ZERO),
	gravHitPosUp_(AsoUtility::VECTOR_ZERO),
	imgShadow_(-1),
	capsule_(nullptr)
{
	status_.hp_ = INIT_HP;
	status_.energy_ = INIT_ENERGY;

	// 状態管理
	stateChanges_.emplace(STATE::NONE, std::bind(&Player::ChangeStateNone, this));
	stateChanges_.emplace(STATE::PLAY, std::bind(&Player::ChangeStatePlay, this));
	stateChanges_.emplace(STATE::DEAD, std::bind(&Player::ChangeStateDead, this));
}

Player::~Player(void)
{
}

void Player::Init(void)
{
	// モデルの基本設定
	transform_.SetModel(resMng_.LoadModelDuplicate(
		ResourceManager::SRC::PLAYER));
	//transform_.SetModel(resMng_.LoadModelDuplicate(
	//	ResourceManager::SRC::NEW_PLAYER));
	transform_.scl = VScale(AsoUtility::VECTOR_ONE, 0.8);
	transform_.pos = INIT_POS;
	transform_.quaRot = Quaternion();
	transform_.quaRotLocal =
		Quaternion::Euler(INIT_ROT);
	transform_.Update();

	// Player.mv1 does not find its texture by itself, so set it explicitly
	{
		const int tex = resMng_.Load(ResourceManager::SRC::PLAYER_TEX).handleId_;
		if (tex != -1)
		{
			const int texNum = MV1GetTextureNum(transform_.modelId);
			for (int i = 0; i < texNum; i++)
			{
				MV1SetTextureGraphHandle(transform_.modelId, i, tex, FALSE);
			}
		}
	}

	// 体の高さをモデルの骨から測る
	// (スケールやモデルを変えても、当たり判定とラインの高さが体に合うように)
	float headHeight = INIT_POS_TOP.y;
	{
		const int head = MV1SearchFrame(transform_.modelId, "mixamorig:Head");
		if (head >= 0)
			headHeight = MV1GetFramePosition(transform_.modelId, head).y - transform_.pos.y;

		const int chest = MV1SearchFrame(transform_.modelId, "mixamorig:Spine2");
		if (chest >= 0)
			chestHeight_ = MV1GetFramePosition(transform_.modelId, chest).y - transform_.pos.y;
	}

	// アニメーションの設定
	InitAnimation();

	spineFrame_ = MV1SearchFrame(transform_.modelId, "mixamorig:Spine1");

	// カプセルコライダ
	capsule_ = std::make_unique<Capsule>(transform_);
	// 上端は頭の高さ(下端は足元基準なので固定)
	capsule_->SetLocalPosTop(VGet(0.0f, (std::max)(headHeight, INIT_POS_DOWN.y), 0.0f));
	capsule_->SetLocalPosDown(INIT_POS_DOWN);
	capsule_->SetRadius(20.0f);

	// 丸影画像
	imgShadow_ = resMng_.Load(ResourceManager::SRC::PLAYER_SHADOW).handleId_;

	// 初期状態
	ChangeState(STATE::PLAY);

	sword_ = std::make_unique<Sword>();

	sword_->Init();

	// Fade-in calls Draw before the first Update, so attach the sword to the hand now
	sword_->SetFollowFrame(transform_.modelId, "mixamorig:RightHandMiddle1");
}

void Player::Update(void)
{
	// 更新ステップ
	stateUpdate_();

	sword_->Update();

	// モデル制御更新
	transform_.Update();

	// アニメーション再生
	animationController_->Update();

	ApplySlashLineToBody();

	sword_->SetFollowFrame(transform_.modelId, "mixamorig:RightHandMiddle1");
	UpdateSlashTrail();

	//status_.hp_ -= 1;
}

void Player::UpdateIntro(void)
{
	sword_->Update();

	// モデル制御更新
	transform_.Update();

	// アニメーション再生(待機モーションを流しておく)
	animationController_->Update();

	sword_->SetFollowFrame(transform_.modelId, "mixamorig:RightHandMiddle1");
}

void Player::Draw(void)
{
	// モデルの描画
	MV1DrawModel(transform_.modelId);
	sword_->Draw();
	DrawSlashTrail();
#ifdef _DEBUG
	// 剣先の確認用
	DrawSphere3D(GetSword()->GetTip(), 10, 12, 0xffff00, 0xffff00, true);
#endif

	// 丸影描画
	DrawShadow();

	//DrawSlashLine();
}

void Player::AddCollider(std::weak_ptr<Collider> collider)
{
	colliders_.push_back(collider);
}

void Player::ClearCollider(void)
{
	colliders_.clear();
}

const Capsule& Player::GetCapsule(void) const
{
	return *capsule_;
}

void Player::InitAnimation(void)
{
	std::string path = Application::PATH_MODEL + "Player/";
	animationController_ = std::make_unique<AnimationController>(transform_.modelId);
	animationController_->Add((int)ANIM_TYPE::IDLE, path + "Idle.mv1", 20.0f);
	animationController_->Add((int)ANIM_TYPE::RUN, path + "Run.mv1", 20.0f);
	animationController_->Add((int)ANIM_TYPE::FAST_RUN, path + "FastRun.mv1", 20.0f);
	animationController_->Add((int)ANIM_TYPE::JUMP, path + "Jump.mv1", 60.0f);
	animationController_->Add((int)ANIM_TYPE::WARP_PAUSE, path + "WarpPose.mv1", 60.0f);
	animationController_->Add((int)ANIM_TYPE::FLY, path + "Flying.mv1", 60.0f);
	animationController_->Add((int)ANIM_TYPE::FALLING, path + "Falling.mv1", 80.0f);
	animationController_->Add((int)ANIM_TYPE::VICTORY, path + "Victory.mv1", 60.0f);
	animationController_->Add((int)ANIM_TYPE::ATTACK, path + "Stable_Sword_Inward_Slash.mv1", 120.0f);
	animationController_->Add((int)ANIM_TYPE::FAST_ATTACK, path + "StableSwordInwardSlash.mv1", 120.0f);
	animationController_->Add((int)ANIM_TYPE::DEATH, path + "Death.mv1", 60.0f);

	animationController_->Play((int)ANIM_TYPE::IDLE);
}

void Player::ChangeState(STATE state)
{
	// 状態変更
	state_ = state;

	// 各状態遷移の初期処理
	stateChanges_[state_]();
}

void Player::ChangeStateNone(void)
{
	stateUpdate_ = std::bind(&Player::UpdateNone, this);
}

void Player::ChangeStatePlay(void)
{
	stateUpdate_ = std::bind(&Player::UpdatePlay, this);
}

void Player::ChangeStateDead(void)
{
	// 死亡後は UpdatePlay が呼ばれないので、ここで斬撃モードと攻撃を解除する
	isBladeMode_ = false;
	mainCamera.SetShoulder(false);
	SetMouseDispFlag(TRUE);
	isAttack_ = false;
	isSlashing_ = false;
	lineAttack_ = false;
	hasSlashPlane_ = false;

	animationController_->Play((int)ANIM_TYPE::DEATH, false);
	stateUpdate_ = std::bind(&Player::UpdateDead, this);
	SceneManager::GetInstance().SetTimeScale(0.2f);
	deadStartTime_ = std::chrono::system_clock::now();
	deathAnimEnded_ = false;
}

void Player::UpdateNone(void)
{
}

void Player::UpdatePlay(void)
{
	// 斬撃モード(肩越しカメラ)
	SlashAttackMode();

	// 移動処理
	ProcessMove();

	// 敵にシノギされた直後は、入力に関係なく後ろへ弾かれる
	if (recoilFrame_ > 0)
	{
		const float t = (float)recoilFrame_ / RECOIL_FRAME;   // 1 → 0
		movePow_ = VScale(recoilDir_, RECOIL_SPEED * t);
		--recoilFrame_;
	}

	// ジャンプ処理(斬撃モード中は不可)
	if (!isBladeMode_)
	{
		ProcessJump();
	}
	else
	{
		// モード解除後にジャンプの加速が再開しないようにする
		stepJump_ = JUMP_BUTTON_HOLD_MAX;
	}

	// 攻撃
	Attack();

	// 移動方向に応じた回転(斬撃モード中は向きを固定)
	if (!isBladeMode_)
	{
		Rotate();
	}
	else
	{
		// 回転の途中でもその場で止める
		goalQuaRot_ = playerRotY_;
	}

	// 重力による移動量
	CalcGravityPow();

	// 衝突判定
	Collision();

	// 回転させる
	transform_.quaRot = playerRotY_;
}

void Player::UpdateDead(void)
{
	// 3秒経ったらスロー解除
	auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(
		std::chrono::system_clock::now() - deadStartTime_).count();
	if (elapsed >= 3000)
	{
		SceneManager::GetInstance().SetTimeScale(1.0f);
	}

	// 死亡アニメ終了を検知
	if (!deathAnimEnded_ && animationController_->IsEnd())
	{
		deathAnimEnded_ = true;
		deathAnimEndTime_ = std::chrono::system_clock::now();
	}

	// アニメ終了後1秒でゲームオーバー
	if (deathAnimEnded_)
	{
		auto afterEnd = std::chrono::duration_cast<std::chrono::milliseconds>(
			std::chrono::system_clock::now() - deathAnimEndTime_).count();
		if (afterEnd >= 1000)
		{
			SceneManager::GetInstance().ChangeScene(SceneManager::SCENE_ID::GAME_OVER);
		}
	}
}

void Player::DrawShadow(void)
{
	float PLAYER_SHADOW_HEIGHT = 300.0f;
	float PLAYER_SHADOW_SIZE = 30.0f;

	int i;
	MV1_COLL_RESULT_POLY_DIM HitResDim;
	MV1_COLL_RESULT_POLY* HitRes;
	VERTEX3D Vertex[3] = { VERTEX3D(), VERTEX3D(), VERTEX3D() };
	VECTOR SlideVec;
	int ModelHandle;

	// ライティングを無効にする
	SetUseLighting(FALSE);

	// Ｚバッファを有効にする
	SetUseZBuffer3D(TRUE);

	// テクスチャアドレスモードを CLAMP にする( テクスチャの端より先は端のドットが延々続く )
	SetTextureAddressMode(DX_TEXADDRESS_CLAMP);

	// 影を落とすモデルの数だけ繰り返し
	for (const auto& c : colliders_)
	{
		// チェックするモデルは、jが0の時はステージモデル、1以上の場合はコリジョンモデル
		ModelHandle = c.lock()->modelId_;

		// プレイヤーの直下に存在する地面のポリゴンを取得
		HitResDim = MV1CollCheck_Capsule(
			ModelHandle, -1,
			transform_.pos, VAdd(transform_.pos, { 0.0f, -PLAYER_SHADOW_HEIGHT, 0.0f }), PLAYER_SHADOW_SIZE);

		// 頂点データで変化が無い部分をセット
		Vertex[0].dif = GetColorU8(255, 255, 255, 255);
		Vertex[0].spc = GetColorU8(0, 0, 0, 0);
		Vertex[0].su = 0.0f;
		Vertex[0].sv = 0.0f;
		Vertex[1] = Vertex[0];
		Vertex[2] = Vertex[0];

		// 球の直下に存在するポリゴンの数だけ繰り返し
		HitRes = HitResDim.Dim;
		for (i = 0; i < HitResDim.HitNum; i++, HitRes++)
		{
			// ポリゴンの座標は地面ポリゴンの座標
			Vertex[0].pos = HitRes->Position[0];
			Vertex[1].pos = HitRes->Position[1];
			Vertex[2].pos = HitRes->Position[2];

			// ちょっと持ち上げて重ならないようにする
			SlideVec = VScale(HitRes->Normal, 0.5f);
			Vertex[0].pos = VAdd(Vertex[0].pos, SlideVec);
			Vertex[1].pos = VAdd(Vertex[1].pos, SlideVec);
			Vertex[2].pos = VAdd(Vertex[2].pos, SlideVec);

			// ポリゴンの不透明度を設定する
			Vertex[0].dif.a = 0;
			Vertex[1].dif.a = 0;
			Vertex[2].dif.a = 0;
			if (HitRes->Position[0].y > transform_.pos.y - PLAYER_SHADOW_HEIGHT)
				Vertex[0].dif.a = static_cast<int>(roundf(128.0f * (1.0f - fabs(HitRes->Position[0].y - transform_.pos.y) / PLAYER_SHADOW_HEIGHT)));

			if (HitRes->Position[1].y > transform_.pos.y - PLAYER_SHADOW_HEIGHT)
				Vertex[1].dif.a = static_cast<int>(roundf(128.0f * (1.0f - fabs(HitRes->Position[1].y - transform_.pos.y) / PLAYER_SHADOW_HEIGHT)));

			if (HitRes->Position[2].y > transform_.pos.y - PLAYER_SHADOW_HEIGHT)
				Vertex[2].dif.a = static_cast<int>(roundf(128.0f * (1.0f - fabs(HitRes->Position[2].y - transform_.pos.y) / PLAYER_SHADOW_HEIGHT)));

			// ＵＶ値は地面ポリゴンとプレイヤーの相対座標から割り出す
			Vertex[0].u = (HitRes->Position[0].x - transform_.pos.x) / (PLAYER_SHADOW_SIZE * 2.0f) + 0.5f;
			Vertex[0].v = (HitRes->Position[0].z - transform_.pos.z) / (PLAYER_SHADOW_SIZE * 2.0f) + 0.5f;
			Vertex[1].u = (HitRes->Position[1].x - transform_.pos.x) / (PLAYER_SHADOW_SIZE * 2.0f) + 0.5f;
			Vertex[1].v = (HitRes->Position[1].z - transform_.pos.z) / (PLAYER_SHADOW_SIZE * 2.0f) + 0.5f;
			Vertex[2].u = (HitRes->Position[2].x - transform_.pos.x) / (PLAYER_SHADOW_SIZE * 2.0f) + 0.5f;
			Vertex[2].v = (HitRes->Position[2].z - transform_.pos.z) / (PLAYER_SHADOW_SIZE * 2.0f) + 0.5f;

			// 影ポリゴンを描画
			DrawPolygon3D(Vertex, 1, imgShadow_, TRUE);
		}

		// 検出した地面ポリゴン情報の後始末
		MV1CollResultPolyDimTerminate(HitResDim);
	}

	// ライティングを有効にする
	SetUseLighting(TRUE);

	// Ｚバッファを無効にする
	SetUseZBuffer3D(FALSE);
}

void Player::ProcessMove(void)
{
	auto& ins = InputManager::GetInstance();

	// 移動量をゼロ
	movePow_ = AsoUtility::VECTOR_ZERO;

	// 斬撃モード中は移動も向きの変更もしない
	if (isBladeMode_)
	{
		if (!isAttack_ && !isJump_ && IsEndLanding())
		{
			animationController_->Play((int)ANIM_TYPE::IDLE);
		}
		return;
	}

	// X軸回転を除いた、重力方向に垂直なカメラ角度(XZ平面)を取得
	Quaternion cameraRot = mainCamera.GetQuaRotOutX();

	// 回転したい角度
	double rotRad = 0;

	VECTOR dir = AsoUtility::VECTOR_ZERO;

	// 接続しているゲームパッド1の情報取得
	InputManager::JOYPAD_IN_STATE padState =
		InputManager::GetInstance().GetJPadInputState(InputManager::JOYPAD_NO::PAD1);

	// カメラ方向に前進したい
	if (ins.IsNew(MOVE_UP_KEY))
	{
		rotRad = AsoUtility::Deg2RadD(0.0);
		dir = cameraRot.GetForward();
	}

	// カメラ方向から後退したい
	if (ins.IsNew(MOVE_DOWN_KEY))
	{
		rotRad = AsoUtility::Deg2RadD(180.0);
		dir = cameraRot.GetBack();
	}

	// カメラ方向から右側へ移動したい
	if (ins.IsNew(MOVE_RIGHT_KEY))
	{
		rotRad = AsoUtility::Deg2RadD(90.0);
		dir = cameraRot.GetRight();
	}

	// カメラ方向から左側へ移動したい
	if (ins.IsNew(MOVE_LEFT_KEY))
	{
		rotRad = AsoUtility::Deg2RadD(270.0);
		dir = cameraRot.GetLeft();
	}

	// パッド(左スティック)：カメラ基準で移動
	float lx = padState.AKeyLX / 1000.0f;   // 右が+
	float ly = -padState.AKeyLY / 1000.0f;  // 上(前)が+ になるよう反転

	// デッドゾーン(ベクトル長で判定)
	float len = sqrtf(lx * lx + ly * ly);
	if (len > 0.2f)
	{
		// 斜め入力で1を超えないように正規化
		if (len > 1.0f)
		{
			lx /= len;
			ly /= len;
		}

		// カメラの右方向 * 横入力 + カメラの前方向 * 縦入力
		VECTOR right = cameraRot.GetRight();
		VECTOR forward = cameraRot.GetForward();
		dir = VAdd(VScale(right, lx), VScale(forward, ly));

		// カメラ前方向を0度とした、スティックの傾き角度
		// (キーボードの D=90度, S=180度, A=270度 と同じ基準)
		rotRad = atan2((double)lx, (double)ly);
	}

	if (!AsoUtility::EqualsVZero(dir) && (isJump_ || IsEndLanding())) {

		// 移動処理
		speed_ = SPEED_MOVE;
		if (ins.IsNew(RUN_KEY) ||
			InputManager::GetInstance().IsPadBtnNew(
				InputManager::JOYPAD_NO::PAD1, InputManager::JOYPAD_BTN::DOWN))
		{
			speed_ = SPEED_RUN;
		}
		moveDir_ = dir;
		movePow_ = VScale(dir, speed_);

		// 回転処理
		SetGoalRotate(rotRad);

		if (!isAttack_ && !isJump_ && IsEndLanding())
		{
			// アニメーション
			if (ins.IsNew(RUN_KEY) ||
				InputManager::GetInstance().IsPadBtnNew(
					InputManager::JOYPAD_NO::PAD1, InputManager::JOYPAD_BTN::DOWN))
			{
				animationController_->Play((int)ANIM_TYPE::FAST_RUN);
			}
			else
			{
				animationController_->Play((int)ANIM_TYPE::RUN);
			}
		}
		
	}
	else
	{
		if (!isAttack_ && !isJump_ && IsEndLanding())
		{
			animationController_->Play((int)ANIM_TYPE::IDLE);
		}
	}
}

void Player::ProcessJump(void)
{
	bool isHit = CheckHitKey(KEY_INPUT_BACKSLASH);

	// ジャンプ
	if (isHit && (isJump_ || IsEndLanding()))
	{

		if (!isJump_)
		{
			// 無理やりアニメーション
			animationController_->Play((int)ANIM_TYPE::JUMP, true, 13.0f, 25.0f);
			animationController_->SetEndLoop(23.0f, 25.0f, 5.0f);
		}

		isJump_ = true;

		// ジャンプの入力受付時間をヘラス
		stepJump_ += scnMng_.GetDeltaTime();
		if (stepJump_ < JUMP_BUTTON_HOLD_MAX)
		{
			jumpPow_ = VScale(AsoUtility::DIR_U, POW_JUMP);
		}

	}

	// ボタンを離したらジャンプ力に加算しない
	if (!isHit)
	{
		stepJump_ = JUMP_BUTTON_HOLD_MAX;
	}

}

void Player::Attack(void)
{
	// シノギの受付時間を進める
	if (parryFrame_ >= 0 && ++parryFrame_ > PARRY_WINDOW) parryFrame_ = -1;
	if (parryEffectTimer_ > 0) --parryEffectTimer_;

	// 接続しているゲームパッド1の情報取得
	InputManager::JOYPAD_IN_STATE padState =
		InputManager::GetInstance().GetJPadInputState(InputManager::JOYPAD_NO::PAD1);

	// 敵にシノギされて弾かれている間は攻撃できない
	if (recoilFrame_ <= 0 && (
		InputManager::GetInstance().IsTrgDown(KEY_INPUT_E) ||
		InputManager::GetInstance().IsTrgMouseLeft() ||
		InputManager::GetInstance().IsPadBtnTrgDown(
			InputManager::JOYPAD_NO::PAD1,InputManager::JOYPAD_BTN::LEFT)))
	{
		// 押す前から攻撃中だったか (連打でシノギ受付をリセットさせないため)
		const bool wasAttacking = isAttack_;

		animationController_->Play((int)ANIM_TYPE::ATTACK, false);
		isAttack_ = true;

		// シノギ受付：攻撃ボタン + 移動入力(敵の方向へ)
		// 斬撃モード中は移動入力がないので受け付けない
		// 攻撃中の押し直しでは受付を始めない (連打で受付時間が延び続けるのを防ぐ)
		if (!wasAttacking && !isBladeMode_ && !AsoUtility::EqualsVZero(movePow_))
		{
			parryDir_ = VNorm(VGet(movePow_.x, 0.0f, movePow_.z));
			parryFrame_ = 0;
		}

		// 斬撃モード中ならラインの角度を固定して使う
		lineAttack_ = isBladeMode_;
		attackLineAngle_ = slashLineAngle_;
		if (isBladeMode_)
			hasSlashPlane_ = BuildSlashPlane(slashLineAngle_, slashPlaneOrigin_, slashPlaneNormal_);
	}

	if (animationController_->IsEnd())
	{
		isAttack_ = false;
		isSlashing_ = false;
		lineAttack_ = false;
		hasSlashPlane_ = false;
	}

	if (!isAttack_) return;
	// ↓攻撃している

	attackTimer_ = animationController_->GetTime();

	bool attackEnd = attackTimer_ >= ATTACK_END_TIME;

	if (!isSlashing_)
	{
		if (attackTimer_ >= ATTACK_TIME)
		{
			isSlashing_ = true;
		}
	}
}

bool Player::BuildSlashPlane(float a, VECTOR& o, VECTOR& n) const
{
	float cx = Application::SCREEN_SIZE_X / 2.0f + LINE_CENTER_OFFSET_X;
	float cy = Application::SCREEN_SIZE_Y / 2.0f;
	float vx = cosf(a) * LINE_LENGTH * 0.5f;
	float vy = sinf(a) * LINE_LENGTH * 0.5f;
	return MeshCutter::ComputePlaneFromDrag(
		(int)(cx - vx), (int)(cy - vy),
		(int)(cx + vx), (int)(cy + vy), o, n);
}

bool Player::GetSlashPlane(VECTOR& outOrigin, VECTOR& outNormal) const
{
	if (lineAttack_)
	{
		// 攻撃中はクリック時に確定した平面をそのまま返す
		if (!hasSlashPlane_) return false;
		outOrigin = slashPlaneOrigin_;
		outNormal = slashPlaneNormal_;
		return true;
	}
	return BuildSlashPlane(slashLineAngle_, outOrigin, outNormal);
}

void Player::HitProcess()
{
	status_.energy_ = MAX_ENERGY;
}

Player::PARRY_RESULT Player::TryParry(const VECTOR& attackerPos)
{
#ifdef _DEBUG
	// デバッグ用：入力がなくても、ちょうどいいタイミングで敵の方へ入力したことにする
	if (debugAlwaysJustParry_ && state_ != STATE::DEAD)
	{
		VECTOR toAttacker = VSub(attackerPos, transform_.pos);
		toAttacker.y = 0.0f;
		if (VSize(toAttacker) >= 0.001f)
		{
			parryDir_ = VNorm(toAttacker);
			parryFrame_ = 0;
		}
	}
#endif // _DEBUG

	if (state_ == STATE::DEAD || parryFrame_ < 0) return PARRY_RESULT::NONE;

	// 入力方向が攻撃者の方を向いているか
	VECTOR toEnemy = VSub(attackerPos, transform_.pos);
	toEnemy.y = 0.0f;
	if (VSize(toEnemy) < 0.001f) return PARRY_RESULT::NONE;
	toEnemy = VNorm(toEnemy);
	if (VDot(toEnemy, parryDir_) < PARRY_DOT) return PARRY_RESULT::NONE;

	PARRY_RESULT result = (parryFrame_ <= PARRY_PERFECT_WINDOW)
		? PARRY_RESULT::PERFECT
		: PARRY_RESULT::NORMAL;

	// 1回の入力で1回だけ
	parryFrame_ = -1;

	// エフェクト(剣と敵の間に火花)
	parryPerfect_ = (result == PARRY_RESULT::PERFECT);
	if (parryPerfect_) justParried_ = true;
	parryEffectTimer_ = PARRY_EFFECT_FRAME;
	parryEffectPos_ = sword_->GetTip();

	// 成功したらエネルギー回復(ジャストは全回復)
	status_.energy_ = parryPerfect_
		? (float)MAX_ENERGY
		: (std::min)((float)MAX_ENERGY, status_.energy_ + 20.0f);

	return result;
}

void Player::Deflected(const VECTOR& attackerPos)
{
	if (state_ == STATE::DEAD) return;

	// 攻撃を中断(次のフレームから移動・待機のアニメに戻る)
	isAttack_ = false;
	isSlashing_ = false;
	lineAttack_ = false;
	hasSlashPlane_ = false;
	parryFrame_ = -1;
	animationController_->Play((int)ANIM_TYPE::IDLE);

	// 攻撃者と反対の方向へ弾かれる
	VECTOR away = VSub(transform_.pos, attackerPos);
	away.y = 0.0f;
	recoilDir_ = (VSize(away) < 0.001f) ? VGet(0, 0, 0) : VNorm(away);
	recoilFrame_ = RECOIL_FRAME;
}

void Player::DrawParryEffect(void) const
{
	if (parryEffectTimer_ <= 0) return;

	// ジャストシノギの演出は衝撃波(Shockwave)が担当する
	if (parryPerfect_) return;

	float t = parryEffectTimer_ / (float)PARRY_EFFECT_FRAME;   // 1 → 0
	int col = parryPerfect_ ? 0xFFFFFF : 0xFFC040;
	float r = (parryPerfect_ ? 60.0f : 35.0f) * (1.5f - t);

	SetUseLighting(FALSE);
	SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * t));
	DrawSphere3D(parryEffectPos_, r, 12, col, col, TRUE);

	// ジャストは画面を白く光らせる
	if (parryPerfect_)
	{
		SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(120 * t));
		DrawBox(0, 0, Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y, 0xFFFFFF, TRUE);
	}
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetUseLighting(TRUE);
}

void Player::TakeDamage(int damage)
{
	if (state_ == STATE::DEAD) return;
	status_.hp_ -= damage;
	if (status_.hp_ <= 0)
	{
		status_.hp_ = 0;
		ChangeState(STATE::DEAD);
	}
}

void Player::ApplySlashLineToBody(void)
{
	if (spineFrame_ < 0) return;

	// 攻撃中だけ補正を効かせ、出入りは滑らかにする
	float target = lineAttack_ ? 1.0f : 0.0f;
	lineBlend_ += (target - lineBlend_) * 0.2f;

	MV1ResetFrameUserLocalMatrix(transform_.modelId, spineFrame_);
	if (lineBlend_ < 0.01f) return;

	// ラインは向きの区別がないので -90°~90° に畳む
	float a = attackLineAngle_;
	if (a > DX_PI_F * 0.5f)       a -= DX_PI_F;
	else if (a < -DX_PI_F * 0.5f) a += DX_PI_F;

	float roll = -(a - ATTACK_BASE_ANGLE) * lineBlend_;

	// 画面に垂直な軸(カメラ前方向)まわりの回転をワールドで作り、
	// 親フレームのローカル空間へ変換する
	MATRIX rotW = MGetRotAxis(GetCameraFrontVector(), roll);

	int parent = MV1GetFrameParent(transform_.modelId, spineFrame_);
	MATRIX pw = MV1GetFrameLocalWorldMatrix(transform_.modelId, parent);
	pw.m[3][0] = pw.m[3][1] = pw.m[3][2] = 0.0f;   // 平行移動は除く

	MATRIX user = MMult(MMult(pw, rotW), MInverse(pw));
	MV1SetFrameUserLocalMatrix(transform_.modelId, spineFrame_, user);
}

void Player::SlashAttackMode(void)
{
	// Qキーを押している間、肩越しカメラ
	bool isSlashMode = 
		(InputManager::GetInstance().IsNew(KEY_INPUT_Q) || 
			InputManager::GetInstance().IsPadBtnNew(
				InputManager::JOYPAD_NO::PAD1, InputManager::JOYPAD_BTN::L_TRIGGER))
		&& status_.energy_ > 0;
	mainCamera.SetShoulder(isSlashMode);

	// モード開始時にマウスを中央へ戻して基準を作る
	if (isSlashMode && !isBladeMode_)
	{
		// 斬撃モードに入る
		SetMouseDispFlag(FALSE);
		SetMousePoint(Application::SCREEN_SIZE_X / 2, Application::SCREEN_SIZE_Y / 2);
	}
	if (!isSlashMode && isBladeMode_)
	{
		// 斬撃モード終了
		SetMouseDispFlag(TRUE);
	}
	isBladeMode_ = isSlashMode;

	if (isBladeMode_)
	{
		UpdateSlashLine();
	}
}

void Player::UpdateSlashLine(void)
{
	// 長く入力するとエネルギーゲージが減少する
	status_.energy_ -= ENERGY_MINUS_NUM * (1.0f / 60.0f);

	// マウス(今まで通り)
	int cx = Application::SCREEN_SIZE_X / 2;
	int cy = Application::SCREEN_SIZE_Y / 2;
	int mx, my;
	GetMousePoint(&mx, &my);
	float dx = static_cast<float>(mx - cx);
	float dy = static_cast<float>(my - cy);
	SetMousePoint(cx, cy);

	if (dx * dx + dy * dy > MOUSE_DEAD_ZONE * MOUSE_DEAD_ZONE)
	{
		slashLineAngle_ = atan2f(dy, dx);
	}

	// パッド右スティック
	InputManager::JOYPAD_IN_STATE pad =
		InputManager::GetInstance().GetJPadInputState(InputManager::JOYPAD_NO::PAD1);

	float rx = pad.AKeyRX / 1000.0f;   // 右が+
	float ry = pad.AKeyRY / 1000.0f;   // 下が+(画面のY軸と同じ向き)

	if (rx * rx + ry * ry > STICK_DEAD_ZONE * STICK_DEAD_ZONE)
	{
		// 傾けた方向にラインを向ける
		slashLineAngle_ = atan2f(ry, rx);
	}
}

void Player::UpdateSlashTrail(void)
{
	float dt = scnMng_.GetDeltaTime();

	// 経過時間を進めて、寿命切れを古い順に消す
	for (auto& p : slashTrail_) p.age += dt;
	while (!slashTrail_.empty() && slashTrail_.front().age > TRAIL_LIFE)
	{
		slashTrail_.pop_front();
	}

	// 斬っている間だけ新しい点を記録する
	if (isSlashing_)
	{
		VECTOR hilt = GetSword()->GetHilt();
		VECTOR tip = GetSword()->GetTip();
		VECTOR base = VAdd(hilt, VScale(VSub(tip, hilt), TRAIL_ROOT_RATE));

		slashTrail_.push_back({ base, tip, 0.0f });
		if (slashTrail_.size() > TRAIL_MAX_POINTS) slashTrail_.pop_front();
	}
}

void Player::DrawSlashTrail(void)
{
	if (slashTrail_.size() < 2) return;

	std::vector<VERTEX3D> vtx;
	vtx.reserve(slashTrail_.size() * 2);

	for (const auto& p : slashTrail_)
	{
		// 1.0(新しい)→0.0(古い)。二乗で消え際を急にする
		float t = 1.0f - p.age / TRAIL_LIFE;
		t = std::clamp(t, 0.0f, 1.0f);
		t *= t;

		// 切っ先は白っぽく、根元側は青く。加算ブレンドなので色の強さで消す
		VERTEX3D v = {};
		v.norm = VGet(0.0f, 0.0f, -1.0f);
		v.spc = GetColorU8(0, 0, 0, 0);

		v.pos = p.tip;
		v.dif = GetColorU8((int)(224 * t), (int)(255 * t), (int)(255 * t), 30);
		vtx.push_back(v);

		v.pos = p.base;
		v.dif = GetColorU8((int)(30 * t), (int)(144 * t), (int)(255 * t), 30);
		vtx.push_back(v);
	}

	SetUseLighting(FALSE);
	SetUseBackCulling(DX_CULLING_NONE);   // 裏からも見えるように
	SetWriteZBuffer3D(FALSE);             // 後ろのものを隠さない
	SetDrawBlendMode(DX_BLENDMODE_ADD, 255);

	DrawPrimitive3D(vtx.data(), (int)vtx.size(),
		DX_PRIMTYPE_TRIANGLESTRIP, DX_NONE_GRAPH, FALSE);

	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	SetWriteZBuffer3D(TRUE);
	SetUseBackCulling(DX_CULLING_LEFT);
	SetUseLighting(TRUE);
}

void Player::DrawSlashLine(void)
{
	if (!isBladeMode_) return;

	float cx = Application::SCREEN_SIZE_X / 2.0f + LINE_CENTER_OFFSET_X;
	float cy = Application::SCREEN_SIZE_Y / 2.0f;
	float vx = cosf(slashLineAngle_) * LINE_LENGTH * 0.5f;
	float vy = sinf(slashLineAngle_) * LINE_LENGTH * 0.5f;

	// 加算合成で発光っぽく:太い青 → 細い白の順に重ねる
	SetDrawBlendMode(DX_BLENDMODE_ADD, 50);
	DrawLineAA(cx - vx, cy - vy, cx + vx, cy + vy, LINE_COLOR_GLOW, 10.0f);
	DrawLineAA(cx - vx, cy - vy, cx + vx, cy + vy, LINE_COLOR_GLOW, 5.0f);
	DrawLineAA(cx - vx, cy - vy, cx + vx, cy + vy, LINE_COLOR_CORE, 2.0f);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void Player::DrawSlashFlash(void)
{
	if (!isAttack_) return;

	float cx = Application::SCREEN_SIZE_X / 2.0f;
	float cy = Application::SCREEN_SIZE_Y / 2.0f;
	float vx = cosf(slashLineAngle_) * LINE_LENGTH * 0.5f;
	float vy = sinf(slashLineAngle_) * LINE_LENGTH * 0.5f;

	SetDrawBlendMode(DX_BLENDMODE_ADD, 50);
	DrawLineAA(cx - vx, cy - vy, cx + vx, cy + vy, LINE_COLOR_GLOW, 10.0f);
	DrawLineAA(cx - vx, cy - vy, cx + vx, cy + vy, LINE_COLOR_GLOW, 5.0f);
	DrawLineAA(cx - vx, cy - vy, cx + vx, cy + vy, LINE_COLOR_CORE, 2.0f);
	SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void Player::SetGoalRotate(double rotRad)
{
	VECTOR cameraRot = mainCamera.GetAngles();
	Quaternion axis = Quaternion::AngleAxis((double)cameraRot.y + rotRad, AsoUtility::AXIS_Y);

	// 現在設定されている回転との角度差を取る
	double angleDiff = Quaternion::Angle(axis, goalQuaRot_);

	// しきい値
	if (angleDiff > 0.1)
	{
		stepRotTime_ = TIME_ROT;
	}

	goalQuaRot_ = axis;
}

void Player::Rotate(void)
{
	stepRotTime_ -= scnMng_.GetDeltaTime();

	// 回転の球面補間
	playerRotY_ = Quaternion::Slerp(
		playerRotY_, goalQuaRot_, (TIME_ROT - stepRotTime_) / TIME_ROT);
}

void Player::Collision(void)
{
	// 現在座標を起点に移動後座標を決める
	movedPos_ = VAdd(transform_.pos, movePow_);

	// ステージの範囲から出ないようにする
	movedPos_ = Stage::ClampToArea(movedPos_, capsule_->GetRadius());

	// 衝突(カプセル)
	CollisionCapsule();

	// 衝突(重力)
	CollisionGravity();

	// 押し出しで範囲外に出た場合も戻す
	movedPos_ = Stage::ClampToArea(movedPos_, capsule_->GetRadius());

	// 移動
	transform_.pos = movedPos_;
}

void Player::CollisionGravity(void)
{
	// ジャンプ量を加算
	movedPos_ = VAdd(movedPos_, jumpPow_);

	// 重力方向
	VECTOR dirGravity = AsoUtility::DIR_D;

	// 重力方向の反対
	VECTOR dirUpGravity = AsoUtility::DIR_U;

	// 重力の強さ
	float gravityPow = Planet::DEFAULT_GRAVITY_POW;

	float checkPow = 10.0f;
	gravHitPosUp_ = VAdd(movedPos_, VScale(dirUpGravity, gravityPow));
	gravHitPosUp_ = VAdd(gravHitPosUp_, VScale(dirUpGravity, checkPow * 2.0f));
	gravHitPosDown_ = VAdd(movedPos_, VScale(dirGravity, checkPow));
	for (const auto& c : colliders_)
	{
		// 地面との衝突
		auto hit = MV1CollCheck_Line(
			c.lock()->modelId_, -1, gravHitPosUp_, gravHitPosDown_);

		// 最初は上の行のように実装して、木の上に登ってしまうことを確認する
		//if (hit.HitFlag > 0)
		if (hit.HitFlag > 0 && VDot(dirGravity, jumpPow_) > 0.9f)
		{

			// 衝突地点から、少し上に移動
			movedPos_ = VAdd(hit.HitPosition, VScale(dirUpGravity, 2.0f));

			// ジャンプリセット
			jumpPow_ = AsoUtility::VECTOR_ZERO;
			stepJump_ = 0.0f;

			if (isJump_)
			{
				// 着地モーション
				animationController_->Play(
					(int)ANIM_TYPE::JUMP, false, 29.0f, 45.0f, false, true);
			}

			isJump_ = false;
		}
	}
}

void Player::CollisionCapsule(void)
{
	// カプセルを移動させる
	Transform trans = Transform(transform_);
	trans.pos = movedPos_;
	trans.Update();
	Capsule cap = Capsule(*capsule_, trans);

	// カプセルとの衝突判定
	for (const auto& c : colliders_)
	{
		auto hits = MV1CollCheck_Capsule(
			c.lock()->modelId_, -1,
			cap.GetPosTop(), cap.GetPosDown(), cap.GetRadius());

		for (int i = 0; i < hits.HitNum; i++)
		{
			auto hit = hits.Dim[i];

			for (int tryCnt = 0; tryCnt < 10; tryCnt++)
			{

				int pHit = HitCheck_Capsule_Triangle(
					cap.GetPosTop(), cap.GetPosDown(), cap.GetRadius(),
					hit.Position[0], hit.Position[1], hit.Position[2]);

				if (pHit)
				{
					movedPos_ = VAdd(movedPos_, VScale(hit.Normal, 1.0f));
					// カプセルを移動させる
					trans.pos = movedPos_;
					trans.Update();
					continue;
				}
				break;
			}
		}
		// 検出した地面ポリゴン情報の後始末
		MV1CollResultPolyDimTerminate(hits);
	}
}

void Player::CalcGravityPow(void)
{
	// 重力方向
	VECTOR dirGravity = AsoUtility::DIR_D;

	// 重力の強さ
	float gravityPow = Planet::DEFAULT_GRAVITY_POW;

	// 重力
	VECTOR gravity = VScale(dirGravity, gravityPow);
	jumpPow_ = VAdd(jumpPow_, gravity);

	// 最初は実装しない。地面と突き抜けることを確認する。
	// 内積
	float dot = VDot(dirGravity, jumpPow_);
	if (dot >= 0.0f)
	{
		// 重力方向と反対方向(マイナス)でなければ、ジャンプ力を無くす
		jumpPow_ = gravity;
	}
}

bool Player::IsEndLanding(void)
{
	bool ret = true;

	// アニメーションがジャンプではない
	if (animationController_->GetPlayType() != (int)ANIM_TYPE::JUMP)
	{
		return ret;
	}

	// アニメーションが終了しているか
	if (animationController_->IsEnd())
	{
		return ret;
	}

	return false;
}