#pragma once

#include <string>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// プレイヤーの移動
//   入力を読んで、持ち主を平面上で動かす
//
//   入力は「名前」で受け取るので、
//   キーボードでもパッドでも、このファイルは何も変わらない
//
//   高さ（Y）は触らない。ジャンプと重力は当たり判定の回で足す
// ════════════════════════════════════════════════════════════════════
class PlayerMover : public Component {
public:
	void Update() override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "PlayerMover"; }

	float GetWalkSpeed() const { return walkSpeed_; }
	void SetWalkSpeed(float speed) { walkSpeed_ = speed; }

private:
	/// <summary>ジャンプの入力と猶予を処理する</summary>
	///   横の入力が無くても効かせたいので、移動とは分けてある
	void UpdateJump();

	// 1秒あたりに進む距離
	//   「1フレームあたり」にすると、画面の滑らかさでゲームの速さが変わる
	float walkSpeed_ = 5.0f;
	float dashSpeed_ = 10.0f;

	// 進む向きへ体を回すか
	bool faceMoveDirection_ = true;

	// ────────────────────────────────────────────────────────────────
	// ジャンプ
	//   GravityBody が付いていないと、何も起きない
	// ────────────────────────────────────────────────────────────────

	// 跳び出す速さ（1秒あたり）
	float jumpSpeed_ = 8.0f;

	// 崖を離れたあと、まだジャンプを受け付ける時間
	//   これが無いと、端を踏み外した瞬間に効かなくなり、
	//   「押したのに跳ばない」と感じる
	float coyoteTime_ = 0.12f;

	// 着地より前に押したジャンプを、覚えておく時間
	//   着地の直前に押しても、着地した瞬間に跳ぶ
	float jumpBufferTime_ = 0.12f;

	// 跳んだときに知らせる名前
	//   音や演出は、これを聞いて動く
	//   空にすると何も知らせない
	std::string jumpEventName_ = "PlayerJumped";

	// 押した記憶の残り時間。0 以下なら忘れている
	float jumpBufferTimer_ = 0.0f;
};