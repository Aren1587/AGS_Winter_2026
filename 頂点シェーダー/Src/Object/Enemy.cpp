#include <memory>
#include "../Application.h"
#include "Common/AnimationController.h"
#include "Common/Collider.h"
#include "Common/Transform.h"
#include "../Utility/AsoUtility.h"
#include "Common/Dxfileloader.h"
#include "../Manager/ResourceManager.h"
#include "Player.h"
#include "Stage.h"
#include "Enemy.h"

namespace
{
    // 種類ごとの性能(Enemy::TYPE の順に並べる)
    const Enemy::Param PARAMS[] =
    {
        // NORMAL
        {
            1.5f,       // scale
            1,          // maxHp
            5.0f,       // moveSpeed
            600.0f,     // detectRange
            100.0f,     // meleeRange
            250.0f,     // lungeRange(detectRange より小さく)
            10.0f,      // lungeSpeed
            120.0f,     // hitRange
            30,         // windupFrame 0.5秒
            90,         // cooldownFrame
            10,         // attackDamage
            false,      // superArmor
            0,          // parryRate(シノギしない)
            { 0.4f, 0.4f, 0.4f, 1.0f },   // emissive
        },
        // BOSS
        {
            3.0f,       // scale(通常の2倍)
            12,         // maxHp
            3.5f,       // moveSpeed(大きいぶん遅く)
            5000.0f,    // detectRange(どこにいても追ってくる)
            200.0f,     // meleeRange
            450.0f,     // lungeRange
            16.0f,      // lungeSpeed
            230.0f,     // hitRange
            40,         // windupFrame(重い攻撃なので溜めを長く)
            70,         // cooldownFrame
            25,         // attackDamage
            true,       // superArmor
            35,         // parryRate(3回に1回くらい弾く)
            { 0.6f, 0.15f, 0.3f, 1.0f },  // emissive(赤紫)
        },
    };

    constexpr float GRAVITY = 0.3f;
    constexpr float FALL_GRAVITY = 1.0f;      // 1フレームの重力加速度
    constexpr float FALL_MAX = 30.0f;         // 最大落下速度
    constexpr float GROUND_CHECK_UP = 30.0f;  // 地面判定の線分(上)
    constexpr float GROUND_CHECK_DOWN = 5.0f; // 地面判定の線分(下)

    constexpr VECTOR INIT_POS = { 100, -10, 600 };

    constexpr float LIMIT_TIME = 3.0f;

    constexpr int   DETECT_SEGMENTS = 64;    // 円の分割数
    constexpr float DETECT_DRAW_OFFSET_Y = 1.0f; // 地面とのめり込み防止

    constexpr float PIECE_LIFETIME = 15000.0f;   // 5秒
    constexpr float PIECE_FADE = 150.0f;    // 最後の1秒で薄くなる

    constexpr int ATTACK_FRAME = 40;
    constexpr float LUNGE_STOP_RATE = 0.8f;   // 突進はプレイヤーの手前(meleeRange のこの割合)で止まる
    constexpr int COOLDOWN_RAND = 30;      // 敵ごとに攻撃タイミングをずらす

    constexpr int DAMAGE_STUN_FRAME = 20;   // のけぞり 約0.33秒
    constexpr int   PARRY_STUN_FRAME = 90;        // ジャストシノギされた時のよろけ 約1.5秒
    constexpr float PARRY_KNOCKBACK = 40.0f;      // シノギされた時に押し戻される距離

    constexpr float ENEMY_AREA_RADIUS = 40.0f;    // ステージの外周に近づける距離(通常サイズの敵の半径。大きさに比例させる)

    // 敵(ボス)のシノギ
    constexpr int   ENEMY_PARRY_COOLDOWN = 120;    // シノギしてから次にシノギできるまで 2秒
    constexpr int   ENEMY_PARRY_FORCE_HITS = 3;    // この回数続けて斬られたら次は必ずシノギ(連打対策)
    constexpr float ENEMY_PARRY_DOT = 0.3f;        // 正面からどれだけずれた攻撃まで弾けるか(背後からは弾けない)
    constexpr int   ENEMY_COUNTER_WINDUP = 12;     // シノギ後の反撃の溜め(通常より短い)
    constexpr int   ENEMY_PARRY_EFFECT_FRAME = 14; // 火花の表示フレーム
    constexpr int   ENEMY_PARRY_SPARK_NUM = 10;    // 火花の線の本数
    constexpr unsigned int ENEMY_PARRY_COLOR = 0xFF8040;   // 火花の色(ボスの赤に寄せた橙)

