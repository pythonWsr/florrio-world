# 一键运行的 Android APK（arm64-v8a）

这个目录文档说明如何在没有 Termux 的手机上直接运行 florrio-world：

- C++ 权威服务端 `world_host` 由 Android NDK 交叉编译；
- Node.js 与 Termux 的共享库从 Termux aarch64 仓库提取；
- 首次启动时把游戏静态资源解压到应用私有目录；
- 由内置的 WebView 打开 `http://localhost:8490/`；
- 不需要用户安装 Termux、Node 或手动编译。

> 目前只支持 `arm64-v8a`，产物是 **Debug APK**（没有面向应用商店发布）。

## 产物

GitHub Actions 工作流 `.github/workflows/build-termux-apk.yml` 一次构建两个 APK：

| APK | 说明 |
| --- | --- |
| `florrio-world-plain-debug.apk` | 原样模式：服务器进程和 WebView 在同一个应用进程里，退到后台后仍可能被系统回收。 |
| `florrio-world-keepalive-debug.apk` | 保活模式（"代理壳"）：本地服务器运行在独立的 `:keepalive` 进程 + 前台服务里，带持久通知，Android 不容易把整个游戏服务器杀掉。 |

两个 APK：

- 包名相同：`cn.acombcom.florr`；
- 使用同一个签名密钥，因此可以互相覆盖升级并保留 `data/local/` 存档；
- 因为包名相同，不能同时安装（一次只能装一个）。

工作流会在上传前检查包名、`libnode.so` / `libworld_host.so` 是否存在，以及两个 APK 的签名证书是否一致。

Artifact 名称：

- `florrio-world-debug-apk`：原样模式；
- `florrio-world-keepalive-debug-apk`：保活模式；
- `florrio-world-apk-checksums`：SHA256 校验文件。

## 工作流触发

```text
Actions → Build Termux APK → Run workflow
```

也可以直接 push 到 `feat/termux-apk` 或 `feat/termux-build-script` 触发。
可选参数 `node_package`：优先使用 `nodejs-lts`（要求 Node.js >= 22），不存在时脚本自动回退到 `nodejs`。

工作流会：

1. 安装 JDK 17、Android SDK（`platforms;android-34`、`build-tools;34.0.0`、`platform-tools`）和 NDK 30.0.16248370；
2. 运行 `python3 tools/android-apk/prepare-runtime.py`；
3. 用 Gradle 8.7 + AGP 8.5.2 构建 `assembleDebug`；
4. 上传两个 APK 及校验值。

GitHub fork 第一次运行前，需要确认该 fork 的 Actions 已启用（`Settings → Actions → General`）。

> NDK 版本说明：任务书最初建议 NDK r27（27.0.12077973），但 r27 的 libc++ 还没有实现
> 浮点版本的 `std::from_chars`，而 `server/world/garden_map.cpp` 用到了它，编译会失败。
> 本 workflow 改用 NDK r30（30.0.16248370）——Termux 上已经验证过的 world_host 也是用 r30 构建的。

## 运行时结构

`tools/android-apk/prepare-runtime.py` 默认把临时文件放在 `build-apk/`：

```text
build-apk/
  downloads/                 # Termux Packages 索引、deb、Boost 归档缓存
  termux-root/data/data/com.termux/files/usr/   # Termux prefix
  cmake-android/Release/world_host
android-apk/app/src/main/
  assets/runtime/            # 每次构建临时生成，不提交
  jniLibs/arm64-v8a/         # 每次构建临时生成，不提交
```

APK 里的运行时布局：

```text
assets/runtime/
  tools/client/ serve.mjs 等
  tools/protocol/
  tests/browser/network-fixture.mjs
  web/ reference/ protocol/ data/（不含 data/local）
  package.json package-lock.json
  etc/tls/cert.pem
  runtime-version.txt
```

`serve.mjs` 会 import `tests/browser/network-fixture.mjs`，所以虽然不复制整个 `tests/`，但这一个文件是必需的。
同理，`tools/client/protocol.mjs` 需要 `tools/protocol/`。

`reference/` 只复制 `reference/client-manifest.json` 里列出的 289 个文件以及 manifest 本身。
`serve.mjs` 启动时的 `Verified 289 files` 校验和实际静态资源都以 manifest 为准，所以不需要把 `reference/`
下其他历史构建与维基资料（约 100 MB）放进 APK。

首次启动时 MainActivity / ServerManager 会：

1. 读取 assets 里的 `runtime-version.txt`，如果与私有目录中的版本不同（或者关键文件缺失），
   递归复制 assets 到 `filesDir/florrio-world/`；
2. 跳过 `assets/runtime/data/local`，因此升级 APK 不会覆盖 `data/local/guests.sqlite`；
3. 创建 `data/local/`、`build/world/native/`、`filesDir/tmp/`；
4. 把 Android 安装时解压出来的 `nativeLibraryDir/libworld_host.so` 符号链接到
   `filesDir/florrio-world/build/world/native/world_host`（失败则退回复制并 chmod）；
