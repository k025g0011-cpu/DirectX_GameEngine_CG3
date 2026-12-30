#include "UIDrawer.h"

#include <cassert>
#include <algorithm>

#include "Logger.h"
#include "TextureManager.h"

namespace {

	// 四角形の塗りつぶしに使う、真っ白な1ピクセル画像
	constexpr const char* kWhiteTexturePath = "resources/white1x1.png";

	// 文字の大きさ（ピクセル）
	//   大きく作っておけば、小さく描くぶんにはきれいに出る
	constexpr int kFontSize = 32;

	// 揃え方から「幅の何倍ずらすか」を出す
	float AlignRatio(TextAlign align) {

		switch (align) {
		case TextAlign::Center: return 0.5f;
		case TextAlign::Right:  return 1.0f;
		default:                return 0.0f;
		}
	}

}   // namespace

// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void UIDrawer::Initialize(const EngineContext& context, const Vector2& screenSize) {

	assert(context.dxCommon != nullptr);
	assert(context.textureManager != nullptr);

	context_ = context;
	screenSize_ = screenSize;

	//   色だけの四角形は「白い画像に色を掛ける」ことで作る
	//     四角形専用のシェーダーとパイプラインを足さずに済む
	whiteTextureIndex_ = context_.textureManager->Load(kWhiteTexturePath);

	//   文字の絵を用意する。起動時に1回だけ
	fontAtlas_.Initialize(context_, kFontSize);
}

// ════════════════════════════════════════════════════════════════════
// プールから1枚借りる
// ════════════════════════════════════════════════════════════════════
Sprite& UIDrawer::Take(uint32_t textureSrvIndex, const Vector2& position,
	const Vector2& size, const Vector4& color) {

	//   足りなければ1枚だけ足す
	if (used_ == pool_.size()) {

		std::unique_ptr<Sprite> created = std::make_unique<Sprite>();

		//   ここで渡す画像と大きさは仮。借りるときに毎回入れ直す
		created->Initialize(context_.dxCommon, context_.textureManager,
			whiteTextureIndex_, { 1.0f, 1.0f }, screenSize_);

		pool_.push_back(std::move(created));
	}

	Sprite& sprite = *pool_[used_];
	++used_;

	//   前に使ったときの設定が残っているので、使う値は全部入れ直す
	//     入れ忘れた項目だけが、前フレームの値のまま描かれてしまう
	sprite.SetTextureIndex(textureSrvIndex);   // 切り出し範囲も画像全体に戻る
	sprite.SetPosition(position);
	sprite.SetSize(size);
	sprite.SetRotation(0.0f);
	sprite.SetAnchorPoint({ 0.0f, 0.0f });
	sprite.GetMaterialData()->color = color;

	return sprite;
}

// ════════════════════════════════════════════════════════════════════
// 積む
// ════════════════════════════════════════════════════════════════════
void UIDrawer::DrawImage(uint32_t textureSrvIndex, const Vector2& position,
	const Vector2& size, const Vector4& color) {

	Take(textureSrvIndex, position, size, color);
}

void UIDrawer::DrawImageRect(uint32_t textureSrvIndex, const Vector2& position, const Vector2& size,
	const Vector2& rectLeftTop, const Vector2& rectSize, const Vector4& color) {

	//   Take の中の SetTextureIndex が切り出しを戻すので、そのあとに指定する
	Sprite& sprite = Take(textureSrvIndex, position, size, color);
	sprite.SetTextureRect(rectLeftTop, rectSize);
}

void UIDrawer::DrawRect(const Vector2& position, const Vector2& size, const Vector4& color) {

	Take(whiteTextureIndex_, position, size, color);
}

