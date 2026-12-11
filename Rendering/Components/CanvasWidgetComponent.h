#pragma once

#include <string>

// 画面左上を原点とする0から1の座標で保持し パネルの大きさが変わっても配置を保つ
struct canvas_widget_component
{
    float position[2]{ .05f, .05f };
    float size[2]{ .24f, .10f };
    float color[4]{ .08f, .23f, .4f, .9f };
    std::string text = "Button";
    bool visible = true;
    bool hit_test = true;
    bool pressed = false; // ゲーム画面で押した直後の更新から参照する 一時値なので保存しない
};

// 表示順だけを変え Physicsや戦闘処理のEntity走査順には影響させない
struct hierarchy_order_component
{
    int index = 0;
};
