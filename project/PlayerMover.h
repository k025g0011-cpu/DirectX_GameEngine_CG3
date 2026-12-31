#pragma once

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
	const char* GetTypeName() const override { return "PlayerMover"; }

	float GetWalkSpeed() const { return walkSpeed_; }
	void SetWalkSpeed(float speed) { walkSpeed_ = speed; }

private:
	// 1秒あたりに進む距離
	//   「1フレームあたり」にすると、画面の滑らかさでゲームの速さが変わる
	float walkSpeed_ = 5.0f;
	float dashSpeed_ = 10.0f;

	// 進む向きへ体を回すか
	bool faceMoveDirection_ = true;
};