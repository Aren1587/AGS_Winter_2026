#pragma once
#include <DxLib.h>
#include <math.h>

// ================================================================
//  RisingUI : Metal Gear Rising style menu drawing helpers
//  (header only / ASCII only)
//
//  Look: black base cut by a diagonal slash, red accent, skewed bars.
//  The selected bar slides open as a white bar with a red edge.
// ================================================================
namespace RisingUI
{
	constexpr int SKEW = 22;   // slant of a bar (px, top edge is shifted right)

	inline unsigned int Red(void) { return GetColor(224, 22, 32); }
	inline unsigned int White(void) { return GetColor(238, 238, 238); }

	// Move cur toward target (call once per frame). rate: 0..1
	inline float Approach(float cur, float target, float rate)
	{
		cur += (target - cur) * rate;
		if (fabsf(target - cur) < 0.002f) cur = target;
		return cur;
	}

	// Skewed bar (parallelogram). skew > 0 leans right.
	inline void FillBar(int x, int y, int w, int h, int skew, unsigned int col)
	{
		DrawQuadrangle(x + skew, y, x + w + skew, y, x + w, y + h, x, y + h, col, TRUE);
	}

	inline void FrameBar(int x, int y, int w, int h, int skew, unsigned int col)
	{
		DrawQuadrangle(x + skew, y, x + w + skew, y, x + w, y + h, x, y + h, col, FALSE);
	}

	// Scanlines + thin red lines drifting sideways
	inline void DrawNoise(int W, int H, int time)
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 40);
		for (int y = 0; y < H; y += 3)
		{
			DrawLine(0, y, W, y, GetColor(0, 0, 0));
		}

		for (int i = 0; i < 4; i++)
		{
			int y = (time * (2 + i) + i * 197) % H;
			int len = 120 + i * 90;
			int x = (time * (5 + i * 3) + i * 331) % (W + len) - len;
			SetDrawBlendMode(DX_BLENDMODE_ALPHA, 70);
			DrawLine(x, y, x + len, y, Red());
		}
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
	}

	// Full screen background for the title: black split by a diagonal slash.
	// The two halves are shifted apart a little and a red gap shows between them.
	inline void DrawBackground(int W, int H, int time)
	{
		DrawBox(0, 0, W, H, GetColor(6, 6, 8), TRUE);

		const int topX = (int)(W * 0.66f);
		const int botX = (int)(W * 0.34f);
		const int gap = 10 + (int)(3.0f * sinf(time * 0.05f));

		// red gap (behind both halves)
		DrawQuadrangle(topX, 0, topX + gap + 6, 0, botX + gap + 6, H, botX, H, Red(), TRUE);

		// lower-left half
		DrawQuadrangle(0, 0, topX, 0, botX, H, 0, H, GetColor(18, 18, 22), TRUE);

		// upper-right half (shifted along the slash)
		DrawQuadrangle(topX + gap, -gap, W, -gap, W, H, botX + gap, H, GetColor(10, 10, 13), TRUE);

		// white edge on the lower-left half
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
		DrawLine(topX, 0, botX, H, White());
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

		DrawNoise(W, H, time);
	}

	// Dim overlay for the pause menu: dark screen with red bars top and bottom
	inline void DrawOverlay(int W, int H, int time)
	{
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 185);
		DrawBox(0, 0, W, H, GetColor(0, 0, 0), TRUE);
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);

		DrawBox(0, 0, W, 6, Red(), TRUE);
		DrawBox(0, H - 6, W, H, Red(), TRUE);

		DrawNoise(W, H, time);
	}

	// Heading: white text on a skewed black bar with a red stripe
	inline void DrawHeader(int x, int y, int w, int h, const char* text, int font, int time)
	{
		FillBar(x, y, w, h, SKEW, GetColor(10, 10, 12));
		FillBar(x, y, 10, h, SKEW, Red());
		FrameBar(x, y, w, h, SKEW, GetColor(110, 110, 116));

		int fh = GetFontSizeToHandle(font);
		int ty = y + (h - fh) / 2;
		DrawStringToHandle(x + SKEW + 26, ty, text, White(), font);
	}

	// Menu bar.  anim: 0 (not selected) .. 1 (fully selected)
	inline void DrawMenuItem(int x, int y, int w, int h, const char* label, int font, float anim, bool selected, int time)
	{
		// base bar
		SetDrawBlendMode(DX_BLENDMODE_ALPHA, 200);
		FillBar(x, y, w, h, SKEW, GetColor(14, 14, 18));
		SetDrawBlendMode(DX_BLENDMODE_NOBLEND, 0);
		FrameBar(x, y, w, h, SKEW, selected ? GetColor(150, 150, 156) : GetColor(60, 60, 66));

		// selected: red bar slides open, then a white bar on top of it
		if (anim > 0.001f)
		{
			int rw = (int)(w * anim);
			FillBar(x, y, rw, h, SKEW, Red());

			const int inset = 8;
			int ww = rw - inset * 2;
			if (ww > 0)
			{
				int ih = h - inset;
				int iskew = SKEW * ih / h;
				FillBar(x + inset, y + inset / 2, ww, ih, iskew, White());
			}

			// flickering marker on the left
			if ((time / 4) % 6 != 0)
			{
				int my = y + h / 2;
				DrawTriangle(x - 26, my - 9, x - 26, my + 9, x - 10, my, Red(), TRUE);
			}
		}

		// label (gray -> black while the white bar opens)
		int fh = GetFontSizeToHandle(font);
		int ty = y + (h - fh) / 2;
		int shade = (int)(150.0f * (1.0f - anim));
		unsigned int col = (anim > 0.55f) ? GetColor(8, 8, 10) : GetColor(110 + shade / 3, 110 + shade / 3, 116 + shade / 3);
		DrawStringToHandle(x + SKEW + 26, ty, label, col, font);
	}
}
