#include "ModelManager.h"

#include <cassert>

#include "DirectXCommon.h"
#include "TextureManager.h"
#include "AssimpLoader.h"
#include "Logger.h"

// ════════════════════════════════════════════════════════════════════
// 初期化
// ════════════════════════════════════════════════════════════════════
void ModelManager::Initialize(DirectXCommon* dxCommon, TextureManager* textureManager) {
	assert(dxCommon != nullptr);
	assert(textureManager != nullptr);

	dxCommon_ = dxCommon;
	textureManager_ = textureManager;
}

// ════════════════════════════════════════════════════════════════════
// モデルファイルを読み込む（.obj / .gltf / .glb）
// ════════════════════════════════════════════════════════════════════
Model* ModelManager::Load(const std::string& filePath) {

	// ────────────────────────────────────────
	// ① 既に読み込み済みなら、それを返す
	// ────────────────────────────────────────
	for (const ModelEntry& entry : models_) {
		if (entry.name == filePath) {
			return entry.model.get();
		}
	}

	ModelData modelData = AssimpLoader::Load(filePath);

	// ────────────────────────────────────────
	// ③ Model を作って一覧に登録する
	// ────────────────────────────────────────
	ModelEntry entry{};
	entry.name = filePath;
	entry.model = std::make_unique<Model>();
	entry.model->Initialize(dxCommon_, textureManager_, modelData);

	Model* result = entry.model.get();           // 返す値を先に取っておく
	models_.push_back(std::move(entry));         // unique_ptr はコピーできないので move

	Log(dxCommon_->GetLogStream(),
		"Load model: " + filePath
		+ "  vertices=" + std::to_string(modelData.vertices.size())
		+ "  indices=" + std::to_string(modelData.indices.size())
		+ "  meshes=" + std::to_string(modelData.meshes.size())
		+ "  materials=" + std::to_string(modelData.materials.size())
		+ "\n");

	return result;
}

// ════════════════════════════════════════════════════════════════════
// プログラムで作った ModelData を登録する
// ════════════════════════════════════════════════════════════════════
Model* ModelManager::Create(const std::string& name, const ModelData& modelData) {

	// 既に同じ名前で登録済みなら、それを返す
	for (const ModelEntry& entry : models_) {
		if (entry.name == name) {
			return entry.model.get();
		}
	}

	ModelEntry entry{};
	entry.name = name;
	entry.model = std::make_unique<Model>();
	entry.model->Initialize(dxCommon_, textureManager_, modelData);

	Model* result = entry.model.get();
	models_.push_back(std::move(entry));

	Log(dxCommon_->GetLogStream(), "Create model: " + name + "\n");

	return result;
}

// ════════════════════════════════════════════════════════════════════
// キーから探す（読み込みはしない）
//   Load の先頭にある探索と同じだが、見つからなくても読みに行かない
// ════════════════════════════════════════════════════════════════════
Model* ModelManager::Find(const std::string& key) const {

	for (const ModelEntry& entry : models_) {
		if (entry.name == key) {
			return entry.model.get();
		}
	}

	return nullptr;
}

// ════════════════════════════════════════════════════════════════════
// Model からキーを逆引きする
//   数は多くても数十なので、素直に全部見る
// ════════════════════════════════════════════════════════════════════
const std::string& ModelManager::FindKey(const Model* model) const {

	//   見つからなかったときに返すもの
	//     参照を返す約束なので、その場で作った文字列は返せない
	static const std::string kEmpty;

	if (model == nullptr) {
		return kEmpty;
	}

	for (const ModelEntry& entry : models_) {
		if (entry.model.get() == model) {
			return entry.name;
		}
	}

	return kEmpty;
}

// ════════════════════════════════════════════════════════════════════
// 登録済みを探し、無ければ読む
//   MeshRenderer も Spawner も、復元のときはこれを通る
// ════════════════════════════════════════════════════════════════════
Model* ModelManager::FindOrLoad(const std::string& key) {

	if (key.empty()) {
		return nullptr;
	}

	if (Model* found = Find(key)) {
		return found;
	}

	return Load(key);
}