// ════════════════════════════════════════════════════════════════════
// 文字列を積む
//   改行で区切り、行ごとに揃えてから並べる
// ════════════════════════════════════════════════════════════════════
void UIDrawer::DrawString(std::wstring_view text, const Vector2& position,
	float fontSize, const Vector4& color, TextAlign align) {

	//   アトラスは決まった大きさで焼いてあるので、頼まれた大きさとの比を出す
	const float scale = fontSize / fontAtlas_.GetFontSize();
	const float lineStep = fontAtlas_.GetLineHeight() * scale;
	const float ratio = AlignRatio(align);

	float lineTop = position.y;
	size_t lineBegin = 0;

	while (lineBegin <= text.size()) {

		//   この行の終わり。改行が無ければ文字列の終わり
		const size_t newLine = text.find(L'\n', lineBegin);
		const size_t lineEnd =
			(newLine == std::wstring_view::npos) ? text.size() : newLine;

		//   コピーを作らず、この範囲だけを指す
		const std::wstring_view line = text.substr(lineBegin, lineEnd - lineBegin);

		//   行ごとに幅が違うので、行ごとに揃え直す
		const Vector2 lineStart{
			position.x - MeasureString(line, fontSize) * ratio,
			lineTop,
		};

		DrawLineOfText(line, lineStart, scale, color);

		lineTop += lineStep;

		//   改行の次の文字から。改行が無ければ size + 1 になって抜ける
		lineBegin = lineEnd + 1;
	}
}

// ════════════════════════════════════════════════════════════════════
// UTF-8 の文字列を積む
// ════════════════════════════════════════════════════════════════════
void UIDrawer::DrawString(const std::string& text, const Vector2& position,
	float fontSize, const Vector4& color, TextAlign align) {

	DrawString(ConvertString(text), position, fontSize, color, align);
}

// ════════════════════════════════════════════════════════════════════
// 改行を含まない1行ぶんを積む
//   ペンを進めながら、1文字ずつ切り出して並べる
// ════════════════════════════════════════════════════════════════════
void UIDrawer::DrawLineOfText(std::wstring_view line, const Vector2& position,
	float scale, const Vector4& color) {

	Vector2 pen = position;

	for (wchar_t character : line) {

		const Glyph* glyph = fontAtlas_.FindGlyph(character);

		//   用意していない文字（漢字など）は、何も描かずに飛ばす
		if (glyph == nullptr) {
			continue;
		}

		//   絵のある文字だけ積む。空白は送り幅を進めるだけ
		if (glyph->rectSize.x > 0.0f && glyph->rectSize.y > 0.0f) {

			const Vector2 drawPosition{
				pen.x + glyph->offset.x * scale,
				pen.y + glyph->offset.y * scale,
			};

			const Vector2 drawSize{
				glyph->rectSize.x * scale,
				glyph->rectSize.y * scale,
			};

			//   切り出す範囲は焼いたときのまま。描く大きさだけ scale で変える
			DrawImageRect(fontAtlas_.GetTextureIndex(), drawPosition, drawSize,
				glyph->rectLeftTop, glyph->rectSize, color);
		}

		pen.x += glyph->advance * scale;
	}
}

// ════════════════════════════════════════════════════════════════════
// 文字列の幅
//   実際には描かず、送り幅だけを足していく
// ════════════════════════════════════════════════════════════════════
float UIDrawer::MeasureString(std::wstring_view text, float fontSize) const {

	const float scale = fontSize / fontAtlas_.GetFontSize();

	//   改行があるので、一番長い行を答える
	float longestWidth = 0.0f;
	float currentWidth = 0.0f;

	for (wchar_t character : text) {

		if (character == L'\n') {
			longestWidth = (std::max)(longestWidth, currentWidth);
			currentWidth = 0.0f;
			continue;
		}

		const Glyph* glyph = fontAtlas_.FindGlyph(character);

		if (glyph != nullptr) {
			currentWidth += glyph->advance * scale;
		}
	}

	return (std::max)(longestWidth, currentWidth);
}

// ════════════════════════════════════════════════════════════════════
// 横に伸びるゲージ
//   四角を2枚重ねているだけ
// ════════════════════════════════════════════════════════════════════
void UIDrawer::DrawProgressBar(const Vector2& position, const Vector2& size,
	float value, const Vector4& fillColor, const Vector4& backColor) {

	//   0〜1 の外に出た値をそのまま使うと、バーが枠からはみ出す
	const float ratio = std::clamp(value, 0.0f, 1.0f);

	DrawRect(position, size, backColor);

	if (ratio > 0.0f) {
		DrawRect(position, { size.x * ratio, size.y }, fillColor);
	}
}

// ════════════════════════════════════════════════════════════════════
// まとめて描いて、積み場所を空にする
// ════════════════════════════════════════════════════════════════════
void UIDrawer::Draw() {

	for (size_t i = 0; i < used_; ++i) {
		pool_[i]->Draw();
	}

	//   作ったスプライトは捨てない。枚数だけ 0 に戻す
	used_ = 0;
}