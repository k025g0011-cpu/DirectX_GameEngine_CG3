#include "Component.h"

#include "GameObject.h"   // ここで初めて GameObject の実体が必要になる

// ════════════════════════════════════════════════════════════════════
// エンジンの道具を owner 経由で借りる
//   GameObject の中身を見るので、ヘッダではなくここに置く
// ════════════════════════════════════════════════════════════════════
const EngineContext& Component::GetContext() const {
	return owner_->GetContext();
}

// ════════════════════════════════════════════════════════════════════
// 実行状態を伝える
//   変わっていないときは何もしない
//     毎フレーム呼ばれるので、ここで弾かないと OnEnable が毎回走ってしまう
// ════════════════════════════════════════════════════════════════════
void Component::ApplyRunningState(bool shouldRun) {

	if (shouldRun == isRunning_) {
		return;
	}

	isRunning_ = shouldRun;

	if (isRunning_) {
		OnEnable();
	} else {
		OnDisable();
	}
}