    // 攻撃の予兆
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
    type_(TYPE::NORMAL),
    param_(PARAMS[(int)TYPE::NORMAL]),
    hp_(PARAMS[(int)TYPE::NORMAL].maxHp),
    invincibleTimer_(0),
    isDead_(false),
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
    corePos_(VGet(0, 0, 0))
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

void Enemy::Init(const VECTOR& vec, TYPE type)
{
    // 種類ごとの性能
    type_ = type;
    param_ = PARAMS[(int)type];
    hp_ = param_.maxHp;

    transform_.modelId = ResourceManager::GetInstance().LoadModelDuplicate(ResourceManager::SRC::ENEMY);
    transform_.pos = vec;
    auto scale = VScale(AsoUtility::VECTOR_ONE, param_.scale);
    transform_.scl = scale;   // Transform::Update() で上書きされないように
    MV1SetScale(transform_.modelId, scale);
    //cutter_ = new MeshCutter();
    MV1SetPosition(transform_.modelId, transform_.pos);
    MV1SetupReferenceMesh(transform_.modelId, -1, true);

    coreFrame_ = MV1SearchFrame(transform_.modelId, "mixamorig:Spine1");
    headFrame_ = MV1SearchFrame(transform_.modelId, "mixamorig:Head");

    transform_.MakeCollider(Collider::TYPE::ENEMY);

    // アニメーションは全ての敵で共有する(敵が出るたびにファイルを読み込まない)
    using SRC = ResourceManager::SRC;
    auto& resMng = ResourceManager::GetInstance();
    animationController_ = std::make_unique<AnimationController>(transform_.modelId);
    animationController_->AddShared(ANIM_TYPE::IDOL, resMng.Load(SRC::ENEMY_ANIM_IDLE).handleId_, 50.0f);
    animationController_->AddShared(ANIM_TYPE::RUN, resMng.Load(SRC::ENEMY_ANIM_RUN).handleId_, 50.0f);
    animationController_->AddShared(ANIM_TYPE::ATTACK, resMng.Load(SRC::ENEMY_ANIM_PUNCH).handleId_, 50.0f);
    animationController_->AddShared(ANIM_TYPE::ATTACK_IDOL, resMng.Load(SRC::ENEMY_ANIM_FIGHT_IDLE).handleId_, 50.0f);
    // 怯みアニメは、のけぞり時間(DAMAGE_STUN_FRAME)ちょうどで最後まで再生される速度にする
    {
        const int flinchModel = resMng.Load(SRC::ENEMY_ANIM_FLINCH).handleId_;
        float flinchSpeed = 50.0f;
        if (flinchModel != -1)
        {
            // AnimationController::Play と同じ選び方(複数あれば番号1)
            const int animIdx = (MV1GetAnimNum(flinchModel) > 1) ? 1 : 0;
            const float totalTime = MV1GetAnimTotalTime(flinchModel, animIdx);
            const float stunSec = DAMAGE_STUN_FRAME / 60.0f;
            if (totalTime > 0.0f) flinchSpeed = totalTime / stunSec;
        }
        animationController_->AddShared(ANIM_TYPE::FLINCH, flinchModel, flinchSpeed);
    }

    // 初期状態(stateUpdate_ の設定と待機アニメ再生)
    ChangeState(STATE::IDLE);

    MV1SetDifColorScale(transform_.modelId, GetColorF(2.0f, 2.0f, 2.0f, 1.0f));
    SetEmissive(param_.emissive.r, param_.emissive.g, param_.emissive.b);

    // Enemy.mv1 does not find its texture by itself, so set it explicitly (same as Player)
    {
        const int tex = ResourceManager::GetInstance().Load(ResourceManager::SRC::ENEMY_TEX).handleId_;
        if (tex != -1)
        {
            const int texNum = MV1GetTextureNum(transform_.modelId);
            for (int i = 0; i < texNum; i++)
            {
                MV1SetTextureGraphHandle(transform_.modelId, i, tex, FALSE);
            }
        }
    }
}

float Enemy::GetSizeRate() const
{
    return param_.scale / PARAMS[(int)TYPE::NORMAL].scale;
}

void Enemy::Update()
{
    animationController_->Update();
    cutter_.Update();

    if (isCut_) return;

    ApplyGravity();

    if (invincibleTimer_ > 0) --invincibleTimer_;
    if (parryCooldown_ > 0) --parryCooldown_;
    if (parryEffectTimer_ > 0) --parryEffectTimer_;

    stateUpdate_();

    // ステージの範囲から出ないようにする(突進・ノックバック・押し合いも含めて)
    transform_.pos = Stage::ClampToArea(transform_.pos, ENEMY_AREA_RADIUS * GetSizeRate());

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
    stateTimer_ = param_.windupFrame;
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
    stateTimer_ = param_.cooldownFrame + GetRand(COOLDOWN_RAND);
    animationController_->Play(ANIM_TYPE::ATTACK_IDOL);
}

void Enemy::ChangeDamage()
{
    stateUpdate_ = std::bind(&Enemy::UpdateDamage, this);
    stateTimer_ = DAMAGE_STUN_FRAME;
    animationController_->Play(ANIM_TYPE::FLINCH, false, 0.0f, -1.0f, false, true);   // 怯みアニメ(連続被弾でも最初から再生)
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
    if (dist <= param_.lungeRange)
    {
        isMelee_ = (dist <= param_.meleeRange);   // 距離で攻撃の種類を決める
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
        // プレイヤーを貫通しないよう、手前まで近づいたらそれ以上は進まない
        // (横に避けられていて近づかないなら、そのまま通り過ぎる)
        const float stopDist = param_.meleeRange * LUNGE_STOP_RATE;
        const VECTOR playerPos = player_.GetTransform().pos;
        const VECTOR nextPos = VAdd(transform_.pos, VScale(attackDir_, param_.lungeSpeed));

        VECTOR toPlayerNow = VSub(playerPos, transform_.pos);
        VECTOR toPlayerNext = VSub(playerPos, nextPos);
        toPlayerNow.y = 0.0f;
        toPlayerNext.y = 0.0f;
        const float distNow = VSize(toPlayerNow);
        const float distNext = VSize(toPlayerNext);

        if (distNext >= stopDist || distNext >= distNow)
        {
            transform_.pos = nextPos;
        }
        else if (distNow > stopDist)
        {
            // 1フレーム分は進みすぎるので、ちょうど stopDist の位置まで進める
            // |toPlayerNow - attackDir_ * t| = stopDist を t について解く
            const float b = VDot(toPlayerNow, attackDir_);
            const float c = distNow * distNow - stopDist * stopDist;
            const float disc = b * b - c;
            if (disc >= 0.0f)
            {
                const float t = b - sqrtf(disc);
                if (t > 0.0f) transform_.pos = VAdd(transform_.pos, VScale(attackDir_, t));
            }
        }
    }

    // 後半に入った瞬間に1回だけ当たり判定
    if (!hitDone_ && stateTimer_ <= half)
    {
        hitDone_ = true;
        float dist;
        DirToPlayer(dist);
        if (dist <= param_.hitRange)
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
                player_.TakeDamage(param_.attackDamage);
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
    transform_.pos = VAdd(transform_.pos, VScale(dir, param_.moveSpeed));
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
    return VSize(toPlayer) <= param_.detectRange;
}

void Enemy::DrawDetectRange() const
{
    const VECTOR c = transform_.pos;
    const float y = c.y + DETECT_DRAW_OFFSET_Y;

    // 範囲内に入ったら赤、外なら緑
    const unsigned int color = IsDetectPlayer() ? 0xff0000 : 0x00ff00;

    const float r = param_.detectRange;
    for (int i = 0; i < DETECT_SEGMENTS; i++)
    {
        float a0 = DX_TWO_PI_F * i / DETECT_SEGMENTS;
        float a1 = DX_TWO_PI_F * (i + 1) / DETECT_SEGMENTS;

        VECTOR p0 = VGet(c.x + cosf(a0) * r, y, c.z + sinf(a0) * r);
        VECTOR p1 = VGet(c.x + cosf(a1) * r, y, c.z + sinf(a1) * r);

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

#ifdef _DEBUG
    // 弱点の位置の確認用(切られた後は出さない)
    if (!isCut_) DrawSphere3D(corePos_, 10, 12, 0xffffff, 0xffffff, true);
#endif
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

    // 通常の発光色 → 赤 へ k の割合で寄せる
    const COLOR_F& e = param_.emissive;
    SetEmissive(e.r + (1.0f - e.r) * k,
                e.g * (1.0f - k),
                e.b * (1.0f - k));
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

bool Enemy::TryParry(const VECTOR& attackerPos, const VECTOR& effectPos)
{
    if (param_.parryRate <= 0 || isCut_ || isDead_) return false;
    if (parryCooldown_ > 0) return false;

    // 攻撃中・よろけ中(ジャストシノギされた後など)は弾けない = プレイヤーの攻めどころ
    if (state_ != STATE::IDLE && state_ != STATE::CHASE &&
        state_ != STATE::WINDUP && state_ != STATE::COOLDOWN) return false;

    // 正面からの攻撃だけ弾く(モデルは -Z が正面。FacePlayer() 参照)
    VECTOR toAttacker = VSub(attackerPos, transform_.pos);
    toAttacker.y = 0.0f;
    if (VSize(toAttacker) < 0.001f) return false;
    toAttacker = VNorm(toAttacker);
    const VECTOR front = VScale(transform_.quaRot.GetForward(), -1.0f);
    if (VDot(toAttacker, front) < ENEMY_PARRY_DOT) return false;

    // 確率で弾く。続けて斬られていたら必ず弾く
    if (hitStreak_ < ENEMY_PARRY_FORCE_HITS && GetRand(99) >= param_.parryRate) return false;

    // ---- シノギ成功 ----
    hitStreak_ = 0;
    parryCooldown_ = ENEMY_PARRY_COOLDOWN;
    parryEffectTimer_ = ENEMY_PARRY_EFFECT_FRAME;
    parryEffectPos_ = effectPos;

    // 弾いた勢いのまま、すぐに近距離で反撃する(プレイヤーはシノギ返しを狙える)
    isMelee_ = true;
    ChangeState(STATE::WINDUP);
    stateTimer_ = ENEMY_COUNTER_WINDUP;
    FacePlayer();

    return true;
}

void Enemy::DrawParryEffect() const
{
    if (parryEffectTimer_ <= 0 || isCut_) return;   // 切られた後は Update が止まるので出さない

    const float t = (float)parryEffectTimer_ / ENEMY_PARRY_EFFECT_FRAME;   // 1 → 0

    // 刃がぶつかった所の光
    SetUseLighting(FALSE);
    SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * t));
    DrawSphere3D(parryEffectPos_, 45.0f * (1.5f - t), 12, ENEMY_PARRY_COLOR, ENEMY_PARRY_COLOR, TRUE);
    DrawSphere3D(parryEffectPos_, 20.0f * (1.5f - t), 12, 0xFFFFFF, 0xFFFFFF, TRUE);
    SetUseLighting(TRUE);

    // 火花(画面上で放射状に飛ぶ線)
    VECTOR sp = ConvWorldPosToScreenPos(parryEffectPos_);
    if (sp.z > 0.0f && sp.z < 1.0f)
    {
        const float elapsed = 1.0f - t;   // 0 → 1
        for (int i = 0; i < ENEMY_PARRY_SPARK_NUM; i++)
        {
            // 角度と長さを本数ごとに少しずらす(毎フレーム同じ値になるよう乱数は使わない)
            const float a = DX_TWO_PI_F * i / ENEMY_PARRY_SPARK_NUM + 0.37f * (i % 3);
            const float len = 60.0f + 25.0f * (i % 4);
            const float r0 = len * elapsed;
            const float r1 = r0 + len * 0.5f * t;
            SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(255 * t));
            DrawLineAA(sp.x + cosf(a) * r0, sp.y + sinf(a) * r0,
                       sp.x + cosf(a) * r1, sp.y + sinf(a) * r1,
                       (i % 2 == 0) ? 0xFFFFFF : ENEMY_PARRY_COLOR, 2.5f);
        }
    }

    // 出た瞬間に画面をうっすら光らせる
    if (t > 0.7f)
    {
        SetDrawBlendMode(DX_BLENDMODE_ADD, (int)(80 * (t - 0.7f) / 0.3f));
        DrawBox(0, 0, Application::SCREEN_SIZE_X, Application::SCREEN_SIZE_Y, ENEMY_PARRY_COLOR, TRUE);
    }

    SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
}

void Enemy::Release()
{
    // 複製モデルを解放する(倒した敵はシーンの途中で消えるため、ここで返す)
    if (transform_.modelId != -1)
    {
        ResourceManager::GetInstance().DeleteModelDuplicate(
            ResourceManager::SRC::ENEMY, transform_.modelId);
        transform_.modelId = -1;
    }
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
    ++hitStreak_;

    if (hp_ <= 0)
    {
        ChangeState(STATE::DEAD);
        return;
    }

    // スーパーアーマー(ボス)は攻撃を受けても行動を止めない
    if (param_.superArmor) return;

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