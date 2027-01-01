#pragma once

#include <cstdint>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// 追従カメラ
//   指定した相手を、少し離れた位置から追いかける
//
//   子にするのとの違い
//     子にすると、相手の回転にもぴったり付いてくる（真後ろに固定される）
//     こちらは位置だけ追うので、相手が回ってもカメラの向きは暴れない
//
//   相手は ID で覚える
//     ポインタで持つと、相手が破棄されたときに解放済みの場所を指す
// ════════════════════════════════════════════════════════════════════
class CameraFollow : public Component {
public:
	void LateUpdate() override;
	void DrawInspector() override;
	const char* GetTypeName() const override { return "CameraFollow"; }

	uint32_t GetTargetId() const { return targetId_; }
	void SetTargetId(uint32_t targetId) { targetId_ = targetId; }

private:
	// 追いかける相手。0 なら追わない
	uint32_t targetId_ = 0;

	// 相手から見たカメラの位置（ワールドの軸で）
	Vector3 offset_{ 0.0f, 4.0f, -8.0f };

	// 追いつく速さ。大きいほどきびきび、小さいほどゆったり
	//   0 なら瞬間移動（補間しない）
	float smoothness_ = 6.0f;

	// 相手のほうを向くか
	bool lookAtTarget_ = true;
};