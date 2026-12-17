#pragma once

#include <memory>
#include <vector>
#include <map>
#include <functional>
#include <deque>
#include <chrono>
#include <DxLib.h>

#include "ActorBase.h"

class AnimationController;
class Collider;
class Capsule;
class Sword;

class Player : public ActorBase
{
public:

	struct Status
	{
		int hp_;
		float energy_;
	};

	// 状態
	enum class STATE
	{
		NONE,
		PLAY,
		WARP_RESERVE,
		WARP_MOVE,
		DEAD,
		VICTORY,
		END
	};

	// アニメーション種別
	enum class ANIM_TYPE
	{
		IDLE,
		RUN,
		FAST_RUN,
		JUMP,
		WARP_PAUSE,
		FLY,
		FALLING,
		VICTORY,
		ATTACK,
		FAST_ATTACK,
		DEATH,
	};

	// 最大値
	static constexpr int MAX_HP = 100;
	static constexpr int MAX_ENERGY = 100;

	// コンストラクタ
	Player(void);

	// デストラクタ
	~Player(void);

	void Init(void) override;
	void Update(void) override;
	void Draw(void) override;

	// 開幕演出中の更新(操作・移動はせず、アニメーションだけ進める)
	void UpdateIntro(void);

	// 衝突判定に用いられるコライダ制御
	void AddCollider(std::weak_ptr<Collider> collider);
	void ClearCollider(void);

	// 衝突用カプセルの取得
	const Capsule& GetCapsule(void) const;

	const bool IsSlashing() const { return isSlashing_; }
	bool IsDead() const { return state_ == STATE::DEAD; }
	const bool IsBladeMode() const { return isBladeMode_; }
	const std::unique_ptr<Sword>& GetSword() const { return sword_; }
	// 足元から胸までの高さ(モデルから測った値。ライン攻撃の起点に使う)
	float GetChestHeight() const { return chestHeight_; }
	const Status& GetStatus() const { return status_; }

	bool IsLineAttack() const { return lineAttack_; }
	bool GetSlashPlane(VECTOR& outOrigin, VECTOR& outNormal) const;

	// 敵に当たった時の処理

	void TakeDamage(int damage);

	void HitProcess();

	// ---- シノギ(パリィ) ----
	enum class PARRY_RESULT
	{
		NONE,       // 失敗(被弾)
		NORMAL,     // 通常シノギ(ダメージ無効)
		PERFECT,    // ジャストシノギ(敵がよろける)
	};

	// 敵の攻撃が当たる瞬間に呼ぶ。攻撃者の位置から成否を判定する
	PARRY_RESULT TryParry(const VECTOR& attackerPos);

	// シノギ成功時のエフェクト(影の描画パスの外で呼ぶ)
	void DrawParryEffect(void) const;

	// ジャストシノギが起きたか(読んだらリセット)。スロー演出のきっかけに使う
	bool ConsumeJustParry(void) { bool r = justParried_; justParried_ = false; return r; }

#ifdef _DEBUG
	// デバッグ用：敵の攻撃を入力なしで常にジャストシノギにする
	void SetDebugAlwaysJustParry(bool flag) { debugAlwaysJustParry_ = flag; }
	bool IsDebugAlwaysJustParry(void) const { return debugAlwaysJustParry_; }
#endif // _DEBUG

	// シノギした位置(剣先)
	const VECTOR& GetParryEffectPos(void) const { return parryEffectPos_; }

	// 敵(ボス)に攻撃をシノギされた。攻撃を止めて後ろへ弾かれる
	void Deflected(const VECTOR& attackerPos);

private:

	struct TrailPoint
	{
		VECTOR base;   // 刃の根元寄りの点
		VECTOR tip;    // 切っ先
		float  age;    // 経過時間(秒)
	};
	std::deque<TrailPoint> slashTrail_;

	// アニメーション
	std::unique_ptr<AnimationController> animationController_;

	std::unique_ptr<Sword> sword_;

	// 状態管理
	STATE state_;
	// 状態管理(状態遷移時初期処理)
	std::map<STATE, std::function<void(void)>> stateChanges_;
	// 状態管理(更新ステップ)
	std::function<void(void)> stateUpdate_;

