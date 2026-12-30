#include "FontAtlas.h"

#include <Windows.h>

#include <algorithm>
#include <vector>

#include "TextureManager.h"

namespace {

	// アトラス1辺の大きさ（ピクセル）
	//   32px の文字なら、これで 700 文字ほど入る
	constexpr uint32_t kAtlasSize = 1024;

	// 文字どうしの隙間
	//   0 にすると、隣の文字の端が1ピクセル混ざることがある
	constexpr uint32_t kPadding = 2;

	// GGO_GRAY8_BITMAP が返す濃さの最大値（0〜64 の65段階）
	constexpr int kMaxGrayLevel = 64;

	// 使うフォント。Windows に最初から入っているもの
	constexpr const wchar_t* kFontFaceName = L"Yu Gothic UI";

	// ════════════════════════════════════════════════════════════════
	// 既定で用意する文字
	// ════════════════════════════════════════════════════════════════
	std::wstring MakeDefaultCharacters() {

		std::wstring characters;

		//   ASCII（英数字と記号）
		for (wchar_t code = 0x20; code <= 0x7E; ++code) {
			characters += code;
		}

		//   ひらがな
		for (wchar_t code = 0x3041; code <= 0x3096; ++code) {
			characters += code;
		}

		//   カタカナ（長音符「ー」まで）
		for (wchar_t code = 0x30A1; code <= 0x30FC; ++code) {
			characters += code;
		}

		//   よく使う全角記号
		characters += L"、。「」『』・…！？％＋－×÷＝　";

		return characters;
	}

	// ════════════════════════════════════════════════════════════════
	// フォントと作業用の DC をまとめて持ち、自動で片付ける
	//   Windows の API は「作ったら手で閉じる」形なので、
	//   途中で return しても必ず閉じるよう、デストラクタに任せる
	// ════════════════════════════════════════════════════════════════
	class ScopedFontDC {
	public:
		ScopedFontDC(const std::wstring& faceName, int fontSize) {

			LOGFONTW logFont{};
			logFont.lfHeight = -fontSize;        // 負 ＝ 文字の高さをピクセルで指定
			logFont.lfWeight = FW_NORMAL;
			logFont.lfCharSet = SHIFTJIS_CHARSET;
			logFont.lfQuality = PROOF_QUALITY;   // なめらかに作る

			//   lfFaceName は固定長の配列（Windows の形）
			//     はみ出さない長さだけ写す
			//     残りは {} が 0 で埋めてあるので、終端は済んでいる
			faceName.copy(logFont.lfFaceName, LF_FACESIZE - 1);

			font_ = CreateFontIndirectW(&logFont);
			if (font_ == nullptr) {
				return;
			}

			hdc_ = CreateCompatibleDC(nullptr);
			if (hdc_ == nullptr) {
				return;
			}

			previousFont_ = SelectObject(hdc_, font_);
		}

		~ScopedFontDC() {

			if (hdc_ != nullptr) {
				if (previousFont_ != nullptr) {
					SelectObject(hdc_, previousFont_);
				}
				DeleteDC(hdc_);
			}

			if (font_ != nullptr) {
				DeleteObject(font_);
			}
		}

		//   ハンドルを2つ持つので、複製されると二重解放になる
		ScopedFontDC(const ScopedFontDC&) = delete;
		ScopedFontDC& operator=(const ScopedFontDC&) = delete;

		HDC Get() const { return hdc_; }
		bool IsValid() const { return hdc_ != nullptr && font_ != nullptr; }

