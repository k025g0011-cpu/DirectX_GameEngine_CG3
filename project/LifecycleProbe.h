#pragma once

#include <cstdint>

#include "Component.h"

// ════════════════════════════════════════════════════════════════════
// ライフサイクルの確認用コンポーネント
//   OnEnable / OnDisable / OnDestroy が思ったタイミングで呼ばれるかを見る
//   ・呼ばれた回数をインスペクタに出す
//   ・OnDestroy では、ヒエラルキーに3秒だけ残る印を作る
//       「消える直前でも新しいオブジェクトを作れる」ことの確認を兼ねる
//
//   確認用の道具なので、済んだら外してよい
// ════════════════════════════════════════════════════════════════════
class LifecycleProbe : public Component {
public:
	// ───── Component の実装 ─────
	void OnEnable() override;
	void OnDisable() override;
	void OnDestroy() override;
	void DrawInspector() override;
	const char* GetTypeName() const override { return "LifecycleProbe"; }

private:
	uint32_t enableCount_ = 0;
	uint32_t disableCount_ = 0;
};