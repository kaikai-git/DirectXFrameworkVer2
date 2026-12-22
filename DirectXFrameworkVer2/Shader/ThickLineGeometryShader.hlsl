//線を、画面上で決まったピクセル幅のクアッドへ広げる

#include "CommonImage.hlsli"

cbuffer ThickLineBuffer : register(b3)
{
    float2 viewportSize; // 描画先のビューポートの大きさ（ピクセル）
    float lineWidth;     // 線の太さ（ピクセル）
    float padding;       // 定数バッファを16バイト単位にそろえるための余り
};

/**
 * @brief 片方の端がカメラの後ろにある線を、ニアクリップ面で切った位置の頂点を求める
 * @param inside ニアクリップ面より奥（クリップ空間のzが0以上）の頂点
 * @param outside カメラ側へはみ出した（zが負の）頂点
 * @return 2点を結ぶ線とニアクリップ面の交点にある頂点
 */
PSInput ClipToNearPlane(PSInput inside, PSInput outside)
{
    // D3Dの投影ではニアクリップ面がクリップ空間のz=0にあたり、zは線の上で直線的に変わる。
    // そのためzが0になる割合で補間すると、ちょうどニアクリップ面上の点になる。
    // insideのzは0以上、outsideのzは負なので、分母は必ず正になる。
    float t = inside.pos.z / (inside.pos.z - outside.pos.z);

    PSInput result;
    result.pos = lerp(inside.pos, outside.pos, t);
    result.col = lerp(inside.col, outside.col, t);
    result.tex = lerp(inside.tex, outside.tex, t);
    return result;
}

/**
 * @brief 頂点を画面上でピクセル単位にずらす
 * @param source ずらす頂点
 * @param pixelOffset ずらす量（ピクセル）
 * @param halfViewport ビューポートの大きさの半分
 * @return ずらした頂点
 */
PSInput OffsetInPixels(PSInput source, float2 pixelOffset, float2 halfViewport)
{
    PSInput result = source;

    // ピクセルをNDC（-1～1）へ戻した後、wを掛けてクリップ空間の量にする。
    // ラスタライザがwで割ったときにちょうど狙ったピクセル数だけずれ、zとwは変えないので深度も元の線と同じになる。
    result.pos.xy += pixelOffset / halfViewport * source.pos.w;
    return result;
}

[maxvertexcount(4)]
void main(line PSInput input[2], inout TriangleStream<PSInput> output)
{
    PSInput start = input[0];
    PSInput end = input[1];

    // 画面上の向きはwで割って求めるため、カメラの後ろの頂点（wが0以下になりうる）が混ざると向きが反転してクアッドが崩れる。
    // ラスタライザのクリップは広げた後にしか働かないため、広げる前にここでニアクリップ面で切っておく。
    if (start.pos.z < 0.0f && end.pos.z < 0.0f)
    {
        // 線全体がカメラの後ろにあり、画面に映らない。
        return;
    }
    if (start.pos.z < 0.0f)
    {
        start = ClipToNearPlane(end, start);
    }
    else if (end.pos.z < 0.0f)
    {
        end = ClipToNearPlane(start, end);
    }

    // NDCにビューポートの半分を掛けてピクセル単位にする。
    // NDCのままだと横長の画面で縦横の1の長さが違い、斜めの線の太さが向きによって変わってしまう。
    float2 halfViewport = viewportSize * 0.5f;
    float2 startScreen = start.pos.xy / start.pos.w * halfViewport;
    float2 endScreen = end.pos.xy / end.pos.w * halfViewport;
    float2 screenVector = endScreen - startScreen;
    float screenLength = length(screenVector);

    // 真上から見た縦線のように画面上でほぼ点になる線は向きが決まらず、正規化で0除算になる。
    // 1ピクセルの1万分の1未満なら点とみなし、横向きとして太さ分の小さな四角形で描く。
    float2 direction = float2(1.0f, 0.0f);
    if (screenLength > 1e-4f)
    {
        direction = screenVector / screenLength;
    }

    // 線の向きを反時計回りに90度回した方向へ、太さの半分ずつ両側に広げる。
    float halfWidth = lineWidth * 0.5f;
    float2 side = float2(-direction.y, direction.x) * halfWidth;

    // 両端も線の向きに沿って太さの半分だけ延ばす。
    // 延ばさないと、折れ線のつなぎ目の外側に、太さの分だけ欠けた隙間が見えるため。
    float2 extension = direction * halfWidth;

    // 開始側の右・開始側の左・終了側の右・終了側の左の順に出す。
    // この順では最初の三角形が画面上で時計回りになり、裏面カリングが有効な状態でも表として描かれる。
    // 2つ目の三角形はトライアングルストリップの規則で表裏の判定が反転するため、同じく表になる。
    output.Append(OffsetInPixels(start, -extension - side, halfViewport));
    output.Append(OffsetInPixels(start, -extension + side, halfViewport));
    output.Append(OffsetInPixels(end, extension - side, halfViewport));
    output.Append(OffsetInPixels(end, extension + side, halfViewport));
}
