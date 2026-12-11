#pragma once
#include "../imgui/imgui.h"

namespace engine_ui {
// OSごとの取得結果を同じ意味へ変換してUIへ渡す
// Win32_NewFrameの後 ImGui::NewFrameの前に呼び 画面切替えや非アクティブ時は全ボタンを離す
struct menu_pad {
    bool connected=false,accept=false,cancel=false;
    bool up=false,down=false,left=false,right=false,slow=false,fast=false;
    float x=0,y=0;
};
inline void apply_menu_gamepads(const menu_pad* pads,unsigned count,bool enabled,bool focused,bool blocked) {
    auto& io=ImGui::GetIO();
    const auto flags=ImGuiConfigFlags_NavEnableKeyboard|ImGuiConfigFlags_NavEnableGamepad;
    if(enabled)io.ConfigFlags|=flags;else io.ConfigFlags&=~flags;
    bool connected=false,accept=false,cancel=false,up=false,down=false,left=false,right=false,slow=false,fast=false;
    if(enabled && focused) {
        for(unsigned i=0;i<count;++i){const auto& p=pads[i];if(!p.connected)continue;connected=true;if(blocked)continue;
            accept|=p.accept;cancel|=p.cancel;up|=p.up||p.y>.5f;down|=p.down||p.y<-.5f;
            left|=p.left||p.x<-.5f;right|=p.right||p.x>.5f;slow|=p.slow;fast|=p.fast;
        }
        // Enterによる既存の決定操作を維持し 文字入力中は入力欄へ任せる
        if(!blocked && !io.WantTextInput && !io.KeyAlt && ImGui::IsKeyDown(ImGuiKey_Enter)){accept=true;connected=true;}
    }
    if(connected)io.BackendFlags|=ImGuiBackendFlags_HasGamepad;else io.BackendFlags&=~ImGuiBackendFlags_HasGamepad;
    // 新しいWin32 Backendと同じイベントAPIを使い 旧NavInputsとの混在を避ける
    io.AddKeyEvent(ImGuiKey_GamepadFaceDown,accept);io.AddKeyEvent(ImGuiKey_GamepadFaceRight,cancel);
    io.AddKeyEvent(ImGuiKey_GamepadDpadUp,up);io.AddKeyEvent(ImGuiKey_GamepadDpadDown,down);
    io.AddKeyEvent(ImGuiKey_GamepadDpadLeft,left);io.AddKeyEvent(ImGuiKey_GamepadDpadRight,right);
    io.AddKeyEvent(ImGuiKey_GamepadL1,slow);io.AddKeyEvent(ImGuiKey_GamepadR1,fast);
}
}
