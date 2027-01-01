#include "GameComponents.h"

#include "ComponentRegistry.h"

// 登録するコンポーネント
#include "Coin.h"

// ════════════════════════════════════════════════════════════════════
// このゲームだけのコンポーネントの登録
//   BuiltinComponents.cpp と同じ形にしてある
//   違うのは「エンジンが読むか、ゲームが読むか」だけ
//
//   第2引数の文字列は GetTypeName() と同じにすること
// ════════════════════════════════════════════════════════════════════
void RegisterGameComponents(ComponentRegistry& registry) {

	registry.Register<Coin>("Coin", ComponentCategory::kScript);
}