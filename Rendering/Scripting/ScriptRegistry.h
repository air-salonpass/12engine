#pragma once
#include <functional>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>
#include "../tinygltf-release/json.hpp"

// 保存するのは安定した型名と値。C++関数・GPUポインターは保存しない。
// 未登録の型も値を消さず保持し、後で該当.cppを戻せば再び実行できる。
struct script_instance { std::string type; bool enabled=true; nlohmann::json fields=nlohmann::json::object(); };
struct script_component { std::vector<script_instance> entries; };

// 各Scriptの.cppから登録し、アプリ側は一覧だけを使う。関数内staticで初期化順競合を避ける。
template<class Scene,class Entity>
class scene_script_registry
{
public:
    struct type_info {
        std::string label;
        nlohmann::json defaults;
        std::function<void(Scene&,Entity,nlohmann::json&,float)> update;
        // Inspectorの検索とヘルプに使う情報 既存の型登録や保存形式はそのまま使える
        std::string category;
        std::string description;
    };
    static std::map<std::string,type_info>& types() { static std::map<std::string,type_info> value; return value; }
    static bool add(std::string key,type_info info) {
        if (!types().emplace(std::move(key),std::move(info)).second) throw std::logic_error("duplicate script type");
        return true;
    }
    static void update(Scene& scene,Entity entity,script_component& component,float dt) {
        // 削除・追加は次フレームへ要求する設計にする。走査中にentriesを変更しない。
        for(auto& entry:component.entries) if(entry.enabled) {
            auto found=types().find(entry.type);
            if(found!=types().end()) found->second.update(scene,entity,entry.fields,dt);
        }
    }
};
// 世界全体を扱うゲーム進行の登録口。登録順に依存せず安定したキーで呼ぶ。
template<class App> class application_script_registry
{
public:
    using callback=std::function<void(App&,float)>;
    static std::map<std::string,callback>& types() { static std::map<std::string,callback> value; return value; }
    static bool add(std::string key,callback update) {
        if(!types().emplace(std::move(key),std::move(update)).second) throw std::logic_error("duplicate application script");
        return true;
    }
    static void run(const std::string& key,App& app,float delta) { types().at(key)(app,delta); }
};
inline nlohmann::json save_scripts(const script_component& c) {
    auto j=nlohmann::json::array();
    for(const auto& s:c.entries) j.push_back({{"type",s.type},{"enabled",s.enabled},{"fields",s.fields}});
    return j;
}
inline script_component load_scripts(const nlohmann::json& j) {
    script_component c;
    if(j.is_array()) for(const auto& s:j) c.entries.push_back({s.value("type",""),s.value("enabled",true),s.value("fields",nlohmann::json::object())});
    return c;
}