5. 从 `nativeLibraryDir/libnode.so` 启动 Node：
   `tools/client/serve.mjs --host 127.0.0.1 --port 8490`；
6. 轮询 `127.0.0.1:8490`，就绪后 WebView 打开 `http://localhost:8490/`。

`runtime-version.txt` 指纹控制是否重新解压资源，所以仓库提交更新后不需要修改 Gradle 的版本号
也能拿到新资源。

## 保活模式（"代理壳"）

保活 APK 的服务器运行在由 `KeepAliveService` 管理的独立进程 `:keepalive` 中：

- `android:process=":keepalive"`；
- `foregroundServiceType="specialUse"`（Android 14+ 需要 `FOREGROUND_SERVICE_SPECIAL_USE` 权限）；
- 持久通知显示"本地游戏服务器正在后台运行"，带"停止"按钮；
- `START_STICKY`、`stopWithTask="false"`，Activity 进程被回收不会带走服务器进程；
- 持有 partial WakeLock，防止 CPU 在锁屏后立即休眠（会增加耗电）；
- Node 进程由该服务进程拉起，并带看门狗：Node 退出时按 2 秒间隔重试，最多 5 次；
- 如果某些 ROM 拒绝启动前台服务，Activity 会退回到本进程直接启动服务器。

设置 → 应用 → Florrio World → 电池 / 后台限制，设为"无限制"会明显提高国产 ROM 下的存活率。
本原型不做开机自启、也不做 JobScheduler/双进程互相拉起。

## 签名

工作流读取以下仓库 Secrets：

| Secret | 内容 |
| --- | --- |
| `FLORRIO_KEYSTORE_BASE64` | 签名 keystore 的 Base64 |
| `FLORRIO_KEYSTORE_PASSWORD` | keystore 密码 |
| `FLORRIO_KEY_ALIAS` | 密钥别名（当前为 `florrio`） |
| `FLORRIO_KEY_PASSWORD` | 密钥密码（PKCS12 下与 keystore 密码相同） |

没有配置这些 Secrets 时，Gradle 会回退到 runner 的调试密钥；同一次构建里的两个 APK 仍然同签名，
但不同构建之间可能不同，因此正式使用时务必配置 Secrets。

本地备份位置（不进 Git）：`~/florrio-signing/florrio-release.jks` 与 `store-password.txt`。

## 本地验证

在已经能构建 `world_host` 的 Termux 环境中，可以只测试资源与 jniLibs 打包：

```sh
python3 tools/android-apk/prepare-runtime.py --skip-native-build \
  --world-host build/world/native/world_host
```

完整构建需要 Linux 主机 + Android SDK/NDK，因此推荐直接使用 Actions。
构建完成后可本地检查：

```sh
apksigner verify --print-certs dist/florrio-world-plain-debug.apk
aapt dump badging dist/florrio-world-plain-debug.apk | grep -E 'package:|native-code'
```

安装后：

```sh
adb install -r dist/florrio-world-plain-debug.apk
adb logcat -s FlorrioWorld
```

正常情况下可以看到：

```text
[serve] Verified 289 files; build 52618caec8c835bda88ce34c17aa6214ef3f7f84
[serve] World listening on 127.0.0.1:8490
[serve] Local C++ backend; runtime JS ...
```

## 已知边界

- 只支持 `arm64-v8a`；不支持 32 位设备、x86 模拟器。
- 这是原型：没有图标以外的启动页、没有设置界面，也不修改上游的核心逻辑。
- 首次启动需要解压约 37 MB 资源和 Termux 运行时；旧设备可能耗时几十秒。
- Bundle 的 Termux 二进制期望 Android 7+（minSdk 24）。版本化 SONAME 会被重命名（例如
  `libcrypto.so.4` → `libcrypto4.so`），并通过 `patchelf` 改写所有 `DT_NEEDED` 与 `$ORIGIN` rpath。
- NDK 的 sysroot 里有 `libc++_shared.so`，但 Android 系统里没有它；脚本会从 Termux 的 `libc++`
  包把它打进 jniLibs（否则 Node/ICU 启动会报 `library "libc++_shared.so" not found`）。
- Node 的 OpenSSL 默认配置路径编译成了 Termux 的 `/data/data/com.termux/files/usr/etc/tls/openssl.cnf`。
  APK 会携带一份并设置 `OPENSSL_CONF`，否则应用无权读取 Termux 的目录，Node 会直接
  `OpenSSL configuration error` 并以 13 退出。
- `world_host` 用 Termux 的 `openssl3` 头文件和库构建（OpenSSL 3.6.x）；Node.js 自身需要 OpenSSL 4 的库，
  两套库会在 APK 里并存为不同文件名。
- WebView 的 Passkey / WebAuthn 支持取决于系统 WebView；如果原客户端某功能依赖 Passkey，手机上可能不完整。
