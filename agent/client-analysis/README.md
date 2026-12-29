# 工程速查 · 仅供分析

将要求包解压到含 `client/` 的目录。已有根目录规则时合并相关段落。原件分开放在 `reference/`，不要放入构建或发布目录。以下命令从项目根目录运行。

## 工程入口

准备 CMake ≥ 3.24、Python ≥ 3.10、Node、C++20 编译器和 emsdk。macOS 可用 `brew install cmake python node wabt`，WABT 仅用于独立复核。优先使用仓库已有 SDK 和构建脚本。源码包的 `client/toolchain-lock.json` 记录了 emcc 6.0.10-git 和工具哈希，不能据此断定原件的编译器或直接当成 emsdk 发布标签。缺少匹配环境时另建开发目录，记录差异，不改原锁。

```bash
# 已激活 SDK 时跳过此行
source "$EMSDK/emsdk_env.sh"
em++ --version
emcmake cmake -S client -B build/web -DCLIENT_RUNTIME=browser -DCLIENT_CONFIGURATION=diagnostic
cmake --build build/web --parallel
# 1A 补上包含 index.html 的发布步骤后
python3 -m http.server 8080 --bind 127.0.0.1 --directory build/web
```

压缩包没有外层构建脚本、HTML 或服务端。先查完整仓库。当前 CMake 默认 standalone，递归收集全部 .cpp，browser 使用 ES 模块和 `--no-entry`。首步改为显式选源，移除手工堆接口，提供单一启动入口。页面创建模块后只触发一次启动。启动时先画首帧，再注册一个循环，每帧依次更新视口、分发输入、绘制、提交、清理按键边沿。避免 SDL 和浏览器重复调度。

| 目标 | 已有线索与缺口 |
|---|---|
| 主页 | `core/frame_lifecycle.cpp`、`ui/viewport`、`ui/home_toolbar`、`ui/navigation`、`input/keyboard` 和 `input/registry`。现有 `home_root` 只处理工具栏布局。补足页面状态和命中后的动作。 |
| 桥接 | 检查 `host/browser_runtime.cpp`、`host/linear_memory.hpp`、`host/{socket,home_session}_runtime.mjs` 以及传递依赖。使用 Emscripten 事件 API 或类型绑定，旧接口只供对照。检查最终链接清单与页面请求。 |
| 会话 | `net/home_session.cpp`、`PacketReader/Writer`。发送尝试后再处理 open 通知。区分无更新和空 token，跨帧保存前复制借用数据。用测试数据比对报文字节，日志脱敏。 |
| 世界 | 核对 `net/world_*_decode` → `world/world_state`、`world/player_frame` → `render/player_byte`、`render/web_render` 的字段和生命周期。逐段验证，不假设已接通。 |

## 可复跑检查

以下只验证所交源码的局部约定和原件索引。首个程序不含浏览器钩子，不验证服务端兼容性。

```bash
mkdir -p build
c++ -std=c++20 -Iclient client-analysis/home_test.cpp client/core/frame_lifecycle.cpp \
  client/net/home_session.cpp client/net/packet_writer.cpp -o build/home_test
./build/home_test
cd client-analysis
W=../reference/client.wasm
node check.cjs "$W"
python3 index.py "$W" fn 4027 0 40
python3 index.py "$W" fn 1925 6988 10
```

预建索引在 `out/index.sqlite`，仅适用于 `out/info.json` 中的 SHA-256。启动看 f3395 → f1925 → f3969，按局部控制流切片。Hello 看 f4027 和 f4018。用 `ref/{imports,exports,dispatch,drawing}.tsv` 定位旧桥接，绘图表仅为线索。编号和地址只写在分析证据中。离线 `probe/` 是独立小实验，不要复制其编译选项或实现到客户端。

## 编译与库证据

- `out/build_info.json` 与 `out/evidence.tsv` 保留构建字符串、libc++ 类型名和 Tiled 资源统计。原件固定 4096 页，约 5 MiB 栈仅为推断。重建工程现用 256 MiB 内存、1 MiB 栈、dlmalloc 和严格浮点，先保留并实测。
- `ref/library_plan.tsv` 列出候选调用。SDL2 对照输入、DPR、音频，zlib 对照地图解压和损坏输入，Skia 对照路径、裁剪与曲线。可试 `--use-port=sdl2`、`--use-port=zlib` 或同工具链构建的 Skia 静态库。具体版本未知，按验证结果锁定。路径断言见 `out/skia_lines.tsv`，不能由此认定全部绘制均由 Skia 完成。
