// 斬撃ラインの光(敵モデルへの重ね描き用)の頂点シェーダー本体
// 読み込む側で VERTEX_INPUT を決めてから include する
//   DX_MV1_VERTEX_TYPE_1FRAME / 4FRAME / 8FRAME に対応

// VS/PS共通
#include "../Common/VertexToPixelHeader.hlsli"

// OUT
#define VS_OUTPUT VertexToPixelLit
#include "../Common/Vertex/VertexShader3DHeader.hlsli"

// 元の描画と同じ深度になるので、ほんの少しだけ手前に出してちらつきを防ぐ
#define DEPTH_BIAS (0.00005f)

VS_OUTPUT main(VS_INPUT VSInput)
{
    VS_OUTPUT ret;

    float4 lLocalPosition = float4(VSInput.pos, 1.0f);
    float4 lWorldPosition;
    float3 lNormal;

#if (VERTEX_INPUT == DX_MV1_VERTEX_TYPE_1FRAME)

    // 剛体: 1つの行列でローカル → ワールド
    lWorldPosition.xyz = mul(lLocalPosition, g_base.localWorldMatrix);
    lNormal = mul(VSInput.norm, (float3x3) g_base.localWorldMatrix);

#else

    // スキニング: ボーンの ローカル→ワールド行列 をウエイトで合成
    float4 lLocalWorldMatrix[3];
    lLocalWorldMatrix[0] = g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.x + 0] * VSInput.blendWeight0.x;
    lLocalWorldMatrix[1] = g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.x + 1] * VSInput.blendWeight0.x;
    lLocalWorldMatrix[2] = g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.x + 2] * VSInput.blendWeight0.x;

    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.y + 0] * VSInput.blendWeight0.y;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.y + 1] * VSInput.blendWeight0.y;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.y + 2] * VSInput.blendWeight0.y;

    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.z + 0] * VSInput.blendWeight0.z;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.z + 1] * VSInput.blendWeight0.z;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.z + 2] * VSInput.blendWeight0.z;

    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.w + 0] * VSInput.blendWeight0.w;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.w + 1] * VSInput.blendWeight0.w;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices0.w + 2] * VSInput.blendWeight0.w;

#if (VERTEX_INPUT == DX_MV1_VERTEX_TYPE_8FRAME)
    // 5～8本目のボーン
    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.x + 0] * VSInput.blendWeight1.x;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.x + 1] * VSInput.blendWeight1.x;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.x + 2] * VSInput.blendWeight1.x;

    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.y + 0] * VSInput.blendWeight1.y;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.y + 1] * VSInput.blendWeight1.y;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.y + 2] * VSInput.blendWeight1.y;

    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.z + 0] * VSInput.blendWeight1.z;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.z + 1] * VSInput.blendWeight1.z;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.z + 2] * VSInput.blendWeight1.z;

    lLocalWorldMatrix[0] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.w + 0] * VSInput.blendWeight1.w;
    lLocalWorldMatrix[1] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.w + 1] * VSInput.blendWeight1.w;
    lLocalWorldMatrix[2] += g_localWorldMatrix.lwMatrix[VSInput.blendIndices1.w + 2] * VSInput.blendWeight1.w;
#endif

    lWorldPosition.x = dot(lLocalPosition, lLocalWorldMatrix[0]);
    lWorldPosition.y = dot(lLocalPosition, lLocalWorldMatrix[1]);
    lWorldPosition.z = dot(lLocalPosition, lLocalWorldMatrix[2]);

    lNormal.x = dot(VSInput.norm, lLocalWorldMatrix[0].xyz);
    lNormal.y = dot(VSInput.norm, lLocalWorldMatrix[1].xyz);
    lNormal.z = dot(VSInput.norm, lLocalWorldMatrix[2].xyz);

#endif

    lWorldPosition.w = 1.0f;
    ret.worldpos = lWorldPosition.xyz;

    // ワールド → ビュー → 射影
    float4 lViewPosition;
    lViewPosition.xyz = mul(lWorldPosition, g_base.viewMatrix);
    lViewPosition.w = 1.0f;
    ret.vwPos = lViewPosition.xyz;
    ret.svPos = mul(lViewPosition, g_base.projectionMatrix);
    ret.svPos.z -= DEPTH_BIAS * ret.svPos.w;

    ret.normal = normalize(lNormal);

    // 使わない値
    ret.uv = VSInput.uv0.xy;
    ret.diffuse = float4(1.0f, 1.0f, 1.0f, 1.0f);
    ret.lightDir = float3(0.0f, 0.0f, 0.0f);
    ret.lightAtPos = float3(0.0f, 0.0f, 0.0f);

    return ret;
}
