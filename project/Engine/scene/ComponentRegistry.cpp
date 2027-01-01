#include "ComponentRegistry.h"

// ════════════════════════════════════════════════════════════════════
// 名前から1個作って付ける
//   登録数はせいぜい数十個なので、線形探索で十分
// ════════════════════════════════════════════════════════════════════
Component* ComponentRegistry::Create(const std::string& typeName, GameObject& owner) const {

	for (const Entry& entry : entries_) {
		if (entry.typeName == typeName) {
			return entry.create(owner);
		}
	}

	//   見つからないのは、登録し忘れか名前の打ち間違い
	//     ここで落とさず nullptr を返し、呼ぶ側に判断させる
	//     （シーンの読み込みでは「知らないコンポーネントは飛ばす」が妥当）
	return nullptr;
}

// ════════════════════════════════════════════════════════════════════
// 型名から分類を引く
// ════════════════════════════════════════════════════════════════════
const std::string& ComponentRegistry::FindCategory(const std::string& typeName) const {

	//   見つからなかったときに返すもの
	static const std::string kEmpty;

	for (const Entry& entry : entries_) {
		if (entry.typeName == typeName) {
			return entry.category;
		}
	}

	return kEmpty;
}