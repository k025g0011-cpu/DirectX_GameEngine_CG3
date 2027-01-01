#pragma once

// 参照で受け取るだけなので前方宣言で足りる
class ComponentRegistry;

/// <summary>このゲームだけのコンポーネントを、まとめて登録する</summary>
///   Framework の派生クラスが OnRegisterComponents から呼ぶ
///   コンポーネントを増やしたら、この関数に1行足す
///     エンジンが持つものは BuiltinComponents.cpp のほう
void RegisterGameComponents(ComponentRegistry& registry);