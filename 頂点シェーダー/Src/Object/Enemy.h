#pragma once

#include <memory>
#include <map>
#include <functional>
#include "../MeshCutter/MeshCutter.h"
#include "Common/Transform.h"

class Player;
class AnimationController;

class Enemy
{
public:

    // 敵の種類
    enum class TYPE
    {
        NORMAL,
        BOSS,
    };

    // 種類ごとの性能
    struct Param
    {
        float scale;          // モデルの大きさ
        int   maxHp;
        float moveSpeed;
        float detectRange;    // 索敵半径
        float meleeRange;     // これ以内ならパンチ
        float lungeRange;     // これ以内なら突進
        float lungeSpeed;
        float hitRange;       // 攻撃が当たる距離
        int   windupFrame;    // 予備動作
        int   cooldownFrame;
        int   attackDamage;
        bool  superArmor;     // 攻撃を受けてものけぞらない
        int   parryRate;      // プレイヤーの攻撃をシノギする確率(%)。0 ならシノギしない
        COLOR_F emissive;     // 通常時の発光色
    };

    Enemy(Player& player);
    ~Enemy();

    void Init(const VECTOR& vec, TYPE type = TYPE::NORMAL);

    // 平面(origin, normal)はワールド座標。Sword 側で計算したものを渡す
    void Cut(VECTOR origin, VECTOR normal);

    void Update();
    void Draw();

    // 攻撃の予兆(キラッと光る)。影の描画パスの外で呼ぶ
    void DrawWarning() const;

    // シノギ成功時の火花(影の描画パスの外で呼ぶ)
    void DrawParryEffect() const;
    void Release();

    // プレイヤーの攻撃が当たる瞬間に呼ぶ。シノギしたら true(ダメージは与えない)
    // attackerPos : 攻撃してきたプレイヤーの位置 / effectPos : 火花を出す位置
    bool TryParry(const VECTOR& attackerPos, const VECTOR& effectPos);

    void TakeDamage(int damage);
    void AddCollider(std::weak_ptr<Collider> collider);
    void Separate(const VECTOR& offset);
    bool IsDead() const { return isDead_; }
    bool IsRemovable() const;   // 消してよい状態か（管理側で使う）
    int  GetHp() const { return hp_; }
    int  GetMaxHp() const { return param_.maxHp; }
    bool IsBoss() const { return type_ == TYPE::BOSS; }
    // 通常の敵を1とした大きさ(当たり判定の拡大に使う)
    float GetSizeRate() const;

    VECTOR GetCenter() const { return cutter_.GetCenter(); }
    float GetRadius() const { return cutter_.GetRadius(); }
    float GetIsCut() const { return isCut_; }
    const Transform& GetTransform(void) const { return transform_; }
    const VECTOR GetCorePos() const { return corePos_; }

private:
	enum ANIM_TYPE
    {
        IDOL,
        RUN,
        ATTACK,
        ATTACK_IDOL,
        FLINCH,
    };

    enum class STATE
    {
        IDLE,
        CHASE,
        WINDUP,
        ATTACK,
        COOLDOWN,
        DAMAGE,    // 追加：のけぞり
        DEAD,      // 追加：通常撃破
    };

    TYPE  type_;
    Param param_;

    int  hp_;
    int  invincibleTimer_;   // 連続ヒット防止
    bool isDead_;

    STATE state_;
    int    stateTimer_;   // フレーム数で管理
    bool   isMelee_;      // 今回の攻撃が近距離かどうか
    bool   hitDone_;      // 1回の攻撃で多段ヒットさせない
    VECTOR attackDir_;    // 突進方向（攻撃開始時に固定）

    std::unique_ptr<AnimationController> animationController_;

    Player& player_;

    std::vector<std::weak_ptr<Collider>> colliders_;

    MeshCutter cutter_;

    Transform transform_;

    // 状態遷移時の初期化処理
    std::map<STATE, std::function<void(void)>> stateChanges_;
    // 状態ごとの更新処理(ChangeXxx で差し替える)
    std::function<void(void)> stateUpdate_;

    bool isCut_;

    float rotSpeed;

    float jumpPow_ = 0.0f;   // 縦方向の速度(重力)

    int coreFrame_;

    // 攻撃の予兆
    int glintTimer_ = 0;   // 予兆の残りフレーム
    int headFrame_ = -1;   // 予兆の十字線を出す位置(頭)
    void UpdateWarning();

    // シノギ
    int    parryCooldown_ = 0;               // 次にシノギできるまでのフレーム
    int    hitStreak_ = 0;                   // シノギせずに受けた連続ヒット数
    int    parryEffectTimer_ = 0;            // 火花の残りフレーム
    VECTOR parryEffectPos_ = VGet(0, 0, 0);  // 火花の位置
    void SetEmissive(float r, float g, float b);
    VECTOR corePos_;

    void ChangeState(STATE state);
    void ChangeIdle();
    void ChangeChase();
    void ChangeWindUp();
    void ChangeAttack();
    void ChangeCooldown();
    void ChangeDamage();
    void ChangeDead();

    void UpdateIdle();
    void UpdateChase();
    void UpdateWindup();
    void UpdateAttack();
    void UpdateCooldown();
    void UpdateDamage();
    void UpdateDead();

    VECTOR DirToPlayer(float& dist) const;
    void   FacePlayer();

    void EnemyMove();
    void ApplyGravity();

    void MeshInit();

    // 索敵範囲の可視化(デバッグ用)
    void DrawDetectRange() const;
    bool IsDetectPlayer() const;
};