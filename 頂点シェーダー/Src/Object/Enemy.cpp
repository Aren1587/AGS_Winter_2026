#include <memory>
#include "../Application.h"
#include "Common/AnimationController.h"
#include "Common/Collider.h"
#include "Common/Transform.h"
#include "../Utility/AsoUtility.h"
#include "Common/Dxfileloader.h"
#include "../Manager/ResourceManager.h"
#include "Player.h"
#include "Enemy.h"

namespace
{
    constexpr float MOVE_SPEED = 5.0f;
    constexpr float GRAVITY = 0.3f;
    constexpr float FALL_GRAVITY = 1.0f;      // 1フレームの重力加速度
    constexpr float FALL_MAX = 30.0f;         // 最大落下速度
    constexpr float GROUND_CHECK_UP = 30.0f;  // 地面判定の線分(上)
    constexpr float GROUND_CHECK_DOWN = 5.0f; // 地面判定の線分(下)

    constexpr VECTOR INIT_POS = { 100, -10, 600 };

    constexpr float LIMIT_TIME = 3.0f;

    constexpr float DETECT_RANGE = 600.0f;   // 索敵半径
    constexpr int   DETECT_SEGMENTS = 64;    // 円の分割数
    constexpr float DETECT_DRAW_OFFSET_Y = 1.0f; // 地面とのめり込み防止

    constexpr float PIECE_LIFETIME = 15000.0f;   // 5秒
    constexpr float PIECE_FADE = 150.0f;    // 最後の1秒で薄くなる

    constexpr float MELEE_RANGE = 100.0f;  // これ以内ならパンチ
    constexpr float LUNGE_RANGE = 250.0f;  // これ以内なら突進（DETECT_RANGEより小さく）
    constexpr float LUNGE_SPEED = 10.0f;
    constexpr float HIT_RANGE = 120.0f;  // 攻撃が当たる距離

    constexpr int WINDUP_FRAME = 30;      // 予備動作 0.5秒
    constexpr int ATTACK_FRAME = 40;
    constexpr int COOLDOWN_FRAME = 90;
    constexpr int COOLDOWN_RAND = 30;      // 敵ごとに攻撃タイミングをずらす

    constexpr int MAX_HP = 1;
    constexpr int DAMAGE_STUN_FRAME = 20;   // のけぞり 約0.33秒
    constexpr int   PARRY_STUN_FRAME = 90;        // ジャストシノギされた時のよろけ 約1.5秒
    constexpr float PARRY_KNOCKBACK = 40.0f;      // シノギされた時に押し戻される距離

    // 攻撃の予兆
    constexpr float EMI_DEFAULT = 0.4f;     // 通常時の発光(Init と同じ値)
    constexpr int   GLINT_LEAD = 15;        // 攻撃が当たる何フレーム前に予兆を出すか
    constexpr int   GLINT_FRAME = 26;       // 予兆の表示フレーム(細い横線が残る時間)
    constexpr int   GLINT_BURST = 3;        // 出た瞬間の太い光の帯のフレーム
    constexpr int   GLINT_V_FRAME = 10;     // 縦線が消えるまでのフレーム
    constexpr int   GLINT_TINT_FRAME = 18;  // 体が赤く染まっている時間
    constexpr float GLINT_BAND = 26.0f;     // 太い光の帯の幅(画面ピクセル)
    constexpr unsigned int GLINT_COLOR = 0xFF1E14;   // 予兆の赤
    constexpr int INVINCIBLE_FRAME = 15;   // 被弾後の無敵 0.25秒
    constexpr int DEAD_FRAME = 60;   // 倒れてから消えるまで
}

