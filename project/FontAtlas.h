#pragma once

#include <cstdint>
#include <string>
#include <unordered_map>

#include "EngineContext.h"
#include "Vector2.h"

// ════════════════════════════════════════════════════════════════════
// 1文字ぶんの情報
// ════════════════════════════════════════════════════════════════════
struct Glyph {
	Vector2 rectLeftTop{};   // アトラス上の位置（ピクセル）
	Vector2 rectSize{};      // 絵の大きさ（ピクセル）
	Vector2 offset{};        // 基準からのずれ。絵を置く位置を決める
	float   advance = 0.0f;  // 次の文字の基準までの距離
};

// ════════════════════════════════════════════════════════════════════
// フォントのアトラス
//   Windows が持っているフォントから1文字ずつ絵をもらい、
//   1枚の大きなテクスチャに並べたもの
//
//   用意する文字
//     ASCII・ひらがな・カタカナ・全角記号は最初から入る
//     漢字は数が多すぎるので、使うものを extraCharacters で渡す
//
//   色について
//     絵は白で焼いてあり、濃さだけを透明度に入れてある
//     描くときに色を掛ければ、どんな色の文字にもなる
// ════════════════════════════════════════════════════════════════════
class FontAtlas {
public:
	/// <summary>文字の絵を作って1枚のテクスチャに並べる</summary>
	/// <param name="fontSize">文字の高さ（ピクセル）</param>
	/// <param name="extraCharacters">追加で入れたい文字（漢字など）</param>
	void Initialize(const EngineContext& context, int fontSize,
		const std::wstring& extraCharacters = L"");

	/// <summary>並べた先のテクスチャ番号</summary>
	uint32_t GetTextureIndex() const { return textureIndex_; }

	/// <summary>1行の高さ（ピクセル）。改行の幅に使う</summary>
	float GetLineHeight() const { return lineHeight_; }

	/// <summary>作ったときの文字の高さ</summary>
	float GetFontSize() const { return static_cast<float>(fontSize_); }

	/// <summary>アトラス1辺の大きさ（確認用）</summary>
	uint32_t GetAtlasSize() const { return atlasSize_; }

	/// <summary>用意できた文字の数（確認用）</summary>
	uint32_t GetGlyphCount() const { return static_cast<uint32_t>(glyphs_.size()); }

	/// <summary>1文字ぶんの情報。用意されていない文字なら nullptr</summary>
	const Glyph* FindGlyph(wchar_t character) const;

private:
	//   文字コードから情報を引く表
	std::unordered_map<wchar_t, Glyph> glyphs_;

	uint32_t textureIndex_ = 0;
	uint32_t atlasSize_ = 0;
	int      fontSize_ = 32;
	float    lineHeight_ = 0.0f;
};