	// 移動スピード
	float speed_;

	// 移動方向
	VECTOR moveDir_;

	// 移動量
	VECTOR movePow_;

	// 移動後の座標
	VECTOR movedPos_;

	// 回転
	Quaternion playerRotY_;
	Quaternion goalQuaRot_;
	float stepRotTime_;

	// ジャンプ量
	VECTOR jumpPow_;

	// ジャンプ判定
	bool isJump_;
	bool isAttack_;

	// ジャンプの入力受付時間
	float stepJump_;

	// 衝突判定に用いられるコライダ
	std::vector<std::weak_ptr<Collider>> colliders_;
	std::unique_ptr<Capsule> capsule_;

	// 衝突チェック
	VECTOR gravHitPosDown_;
	VECTOR gravHitPosUp_;

	// 丸影
	int imgShadow_;

	bool isSlashing_ = false;

	Status status_;

	std::chrono::system_clock::time_point deadStartTime_;
	std::chrono::system_clock::time_point deathAnimEndTime_;
	bool deathAnimEnded_;
	float attackTimer_ = 0.0f;

	bool  isBladeMode_ = false;     // 斬撃モード中か
	float slashLineAngle_ = 0.0f;   // 画面上のライン角度(rad)

	int   spineFrame_ = -1;
	float chestHeight_ = 80.0f;     // 足元から胸までの高さ(Init で測る)
	float attackLineAngle_ = 0.0f;  // 攻撃開始時に確定したライン角度
	bool  lineAttack_ = false;      // ラインに沿った攻撃中か
	float lineBlend_ = 0.0f;        // 補正の強さ(0~1)

	bool   hasSlashPlane_ = false;
	VECTOR slashPlaneOrigin_ = VGet(0, 0, 0);
	VECTOR slashPlaneNormal_ = VGet(0, 0, 0);
	VECTOR attackStartTip_ = VGet(0, 0, 0);
	bool   slashFlash_ = false;

	// シノギ
	int    parryFrame_ = -1;                 // 攻撃入力からの経過フレーム(-1:受付なし)
	VECTOR parryDir_ = VGet(0, 0, 0);        // 攻撃入力時の入力方向(ワールドXZ)
	int    parryEffectTimer_ = 0;            // エフェクト残りフレーム
	bool   parryPerfect_ = false;            // 直前のシノギがジャストか
	bool   justParried_ = false;             // ジャストシノギが起きた(シーン側が読む)
	VECTOR parryEffectPos_ = VGet(0, 0, 0);  // 火花の位置
	float  slashFlashLife_ = 0.0f;

	// 敵にシノギされた時の弾かれ
	int    recoilFrame_ = 0;                 // 残りフレーム(この間は攻撃できない)
	VECTOR recoilDir_ = VGet(0, 0, 0);       // 弾かれる方向(ワールドXZ)

#ifdef _DEBUG
	bool   debugAlwaysJustParry_ = false;    // デバッグ用：常にジャストシノギ
#endif // _DEBUG
	bool BuildSlashPlane(float angle, VECTOR& o, VECTOR& n) const;

	void ApplySlashLineToBody(void);

	void InitAnimation(void);

	// 状態遷移
	void ChangeState(STATE state);
	void ChangeStateNone(void);
	void ChangeStatePlay(void);
	void ChangeStateDead(void);

	// 更新ステップ
	void UpdateNone(void);
	void UpdatePlay(void);
	void UpdateDead(void);
	void UpdateSlashLine(void);
	void UpdateSlashTrail(void);

	// 描画系
	void DrawShadow(void);
	void DrawSlashLine(void);
	void DrawSlashFlash(void);
	void DrawSlashTrail(void);

	// 操作
	void ProcessMove(void);
	void ProcessJump(void);
	void Attack(void);
	void SlashAttackMode(void);

	// 回転
	void SetGoalRotate(double rotRad);
	void Rotate(void);

	// 衝突判定
	void Collision(void);
	void CollisionGravity(void);
	void CollisionCapsule(void);

	// 移動量の計算
	void CalcGravityPow(void);

	// 着地モーション終了
	bool IsEndLanding(void);
};