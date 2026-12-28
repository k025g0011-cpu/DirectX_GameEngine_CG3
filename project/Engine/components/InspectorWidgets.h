#pragma once

#include <string>

// 前方宣言
class Model;
struct EngineContext;

// ════════════════════════════════════════════════════════════════════
// インスペクタで使い回す部品
//   複数のコンポーネントが同じ見た目・同じ操作を出すためのもの
//   ImGui を使わないビルドでは、どれも何もしない
// ════════════════════════════════════════════════════════════════════

/// <summary>モデルを割り当てる枠を描く</summary>
///   アセットパネルからモデルを落とすと、その場で読み込んで差し替える
///   押しても何も起きない。見た目だけのボタンをドロップ先にしている
///
///   値を参照で受け取って直接書き換えるのは、ImGui 自身と同じ作法
///     （ImGui::DragFloat(&value) と同じ形）
/// <param name="context">ModelManager を借りるため</param>
/// <param name="model">差し替える先。落とされたときだけ書き換わる</param>
/// <param name="modelPath">表示用のパス。こちらも一緒に書き換わる</param>
void DrawModelSlot(const EngineContext& context, Model*& model, std::string& modelPath);