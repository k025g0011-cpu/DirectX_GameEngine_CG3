#pragma once

#include <cstdint>
#include <memory>
#include <vector>
#include <string>

#include "EngineContext.h"
#include "FontAtlas.h"
#include "MathUtility.h"
#include "Sprite.h"

// ════════════════════════════════════════════════════════════════════
// 文字列の揃え方
//   渡した位置が、文字列のどこを指すかを決める
// ════════════════════════════════════════════════════════════════════
enum class TextAlign {
	Left,     // 渡した位置が左端
	Center,   // 渡した位置が中央
	Right,    // 渡した位置が右端
};

// ════════════════════════════════════════════════════════════════════
// 画面に貼る2Dの描画を受け付ける係
//
//   毎フレーム DrawImage / DrawRect で積む → Draw() でまとめて描く
//   積んだものは Draw() で消えるので、出し続けたいものは毎フレーム呼ぶ
//
//   PrimitiveDrawer と同じ形。積むものが線ではなく四角形というだけ
//
//   なぜ「毎フレーム呼ぶ」形なのか
//     スコアや HP のように中身が毎フレーム変わるものは、
//     オブジェクトを作って持ち続けるより、毎回書くほうが単純で間違えにくい
//     消し忘れも起きない（呼ぶのをやめれば消える）
//
//   座標は画面ピクセル。左上が (0, 0)
// ════════════════════════════════════════════════════════════════════
class UIDrawer {
public:
	/// <summary>道具を受け取り、塗りつぶし用の白い画像を読み込む</summary>
	/// <param name="screenSize">画面の大きさ（ピクセル）</param>
	void Initialize(const EngineContext& context, const Vector2& screenSize);

	/// <summary>画像を1枚積む</summary>
	/// <param name="position">左上の位置（ピクセル）</param>
	/// <param name="size">描く大きさ（ピクセル）</param>
	/// <param name="color">掛け合わせる色。白なら画像そのまま</param>
	void DrawImage(uint32_t textureSrvIndex, const Vector2& position, const Vector2& size,
		const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f });

	/// <summary>画像の一部だけを切り出して積む</summary>
	///   1枚の画像に複数の絵をまとめたもの（アトラス）から選ぶときに使う
	///   文字の描画もこれを使う
	/// <param name="rectLeftTop">元画像の左上からの位置（ピクセル）</param>
	/// <param name="rectSize">切り出す大きさ（ピクセル）</param>
	void DrawImageRect(uint32_t textureSrvIndex, const Vector2& position, const Vector2& size,
		const Vector2& rectLeftTop, const Vector2& rectSize,
		const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f });

	/// <summary>塗りつぶした四角形を積む</summary>
	///   真っ白な画像に色を掛けて作っている（専用のシェーダーを足さずに済む）
	void DrawRect(const Vector2& position, const Vector2& size, const Vector4& color);

	// ────────────────────────────────────────────────────────────────
	// 文字
	//   名前が DrawText でないのは、Windows.h が DrawText をマクロに
	//   しているため。そのまま使うと置き換えられて壊れる
	// ────────────────────────────────────────────────────────────────

	/// <summary>文字列を積む。改行（\n）で行が変わる</summary>
	/// <param name="text">描く文字列。日本語を書くときは L"..." と書く</param>
	/// <param name="position">揃え方によって、左端・中央・右端のどれかになる</param>
	/// <param name="fontSize">文字の高さ（ピクセル）</param>
	/// <param name="color">文字の色</param>
	/// <param name="align">揃え方。行ごとに揃う</param>
	void DrawString(std::wstring_view text, const Vector2& position, float fontSize,
		const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
		TextAlign align = TextAlign::Left);

	/// <summary>UTF-8 の文字列を積む（L を付け忘れても書けるように）</summary>
	///   毎回変換が走るので、毎フレーム長い文字を出すなら上を使う
	void DrawString(const std::string& text, const Vector2& position, float fontSize,
		const Vector4& color = { 1.0f, 1.0f, 1.0f, 1.0f },
		TextAlign align = TextAlign::Left);

	/// <summary>その文字列を描いたときの幅（ピクセル）</summary>
	///   改行があれば、一番長い行の幅を返す
	float MeasureString(std::wstring_view text, float fontSize) const;

	/// <summary>メニューのボタンを1つ積み、決定されたかを返す</summary>
	///   選択がどこにあるかは呼ぶ側が持つ。ここは見た目と判定だけ
	/// <param name="isSelected">いま選ばれているか</param>
	/// <returns>選ばれている状態で Submit が押された瞬間なら true</returns>
	bool Button(std::wstring_view label, const Vector2& position, const Vector2& size,
		bool isSelected);


	/// <summary>横に伸びるゲージを積む（HP・経験値など）</summary>
	/// <param name="value">0〜1。外に出ても内側に丸める</param>
	/// <param name="fillColor">伸びる部分の色</param>
	/// <param name="backColor">空の部分の色</param>
	void DrawProgressBar(const Vector2& position, const Vector2& size, float value,
		const Vector4& fillColor, const Vector4& backColor);

	/// <summary>画面の大きさ（ピクセル）</summary>
	///   中央に置くときなどに使う。1280 と決め打ちしないこと
	const Vector2& GetScreenSize() const { return screenSize_; }


	/// <summary>積んだものを全部描いて、積み場所を空にする</summary>
	///   呼ぶのは Renderer だけ
	void Draw();

	/// <summary>今フレームに積まれた枚数（デバッグ表示用）</summary>
	uint32_t GetDrawCount() const { return static_cast<uint32_t>(used_); }

	/// <summary>文字の絵の一覧</summary>
	const FontAtlas& GetFontAtlas() const { return fontAtlas_; }
private:
	/// <summary>プールから1枚借りて、基本の設定を済ませる</summary>
	///   足りなければ1枚だけ作る
	Sprite& Take(uint32_t textureSrvIndex, const Vector2& position,
		const Vector2& size, const Vector4& color);

	/// <summary>改行を含まない1行ぶんを積む</summary>
	///   揃えの計算は呼ぶ側が済ませ、ここは左端から並べるだけ
	void DrawLineOfText(std::wstring_view line, const Vector2& position,
		float scale, const Vector4& color);

	// 借りている道具
	EngineContext context_{};

	// 画面の大きさ。Sprite の平行投影行列に渡す
	Vector2 screenSize_{ 1280.0f, 720.0f };

	// 真っ白な1ピクセル画像。四角形の塗りつぶしに使う
	uint32_t whiteTextureIndex_ = 0;

	// 文字の絵。初期化で1回だけ作る
	FontAtlas fontAtlas_;

	// スプライトの置き場
	//   1回の描画につき1枚いる（それぞれが自分の定数バッファを持つため）
	//   一番多く描いたフレームの枚数で止まり、そこから増えない
	std::vector<std::unique_ptr<Sprite>> pool_;

	// 今フレームに使った枚数。Draw() で 0 に戻る
	size_t used_ = 0;
};