	private:
		HFONT   font_ = nullptr;
		HDC     hdc_ = nullptr;
		HGDIOBJ previousFont_ = nullptr;
	};

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 文字の絵を作って1枚のテクスチャに並べる
// ════════════════════════════════════════════════════════════════════
void FontAtlas::Initialize(const EngineContext& context, int fontSize,
	const std::wstring& extraCharacters) {

	fontSize_ = fontSize;
	atlasSize_ = kAtlasSize;

	ScopedFontDC fontDC(kFontFaceName, fontSize);

	if (!fontDC.IsValid()) {
		return;
	}

	//   行の高さと、行の上端から基準線までの距離
	TEXTMETRICW textMetric{};
	GetTextMetricsW(fontDC.Get(), &textMetric);

	lineHeight_ = static_cast<float>(textMetric.tmHeight);
	const float ascent = static_cast<float>(textMetric.tmAscent);

	// ────────────────────────────────────────────────────────────────
	// アトラスの下書き（CPU 側）
	//   全部 0 ＝ 透明から始める
	// ────────────────────────────────────────────────────────────────
	std::vector<uint8_t> atlas(static_cast<size_t>(kAtlasSize) * kAtlasSize * 4, 0);

	//   次に文字を置く位置
	uint32_t cursorX = kPadding;
	uint32_t cursorY = kPadding;
	uint32_t rowHeight = 0;

	const std::wstring characters = MakeDefaultCharacters() + extraCharacters;

	//   GetGlyphOutlineW に渡す「変形しない」行列
	constexpr MAT2 kIdentity = { { 0,1 },{ 0,0 },{ 0,0 },{ 0,1 } };

	//   文字ごとに作り直さないよう、外に1つ置いて使い回す
	std::vector<BYTE> glyphBits;

	for (wchar_t character : characters) {

		//   同じ文字が2回来ても1回だけ
		if (glyphs_.contains(character)) {
			continue;
		}

		// ───── ① どれだけの大きさになるかを先に訊く ─────
		GLYPHMETRICS metrics{};
		const DWORD bitsSize = GetGlyphOutlineW(
			fontDC.Get(), character, GGO_GRAY8_BITMAP, &metrics, 0, nullptr, &kIdentity);

		if (bitsSize == GDI_ERROR) {
			continue;
		}

		// ───── ② 絵をもらう（空白は絵が無いので 0 バイト） ─────
		if (bitsSize > 0) {
			glyphBits.resize(bitsSize);
			GetGlyphOutlineW(fontDC.Get(), character, GGO_GRAY8_BITMAP,
				&metrics, bitsSize, glyphBits.data(), &kIdentity);
		}

		const uint32_t width = metrics.gmBlackBoxX;
		const uint32_t height = metrics.gmBlackBoxY;

		// ───── ③ 置き場所を決める。右端まで来たら次の行へ ─────
		if (cursorX + width + kPadding > kAtlasSize) {
			cursorX = kPadding;
			cursorY += rowHeight + kPadding;
			rowHeight = 0;
		}

		//   下端まで埋まったら、これ以上は入らない
		if (cursorY + height + kPadding > kAtlasSize) {
			break;
		}

		// ───── ④ 下書きに写す ─────
		if (bitsSize > 0) {

			//   GDI の1行は、バイト数が4の倍数になるよう余白が足されている
			const uint32_t pitch = (width + 3) / 4 * 4;

			for (uint32_t y = 0; y < height; ++y) {
				for (uint32_t x = 0; x < width; ++x) {

					const int gray = glyphBits[static_cast<size_t>(pitch) * y + x];

					const size_t index =
						((static_cast<size_t>(cursorY) + y) * kAtlasSize + cursorX + x) * 4;

					//   色は白で固定。濃さは透明度に入れる
					atlas[index + 0] = 255;
					atlas[index + 1] = 255;
					atlas[index + 2] = 255;
					atlas[index + 3] = static_cast<uint8_t>(gray * 255 / kMaxGrayLevel);
				}
			}
		}

		// ───── ⑤ どこに置いたかを覚える ─────
		Glyph glyph{};
		glyph.rectLeftTop = { static_cast<float>(cursorX), static_cast<float>(cursorY) };
		glyph.rectSize = { static_cast<float>(width), static_cast<float>(height) };
		glyph.offset = {
			static_cast<float>(metrics.gmptGlyphOrigin.x),
			ascent - static_cast<float>(metrics.gmptGlyphOrigin.y),
		};
		glyph.advance = static_cast<float>(metrics.gmCellIncX);

		glyphs_[character] = glyph;

		cursorX += width + kPadding;
		rowHeight = (std::max)(rowHeight, height);
	}

	// ────────────────────────────────────────────────────────────────
	// 下書きをテクスチャにする
	// ────────────────────────────────────────────────────────────────
	const std::string key = "font:" + std::to_string(fontSize);

	textureIndex_ = context.textureManager->CreateFromPixels(
		key, kAtlasSize, kAtlasSize, atlas.data());
}

// ════════════════════════════════════════════════════════════════════
// 1文字ぶんの情報を引く
// ════════════════════════════════════════════════════════════════════
const Glyph* FontAtlas::FindGlyph(wchar_t character) const {

	if (!glyphs_.contains(character)) {
		return nullptr;
	}

	return &glyphs_.at(character);
}