Enemy::Enemy(Player& player)
    :
    state_(STATE::IDLE),
    stateTimer_(0),
    isMelee_(true),
    hitDone_(false),
    attackDir_(VGet(0, 0, 0)),
    animationController_(nullptr),
    player_(player),
    isCut_(false),
    rotSpeed(180.0f),
    coreFrame_(-1),
    corePos_(VGet(0, 0, 0)),
    hp_(MAX_HP),
    invincibleTimer_(0),
    isDead_(false)
{
    // 状態管理
    stateChanges_.emplace(STATE::IDLE, std::bind(&Enemy::ChangeIdle, this));
    stateChanges_.emplace(STATE::CHASE, std::bind(&Enemy::ChangeChase, this));
    stateChanges_.emplace(STATE::WINDUP, std::bind(&Enemy::ChangeWindUp, this));
    stateChanges_.emplace(STATE::ATTACK, std::bind(&Enemy::ChangeAttack, this));
    stateChanges_.emplace(STATE::COOLDOWN, std::bind(&Enemy::ChangeCooldown, this));
    stateChanges_.emplace(STATE::DAMAGE, std::bind(&Enemy::ChangeDamage, this));
    stateChanges_.emplace(STATE::DEAD, std::bind(&Enemy::ChangeDead, this));
}

Enemy::~Enemy()
{
    Release();
}

void Enemy::Init(const VECTOR& vec)
{
    transform_.modelId = ResourceManager::GetInstance().LoadModelDuplicate(ResourceManager::SRC::ENEMY);
    transform_.pos = vec;
    auto scale = VScale(AsoUtility::VECTOR_ONE, 1.5);
    transform_.scl = scale;   // Transform::Update() で上書きされないように
    MV1SetScale(transform_.modelId, scale);
    //cutter_ = new MeshCutter();
    MV1SetPosition(transform_.modelId, transform_.pos);
    MV1SetupReferenceMesh(transform_.modelId, -1, true);

    coreFrame_ = MV1SearchFrame(transform_.modelId, "mixamorig:Spine1");
    headFrame_ = MV1SearchFrame(transform_.modelId, "mixamorig:Head");

    transform_.MakeCollider(Collider::TYPE::ENEMY);

    std::string path = Application::PATH_MODEL + "Enemy/";
    animationController_ = std::make_unique<AnimationController>(transform_.modelId);
    animationController_->Add(ANIM_TYPE::IDOL, path + "Idle.mv1", 50.0f);
    animationController_->Add(ANIM_TYPE::RUN, path + "Running.mv1", 50.0f);
    animationController_->Add(ANIM_TYPE::ATTACK, path + "Punching.mv1", 50.0f);
    animationController_->Add(ANIM_TYPE::ATTACK_IDOL, path + "Fight_Idle.mv1", 50.0f);

    // 初期状態(stateUpdate_ の設定と待機アニメ再生)
    ChangeState(STATE::IDLE);

    MV1SetDifColorScale(transform_.modelId, GetColorF(2.0f, 2.0f, 2.0f, 1.0f));
    const int matNum = MV1GetMaterialNum(transform_.modelId);
    for (int i = 0; i < matNum; i++)
    {
        MV1SetMaterialEmiColor(transform_.modelId, i, GetColorF(0.4f, 0.4f, 0.4f, 1.0f));
    }
}

void Enemy::Update()
{
    animationController_->Update();
    cutter_.Update();

    if (isCut_) return;

    ApplyGravity();

    if (invincibleTimer_ > 0) --invincibleTimer_;

    stateUpdate_();

    UpdateWarning();

    corePos_ = MV1GetFramePosition(transform_.modelId, coreFrame_);
    transform_.Update();
    MV1RefreshReferenceMesh(transform_.modelId, -1, true);
}

void Enemy::ChangeState(STATE state)
{
    // 状態変更
    state_ = state;

    // 各状態遷移の初期処理
    stateChanges_[state_]();
}

void Enemy::ChangeIdle()
{
    stateUpdate_ = std::bind(&Enemy::UpdateIdle, this);
    animationController_->Play(ANIM_TYPE::IDOL);
}

void Enemy::ChangeChase()
{
    stateUpdate_ = std::bind(&Enemy::UpdateChase, this);
    animationController_->Play(ANIM_TYPE::RUN);
}

void Enemy::ChangeWindUp()
{
    stateUpdate_ = std::bind(&Enemy::UpdateWindup, this);
    stateTimer_ = WINDUP_FRAME;
    animationController_->Play(ANIM_TYPE::ATTACK_IDOL);
}

void Enemy::ChangeAttack()
{
    stateUpdate_ = std::bind(&Enemy::UpdateAttack, this);
    stateTimer_ = ATTACK_FRAME;
    hitDone_ = false;

    // 突進方向はここで固定
    float dist;
    attackDir_ = DirToPlayer(dist);

    animationController_->Play(ANIM_TYPE::ATTACK);
}

