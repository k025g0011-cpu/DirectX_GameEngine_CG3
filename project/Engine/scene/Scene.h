#pragma once

#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <vector>

#include "Camera.h"
#include "CameraData.h"
#include "EngineContext.h"
#include "GameObject.h"

// 前方宣言
//   Editor は「パネルを描くとき渡される」だけなので、中身を知る必要が無い
//   ここで #include "Editor.h" すると Editor.h ←→ Scene.h の相互参照になる
class Editor;
class Model;

// ════════════════════════════════════════════════════════════════════
// シーンの基底
//   「オブジェクトを持ち、更新し、描く」という、どのシーンにも共通の骨を持つ
//   何を置くか・どう描くかは派生クラスが書く
//
//   ── 呼ばれる順番 ──
//     Initialize(context)
//       camera_.Initialize()
//       OnInitialize()              派生：何を置くか
//
//     Update()                      毎フレーム
//       camera_.Update()
//       OnUpdate()                  派生：ゲームのロジック
//       全オブジェクトの Update()    コンポーネントが動く
//       OnLateUpdate()              派生：動いた結果を読む処理
//
//     Draw(camera)                  派生：描き方
//     DrawPanels(editor)            派生：シーン固有の ImGui パネル
//
//   ── Editor との向き ──
//     Scene は Editor を持たない。Editor が Scene を見る
//     パネルを描くときだけ、Framework が Editor を渡してくる
// ════════════════════════════════════════════════════════════════════
class Scene {
public:
	// unique_ptr<Scene> で持つので仮想デストラクタは必須
	virtual ~Scene() = default;

	// コピー禁止（オブジェクトの所有権を複製できない）
	Scene(const Scene&) = delete;
	Scene& operator=(const Scene&) = delete;

	/// <summary>初期化。共通部分を済ませてから OnInitialize() を呼ぶ</summary>
	void Initialize(const EngineContext& context);

	/// <summary>毎フレームの更新。描画コマンドは積まない</summary>
	void Update();

	/// <summary>シーンの中身を描く。描画先とカメラは呼び出し側が決める</summary>
	///   共通処理がまだ無いので、素の virtual にしている
	virtual void Draw(const CameraData& camera) = 0;

	/// <summary>シーン固有の ImGui パネル。枠は Editor から借りる</summary>
	///   既定は何もしない。パネルを持たないシーンは書かなくてよい
	virtual void DrawPanels(Editor&) {}

	/// <summary>全オブジェクトのデバッグ線を PrimitiveDrawer に予約する</summary>
	///   出すかどうかの判定は Editor が持っているので、ここでは行わない
	void DrawGizmos();

	// ────────────────────────────────────────────────────────────────
	// Editor が訊く窓口
	// ────────────────────────────────────────────────────────────────

	/// <summary>シーンに置かれたオブジェクト一覧（読み取り専用）</summary>
	std::span<const std::unique_ptr<GameObject>> GetGameObjects() const {
		return gameObjects_;
	}

	/// <summary>ゲームビューで使うカメラ</summary>
	Camera& GetMainCamera() { return camera_; }

protected:
	// 直接 new させない。派生クラスからだけ構築できる
	Scene() = default;

	// ────────────────────────────────────────────────────────────────
	// 派生が埋めるもの
	// ────────────────────────────────────────────────────────────────

	/// <summary>何を読み込んで何を置くか</summary>
	virtual void OnInitialize() = 0;

	/// <summary>ゲームのロジック。オブジェクトの更新より前に走る</summary>
	virtual void OnUpdate() {}

	/// <summary>オブジェクトが動き終わったあとに走る処理</summary>
	///   ライトを集めるなど、最終位置が必要なものはここに書く
	virtual void OnLateUpdate() {}

	// ────────────────────────────────────────────────────────────────
	// 派生が使える機能
	// ────────────────────────────────────────────────────────────────

	/// <summary>GameObject を作ってシーンに登録し、そのポインタを返す</summary>
	GameObject* CreateGameObject(const std::string& name);

	/// <summary>モデルの階層を GameObject ツリーに展開し、根を返す</summary>
	GameObject* CreateObjectFromModel(const std::string& name, Model* model);

	/// <summary>全オブジェクトの Draw を呼ぶ</summary>
	///   パイプラインの設定は派生が済ませてから呼ぶ
	void DrawObjects(const CameraData& camera);

	// ────────────────────────────────────────────────────────────────
	// 派生からも触る持ち物
	// ────────────────────────────────────────────────────────────────
	EngineContext context_{};
	Camera        camera_;

	std::vector<std::unique_ptr<GameObject>> gameObjects_;

private:
	/// <summary>ノード1つを GameObject にして、子を再帰で作る</summary>
	GameObject* BuildNodeObject(Model* model, uint32_t nodeIndex, GameObject* parent);
};