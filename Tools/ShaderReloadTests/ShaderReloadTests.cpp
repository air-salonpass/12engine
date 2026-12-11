// 実GPU上でPSOを作り、正常→構文エラー→正常の差し替えを確認する。
#include "../../Rendering/DirectX12/GltfRenderer.h"
#include <fstream>
#include <iostream>
#include <iterator>
int main() {
 auto device=std::make_shared<directx12_device>();
 if (!device->initialize(true)) return 1;
 gltf_renderer12 renderer;
 if (!renderer.initialize(device)) return 2;
 std::ifstream file("Shaders/HotReload/Model.hlsl", std::ios::binary);
 const std::string source((std::istreambuf_iterator<char>(file)), std::istreambuf_iterator<char>());
 if(source.empty()) return 3;
 std::string errors;
 device->wait_idle();
 if(!renderer.reload_shader(source, errors)) { std::cerr<<errors; return 4; }
 errors.clear();
 if(renderer.reload_shader(source+"\ninvalid shader syntax;", errors) || errors.empty()) return 5;
 // 無効なPSOを採用した場合のGPUエラーを検出できるよう、復旧後も生成を繰り返す。
 for(int i=0;i<3;++i) {
  errors.clear();
  if(!renderer.reload_shader(source, errors)) return 6;
  renderer.begin_frame(0);
 }
 device->wait_idle();
 std::cout<<"PASS: valid reload / rejected syntax error with diagnostics / recovery\n";
 return 0;
}
