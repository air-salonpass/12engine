#include "ScriptRegistry.h"
#include "../Components/CanvasWidgetComponent.h"
#include "../Scene/SceneRegistry.h"
#include <cmath>
using registry=scene_script_registry<scene_registry,scene_entity>;
namespace {
// Scriptの.cppをビルド対象へ登録すれば Inspectorの一覧と保存名へ同時に参加する
const bool rotate_registered=registry::add("engine.rotate",{u8"回転",{{"毎秒の角度",45.0f}},
    [](scene_registry& scene,scene_entity id,nlohmann::json& fields,float dt) {
        if(auto* tr=scene.transform(id)) tr->rotation[1]+=fields.value(u8"毎秒の角度",45.0f)*dt;
    }, u8"移動と回転", u8"選んだ物体をY軸まわりに回します 毎秒の角度で速さを設定します"});
const bool bob_registered=registry::add("engine.bob",{u8"上下移動",{{"中心の高さ",1.0f},{"振幅",0.25f},{"周期（秒）",2.0f},{"経過秒",0.0f}},
    [](scene_registry& scene,scene_entity id,nlohmann::json& f,float dt) {
        const float t=f.value(u8"経過秒",0.0f)+dt; f[u8"経過秒"]=t;
        if(auto* tr=scene.transform(id)) tr->position[1]=f.value(u8"中心の高さ",1.0f)+f.value(u8"振幅",.25f)*std::sin(t*6.2831853f/(std::max)(f.value(u8"周期（秒）",2.0f),.02f));
    }, u8"移動と回転", u8"中心の高さを基準に物体を上下させます 振幅で移動量を 周期で往復の速さを調整します"});
// ゲーム画面から届いたクリックを使う最小例
const bool ui_counter_registered = registry::add("engine.ui_counter", {u8"UIクリック回数",
    {{u8"回数", 0}}, [](scene_registry& scene, scene_entity id, nlohmann::json& fields, float) {
        auto* ui = scene.get<canvas_widget_component>(id);
        if (!ui || !ui->pressed) return;
        ui->pressed = false;
        const int count = fields.value(u8"回数", 0) + 1;
        fields[u8"回数"] = count;
        ui->text = std::to_string(count);
    }, u8"2D UI", u8"Game Viewでクリックした回数を表示します 先に2D UIを付けてください"});
}
