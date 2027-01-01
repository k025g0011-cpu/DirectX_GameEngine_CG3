#pragma once

#include <cstdint>
#include <d3d12.h>
#include <wrl.h>
#include <vector>

#include "Component.h"
#include "MathUtility.h"
#include "Object3dStructs.h"   // TransformationMatrix
#include "AssetDatabase.h"   // AssetPayload::kModel  
#include "ModelManager.h"    // モデルの読み込み       

// 前方宣言（ポインタとしてしか使わない）
class Model;

// ════════════════════════════════════════════════════════════════════
// モデルを描画するコンポーネント
//   ・Model（頂点とマテリアル）は ModelManager が所有。ここは借りるだけ
//   ・個体ごとの行列用に、自分専用の定数バッファを1つ持つ
//   ・位置や回転は GameObject の Transform から毎フレーム取る
// ════════════════════════════════════════════════════════════════════
class MeshRenderer : public Component {
public:
	/// <summary>描画するモデルを指定して作る</summary>
	/// <param name="model">ModelManager から借りた Model。後から SetModel でも可</param>
	explicit MeshRenderer(Model* model = nullptr) : model_(model) {}

	// ───── Component の実装 ─────
	void Initialize() override;
	void Draw(const CameraData& camera) override;
	void DrawInspector() override;
	void Serialize(Json& out) const override;
	void Deserialize(const Json& in) override;
	const char* GetTypeName() const override { return "MeshRenderer"; }

	// ───── 自分固有の機能 ─────
	Model* GetModel() const { return model_; }
	/// <summary>モデルを差し替える。キーも一緒に覚える</summary>
	///   ヘッダに書けないのは、ModelManager に訊きに行くため
	void SetModel(Model* model);

	/// <summary>キーからモデルを差し替える</summary>
	///   先に登録済みを探し、無ければファイルとして読む
	///   "Box" のような手続きで作った名前も、パスも、同じ窓口で渡せる
	void SetModelByKey(const std::string& key);

	/// <summary>パスからモデルを読み込んで差し替える（ドロップ用）</summary> 
	void SetModelFromPath(const std::string& modelPath);

	/// <summary>描く Mesh を絞る（空にすると全部描く）</summary>
	///   モデルの階層を GameObject に展開したとき、
	///   各 GameObject が自分の担当ぶんだけを描くために使う
	void SetMeshIndices(std::vector<uint32_t> meshIndices) {
		meshIndices_ = std::move(meshIndices);
	}

	const std::vector<uint32_t>& GetMeshIndices() const { return meshIndices_; }

private:
	// ModelManager が所有している。delete しない
	Model* model_ = nullptr;

	// いまのモデルが ModelManager に登録されているキー
	//   ファイルのパス（"resources/suzanne.obj"）か、
	//   手続きで作ったときに付けた名前（"Box"）のどちらかが入る
	//   保存できるのはこちらで、Model* のほうは保存できない
	std::string modelKey_;

	// 描く Mesh を絞る（空なら全部）
	//   span ではなく vector で持つ。span は借りるだけなので、
	//   元の配列が消えると壊れる。ここは所有する側
	std::vector<uint32_t> meshIndices_;

	// 個体ごとの行列（WVP と World の128バイト）
	//   同じ Model を複数の GameObject が使っても、ここが別なので干渉しない
	Microsoft::WRL::ComPtr<ID3D12Resource> transformationMatrixResource_;
	TransformationMatrix* transformationMatrixData_ = nullptr;
};