void Enemy::ChangeCooldown()
{
    stateUpdate_ = std::bind(&Enemy::UpdateCooldown, this);
    stateTimer_ = COOLDOWN_FRAME + GetRand(COOLDOWN_RAND);
    animationController_->Play(ANIM_TYPE::ATTACK_IDOL);
}

void Enemy::ChangeDamage()
{
    stateUpdate_ = std::bind(&Enemy::UpdateDamage, this);
    stateTimer_ = DAMAGE_STUN_FRAME;
    animationController_->Play(ANIM_TYPE::IDOL);   // 被弾アニメがあれば差し替え
}

void Enemy::ChangeDead()
{
    stateUpdate_ = std::bind(&Enemy::UpdateDead, this);
    stateTimer_ = DEAD_FRAME;
    isDead_ = true;
    animationController_->Play(ANIM_TYPE::IDOL);   // 倒れるアニメがあれば差し替え
}

void Enemy::UpdateIdle()
{
    if (IsDetectPlayer()) ChangeState(STATE::CHASE);
}

void Enemy::UpdateChase()
{
    if (!IsDetectPlayer()) { ChangeState(STATE::IDLE); return; }

    float dist;
    DirToPlayer(dist);
    if (dist <= LUNGE_RANGE)
    {
        isMelee_ = (dist <= MELEE_RANGE);   // 距離で攻撃の種類を決める
        ChangeState(STATE::WINDUP);
        return;
    }
    EnemyMove();
}

void Enemy::UpdateWindup()
{
    FacePlayer();                            // 溜め中は向きを追う
    if (--stateTimer_ <= 0) ChangeState(STATE::ATTACK);
}

void Enemy::UpdateAttack()
{
    const int half = ATTACK_FRAME / 2;

    // 前半：中距離攻撃なら突進（向きは固定なので、横に動けば避けられます）
    if (!isMelee_ && stateTimer_ > half)
    {
        transform_.pos = VAdd(transform_.pos, VScale(attackDir_, LUNGE_SPEED));
    }

    // 後半に入った瞬間に1回だけ当たり判定
    if (!hitDone_ && stateTimer_ <= half)
    {
        hitDone_ = true;
        float dist;
        DirToPlayer(dist);
        if (dist <= HIT_RANGE)
        {
            switch (player_.TryParry(transform_.pos))
            {
            case Player::PARRY_RESULT::PERFECT:
                // ジャストシノギ：大きくよろけて反撃のチャンス
                transform_.pos = VAdd(transform_.pos, VScale(attackDir_, -PARRY_KNOCKBACK * 2.0f));
                ChangeState(STATE::DAMAGE);
                stateTimer_ = PARRY_STUN_FRAME;
                return;

            case Player::PARRY_RESULT::NORMAL:
                // 通常シノギ：弾かれて仕切り直し
                transform_.pos = VAdd(transform_.pos, VScale(attackDir_, -PARRY_KNOCKBACK));
                ChangeState(STATE::COOLDOWN);
                return;

            default:
                player_.TakeDamage(10);
                break;
            }
        }
    }

    if (--stateTimer_ <= 0) ChangeState(STATE::COOLDOWN);
}

void Enemy::UpdateCooldown()
{
    if (--stateTimer_ <= 0)
    {
        ChangeState(IsDetectPlayer() ? STATE::CHASE : STATE::IDLE);
    }
}

void Enemy::UpdateDamage()
{
    if (--stateTimer_ <= 0)
    {
        ChangeState(IsDetectPlayer() ? STATE::CHASE : STATE::IDLE);
    }
}

void Enemy::UpdateDead()
{
    if (stateTimer_ > 0) --stateTimer_;
}

VECTOR Enemy::DirToPlayer(float& dist) const
{
    VECTOR v = VSub(player_.GetTransform().pos, transform_.pos);
    v.y = 0.0f;
    dist = VSize(v);
    if (dist < 0.001f) return VGet(0, 0, 0);
    return VScale(v, 1.0f / dist);
}

void Enemy::FacePlayer()
{
    float dist;
    VECTOR dir = DirToPlayer(dist);
    if (dist < 0.001f) return;
    transform_.quaRot = Quaternion::AngleAxis(atan2f(-dir.x, -dir.z), AsoUtility::AXIS_Y);
}

