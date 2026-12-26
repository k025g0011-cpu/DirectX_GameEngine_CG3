#pragma once

// 参照で受け取るだけなので前方宣言で足りる
class ComponentRegistry;

/// <summary>エンジンが用意しているコンポーネントを、まとめて登録する</summary>
///   Framework::Initialize から1回だけ呼ばれる
///   コンポーネントを増やしたら、この関数に1行足す
///     ゲーム固有のものは、ゲーム側が自分で登録する
void RegisterBuiltinComponents(ComponentRegistry& registry);