void Enemy::AddCollider(std::weak_ptr<Collider> collider)
{
    colliders_.push_back(collider);
}

void Enemy::ApplyGravity()
{
    jumpPow_ -= FALL_GRAVITY;
    if (jumpPow_ < -FALL_MAX) jumpPow_ = -FALL_MAX;

    VECTOR moved = transform_.pos;
    moved.y += jumpPow_;

    const VECTOR top = VGet(moved.x, moved.y + GROUND_CHECK_UP, moved.z);
    const VECTOR bottom = VGet(moved.x, moved.y - GROUND_CHECK_DOWN, moved.z);

    for (const auto& c : colliders_)
    {
        auto col = c.lock();
        if (!col) continue;

        auto hit = MV1CollCheck_Line(col->modelId_, -1, top, bottom);
        if (hit.HitFlag > 0 && jumpPow_ <= 0.0f)
        {
            moved.y = hit.HitPosition.y;
            jumpPow_ = 0.0f;
            break;
        }
    }
    transform_.pos = moved;
}

void Enemy::EnemyMove()
{
    float dist;
    VECTOR dir = DirToPlayer(dist);
    if (dist < 0.001f) return;
    transform_.pos = VAdd(transform_.pos, VScale(dir, MOVE_SPEED));
    FacePlayer();
}

void Enemy::MeshInit()
{
    cutter_.SetMesh(MeshCut::FromMV1(transform_.modelId));
    cutter_.SetGravity(GRAVITY);

    // 切断面の画像 (ファイルが無ければ単色)
    cutter_.SetCapTexture(ResourceManager::GetInstance().Load(ResourceManager::SRC::CUT_SECTION).handleId_);
    cutter_.SetBrightness(2.0f, 0.4f);   // Init() の DifColorScale / EmiColor と同じ値
    cutter_.SetFloorFromMesh();

    cutter_.SetLifetime(PIECE_FADE);
}

bool Enemy::IsDetectPlayer() const
{
    VECTOR toPlayer = VSub(player_.GetTransform().pos, transform_.pos);
    toPlayer.y = 0.0f; // 水平距離だけで判定
    return VSize(toPlayer) <= DETECT_RANGE;
}

void Enemy::DrawDetectRange() const
{
    const VECTOR c = transform_.pos;
    const float y = c.y + DETECT_DRAW_OFFSET_Y;

    // 範囲内に入ったら赤、外なら緑
    const unsigned int color = IsDetectPlayer() ? 0xff0000 : 0x00ff00;

    for (int i = 0; i < DETECT_SEGMENTS; i++)
    {
        float a0 = DX_TWO_PI_F * i / DETECT_SEGMENTS;
        float a1 = DX_TWO_PI_F * (i + 1) / DETECT_SEGMENTS;

        VECTOR p0 = VGet(c.x + cosf(a0) * DETECT_RANGE, y, c.z + sinf(a0) * DETECT_RANGE);
        VECTOR p1 = VGet(c.x + cosf(a1) * DETECT_RANGE, y, c.z + sinf(a1) * DETECT_RANGE);

        DrawLine3D(p0, p1, color);
    }
}

void Enemy::Cut(VECTOR origin, VECTOR normal) 
{
    if(!isCut_)
    {
        isCut_ = true;
        MeshInit();
    }

    cutter_.Cut(origin, normal);
}

void Enemy::Draw()
{
    if (isCut_)
    {
        cutter_.Draw();
    }
    else
    {
        // 死亡中は最後の30フレームで点滅
        const bool blink = isDead_ && stateTimer_ < 30 && (stateTimer_ / 3) % 2 == 0;
        if (!IsRemovable() && !blink)
        {
            MV1DrawModel(transform_.modelId);
        }
    }

    DrawSphere3D(corePos_, 10, 12, 0xffffff, 0xffffff, true);
}

void Enemy::SetEmissive(float r, float g, float b)
{
    const int matNum = MV1GetMaterialNum(transform_.modelId);
    for (int i = 0; i < matNum; i++)
    {
        MV1SetMaterialEmiColor(transform_.modelId, i, GetColorF(r, g, b, 1.0f));
    }
}

void Enemy::UpdateWarning()
{
    // 攻撃が当たる GLINT_LEAD フレーム前に、一瞬で予兆を出す
    if (state_ == STATE::ATTACK && !hitDone_)
    {
        int framesToHit = stateTimer_ - ATTACK_FRAME / 2;
        if (framesToHit == GLINT_LEAD) glintTimer_ = GLINT_FRAME;
    }

    if (glintTimer_ > 0) --glintTimer_;

    // 出た瞬間に体全体を赤く染め、すぐに戻す
    int elapsed = GLINT_FRAME - glintTimer_;
    float k = (glintTimer_ > 0 && elapsed < GLINT_TINT_FRAME)
        ? 1.0f - (float)elapsed / GLINT_TINT_FRAME
        : 0.0f;
    k = k * k;   // 最初が一番強く、素早く引く

    SetEmissive(EMI_DEFAULT + (1.0f - EMI_DEFAULT) * k,
                EMI_DEFAULT * (1.0f - k),
                EMI_DEFAULT * (1.0f - k));
    MV1SetDifColorScale(transform_.modelId,
        GetColorF(2.0f, 2.0f * (1.0f - 0.85f * k), 2.0f * (1.0f - 0.85f * k), 1.0f));
}

void Enemy::DrawWarning() const
{
    if (glintTimer_ <= 0 || isCut_ || isDead_) return;

    // 十字線の中心は頭(見つからなければ胸)
    VECTOR wp = (headFrame_ >= 0)
        ? MV1GetFramePosition(transform_.modelId, headFrame_)
        : corePos_;
    VECTOR sp = ConvWorldPosToScreenPos(wp);
    if (sp.z <= 0.0f || sp.z >= 1.0f) return;   // カメラの後ろ

    const float W = (float)Application::SCREEN_SIZE_X;
    const float H = (float)Application::SCREEN_SIZE_Y;
    const float x = sp.x, y = sp.y;
    const int elapsed = GLINT_FRAME - glintTimer_ - 1;   // 0 から始まる
    const float t = (float)glintTimer_ / GLINT_FRAME;     // 1 → 0

    // 出た瞬間：画面全体をうっすら赤く
    if (elapsed < 4)
    {
        SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(50 * (1.0f - elapsed / 4.0f)));
        DrawBox(0, 0, (int)W, (int)H, GLINT_COLOR, TRUE);
    }

    // 出た瞬間：画面を横切る太い光の帯(外側ほど薄く)
    if (elapsed < GLINT_BURST)
    {
        float b = 1.0f - (float)elapsed / GLINT_BURST;
        for (int i = 4; i >= 1; i--)
        {
            float half = GLINT_BAND * 0.5f * b * i / 4.0f;
            SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(90 * b));
            DrawBoxAA(0.0f, y - half, W, y + half, GLINT_COLOR, TRUE);
        }
        SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * b));
        DrawLineAA(0.0f, y, W, y, 0xFFFFFF, 3.0f);
    }

    // 細い横線：しばらく残ってフェード
    SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * t));
    DrawLineAA(0.0f, y, W, y, GLINT_COLOR, 2.0f);

    // 細い縦線：すぐ消える
    if (elapsed < GLINT_V_FRAME)
    {
        float v = 1.0f - (float)elapsed / GLINT_V_FRAME;
        SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * v));
        DrawLineAA(x, 0.0f, x, H, GLINT_COLOR, 1.5f);
    }

    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void Enemy::Release()
{
}


void Enemy::Separate(const VECTOR& offset)
{
    if (isCut_ || isDead_) return;
    transform_.pos = VAdd(transform_.pos, offset);
}

void Enemy::TakeDamage(int damage)
{
    if (isCut_ || isDead_ || invincibleTimer_ > 0) return;

    hp_ -= damage;
    invincibleTimer_ = INVINCIBLE_FRAME;

    if (hp_ <= 0)
    {
        ChangeState(STATE::DEAD);
        return;
    }
    ChangeState(STATE::DAMAGE);
}

bool Enemy::IsRemovable() const
{
    if (isCut_)
    {
        return cutter_.GetPieceCount() == 0;
    }

    // 通常撃破
    return isDead_ && stateTimer_ <= 0;
}