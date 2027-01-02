# 一键运行的 Android APK（arm64-v8a）

这份文档说明如何在没有 Termux 的手机上直接运行 florrio-world。APK 同时提供基于
`main` 和 `online` 两个上游分支的两套构建：

- C++ 权威服务端 `world_host` 由 Android NDK 交叉编译；
- Node.js 与 Termux 的共享库从 Termux aarch64 仓库提取；
- 首次启动时把游戏静态资源解压到应用私有目录；
- 由内置的 WebView 打开 `http://localhost:8490/`；
- 不需要用户安装 Termux、Node 或手动编译。

> 目前只支持 `arm64-v8a`，产物是 **Debug APK**（没有面向应用商店发布）。

## 产物

GitHub Actions 工作流 `.github/workflows/build-termux-apk.yml` 一次构建两套、每套三个 APK：

| 模式 | 说明 |
| --- | --- |
| plain | 原样模式：服务器进程和 WebView 在同一个应用进程里，退到后台后仍可能被系统回收。 |
| keepalive | 保活模式：本地服务器运行在独立的 `:keepalive` 进程 + 前台服务里，带持久通知，Android 不容易把整个游戏服务器杀掉。 |
| shell | 代理壳（VPN）：不内嵌 WebView；首次启动请求 VPN 权限，用 `VpnService` + 前台服务运行本地服务器，供系统浏览器游玩。 |

实际文件名是 `florrio-world-<mode>-<main|online>-debug.apk`，例如
`florrio-world-keepalive-online-debug.apk`。两套通道：

- `-main-`：基于 `main` 分支，包名 `cn.acombcom.florr`；
- `-online-`：基于 `online` 分支（包含更完整的服务端/管理端适配），包名 `cn.acombcom.online`；
- 同一通道的 plain / keepalive / shell 包名相同，安装其中一个会覆盖另一个并保留 `data/local/`
  存档、账号和设置，不能同时安装；
- main 和 online 包名不同，可以同时安装，各自使用独立的数据目录；
- 所有 APK 使用同一个签名密钥，便于统一发布；
- shell 是"代理壳（VPN）"构建，不是可与游戏 APK 同时安装的 companion：它替换同通道的游戏
  APK，但共享同一份存档、账号和设置；它不内嵌 WebView，只提供本地服务器和浏览器入口；
- shell 的 VPN 只用于让 Android 把进程视为活动 VPN、提高后台存活率；VPN 路由只包含一个不用的测试地址，不接管日常网络流量。

工作流会在上传前检查包名、版本号、`libnode.so` / `libworld_host.so` 是否存在、代理壳 APK 的
`android.net.VpnService` / `BIND_VPN_SERVICE` 声明，以及六个 APK 的签名证书是否一致。

版本号规则：`versionName` 的最后一段是构建时的 `YYYYMMDDHH`（Asia/Shanghai），前部保持
`0.1.`，即 `0.1.YYYYMMDDHH`；`versionCode` 使用同一个 `YYYYMMDDHH` 数值。

Actions 中每次成功构建会上传一个名为 `florrio-world-apk-<YYYYMMDDHH>` 的 artifact，内含
六个 APK 和 `SHA256SUMS.txt`。手动触发构建时还会创建/更新 GitHub Release：
tag 为 `v0.1.<YYYYMMDDHH>`，包含同样的六个 APK 和校验文件。定时自动构建不创建 Release。

## 工作流触发

```text
Actions → Build Termux APK → Run workflow
```

可选参数 `node_package`：优先使用 `nodejs-lts`（要求 Node.js >= 22），不存在时脚本自动回退到 `nodejs`。
可选参数 `sync`：手动构建时是否先从上游 `main` / `online` 合并新提交（默认关闭）。
手动运行总会构建 main 和 online 两套，并创建/更新 Release `v0.1.<YYYYMMDDHH>`。

定时任务每 4 小时运行一次（`0 */4 * * *`），只在上游有新提交时才重新构建，产物只上传到
Actions artifact，不创建 Release。定时 workflow 必须存在于 fork 的默认分支 `main` 上才会生效。

定时和手动任务共用同一个并发组；新任务开始时如果旧任务还没结束，旧任务会被取消
（`cancel-in-progress: true`），不会排队等待。因此手动构建也可能被随后启动的定时任务取消。

自动更新规则（保守策略）：

- 如果存在打开的 `apk-upstream-sync` issue，跳过本次更新；
- 把 `upstream/main` 合并到 `feat/termux-apk`，把 `upstream/online` 合并到
  `feat/termux-apk-online`，保留之前所有 APK 修改；
- 合并冲突、构建失败、APK 验证失败或推送失败时，**不推送任何分支更新**，保持上次成功版本，
  并创建（或复用）该 label 的 issue，附上 Actions 运行链接；不会 force-push；
- 只有两个通道都构建并验证成功后才原子推送适配分支；修复后关闭 issue，下一次定时任务会
  重新尝试；
- 手动 dispatch 的 `sync` 输入也走同样的合并/验证；如果已有阻塞 issue，手动 sync 会跳过合并，
  只构建当前分支并发布手动 Release。

工作流会：

1. 安装 JDK 17、Android SDK（`platforms;android-34`、`build-tools;34.0.0`、`platform-tools`）和 NDK 30.0.16248370；
2. 按需把上游分支合并到两个适配分支；
3. 对每个通道运行 `python3 tools/android-apk/prepare-runtime.py`；
4. 用 Gradle 8.7 + AGP 8.5.2 分别构建 `assembleDebug`，传入
   `-Pflorrio.apkChannel=<main|online>` 和 `-PflorrioBuildStamp=<YYYYMMDDHH>`；
5. 收集并验证六个 APK 和校验值，上传 Actions artifact；
6. 只在定时/手动 sync 且所有验证成功后推送适配分支；只有手动构建才创建/更新 Release。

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
  etc/tls/openssl.cnf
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
   `tools/client/serve.mjs --host <127.0.0.1 或 0.0.0.0> --port 8490`；
   默认只监听 `127.0.0.1`，在"联机与账号设置"中开启局域网后监听 `0.0.0.0`；
6. 轮询 `http://127.0.0.1:8490/world/health` 和 `http://127.0.0.1:8490/world/accounts/policy`，
   两者都返回 200 后 WebView 才打开 `http://localhost:8490/`。这样首次进入时不会因为
   后端/账号策略尚未就绪而出现 `Account policy unavailable` 或卡在客户端初始化。

为了避免 Android WebView 把 `localhost` 解析到 `::1` 后卡在 IPv6 连接上，`serve.mjs` 在绑定
IPv4 地址的同时会在 `[::1]:8490` 上起一个 TCP 转发到同一端口；失败时只打印警告，不影响 IPv4。
因此 `http://localhost:8490/` 在 IPv4/IPv6 两种解析下都能用，WebView 的 `localStorage` 来源
（`localhost`）也不会因为改用 `127.0.0.1` 而丢失。

`runtime-version.txt` 指纹控制是否重新解压资源，所以仓库提交更新后不需要修改 Gradle 的版本号
也能拿到新资源。

## App 菜单与子页面

Activity 顶部有 ActionBar 溢出菜单（三个点），提供以下入口：

| 菜单 | 行为 |
| --- | --- |
| 注册 / 登录 | 在 App 内置 WebView 打开 `/register` |
| 管理后台 | 在 App 内置 WebView 打开 `/admin` |
| 联机与账号设置… | 配置局域网访问与 App 注册管理员开关，并显示/复制局域网地址 |
| 在浏览器中打开 | 用系统浏览器打开游戏主页、注册页或管理后台 |
| 刷新 | 重新加载当前 WebView 页面 |

代理壳（VPN）构建没有内置 WebView：注册/登录、管理后台和游戏都通过系统浏览器打开；
最后一项菜单变成「重新授权 VPN」，用于重新发起 VPN 授权并启动代理壳服务。

如果系统 WebView 太旧，App 会自动进入"浏览器兼容模式"：以下菜单里的注册/管理/刷新会改为
在系统浏览器打开，游戏也在浏览器中打开，详见下一节。

因为账号 Token 保存在同源 `localStorage` 里，在 App 内置 WebView 打开
`/register`、`/admin`，以及管理页面里的 `/mobs`、`/unique` 等链接时会沿用当前登录态，
不需要重新登录；按返回键可以回到游戏页面。系统浏览器有独立的 `localStorage`，
从菜单"在浏览器中打开"进入注册页/管理后台时需要用账号密码重新登录。

`/admin` 会读取同源 Token 调用管理接口；这个账号是否具有管理员权限仍由服务端
`guests.is_admin` 检查，页面外壳公开但普通账号只能得到 403。

## WebView 兼容与自动回退

App 启动时读取系统 WebView 的 User-Agent 中的 Chrome 主版本：

- Chrome/100 及以上：使用内置 WebView 加载游戏和管理页面；
- 低于 100 或无法识别：自动进入浏览器兼容模式，不再尝试在那个 WebView 中加载原版客户端，
  而是显示提示和"在浏览器中打开游戏"按钮；菜单里的"注册/登录""管理后台"以及
  "在浏览器中打开"都会启动系统浏览器；本地服务器、前台服务和局域网监听仍由 App 运行。

这是为了兼容较旧的 Android System WebView：

- 旧 WebView 没有 `Element.replaceChildren`（Chrome 86+），管理后台会报
  `tbody.replaceChildren is not a function`；
- 原版客户端在旧 WebView 中会报 `Client initialization failed. Please reload to retry.`，
  但同一台手机的 Chrome 浏览器可以正常进入。

设置对话框会显示当前检测到的 WebView 版本。把 Android System WebView 更新到较新版本后，
下次启动会自动恢复内置 WebView。旧 WebView 的 App 建议使用保活版，让服务器在浏览器游戏
期间保持运行；账号注册/管理后台在浏览器中访问 `http://localhost:8490/` 同样是本机回环，
因此"本机注册默认管理员"仍然适用。

Chrome/100 及以上时也不会盲目信任 WebView。首次加载游戏页时 App 会观察进度：

- 12 秒内完全没有页面进度：先用 `http://127.0.0.1:8490/` 再试一次（规避 `localhost` 的
  IPv6 解析问题）；仍无响应则自动改为系统浏览器；
- 主框架加载错误、HTTP 4xx/5xx、WebView 渲染进程被回收（`onRenderProcessGone`）：自动改为
  系统浏览器；
- 页面加载后每 2 秒检查一次加载状态；如果页面显示 `Client initialization failed` /
  `Account policy unavailable` 等错误，或者 45 秒内没有完成初始化，也会自动改为系统浏览器。

自动回退时会弹出一条 Toast，并在 App 界面显示具体原因；随后用系统浏览器打开
`http://localhost:8490/`。回退后菜单里的"注册/登录""管理后台"等入口也改为在系统浏览器打开。
`adb logcat -s FlorrioWorld` 会记录 `WebView page started/finished`、`[console]`、回退原因和
WebView 版本，方便判断是个别设备的 WebView/GPU 问题还是服务器问题。

如果回退过程使用了 `127.0.0.1` 尝试，该来源的 `localStorage` 与 `localhost` 不同，已有账号可能
需要重新登录（服务器端账号和存档不受影响）。

## 局域网联机

"联机与账号设置"中的 **允许局域网访问** 会把本地 Node 服务从 `127.0.0.1` 改为
`0.0.0.0`，并重启服务（`serve.mjs --host 0.0.0.0`）。开启后：

- App 自己仍然使用 `http://localhost:8490/`，不受影响；
- 同一 Wi-Fi 下的其他设备用浏览器访问手机局域网 IPv4 地址（对话框和 ActionBar 副标题会显示
  `http://<手机IP>:8490/`；可点"复制地址"）；
- 其他玩家可以在浏览器里沿用 `main` 的 Local guest 或打开 `/register` 注册账号游玩；
- 本机 Android 10 上 `serve.mjs` 的 WebSocket Origin 校验按请求的 Host/Origin 判断，
  通过局域网 IP 访问时页面和 WebSocket 都跟随该地址；
- 默认关闭，避免在公共 Wi-Fi 下无意暴露注册/管理页面。建议只在可信家庭/局域网开启。

设置保存在 `filesDir/florrio-world/lan-enabled`，服务进程与 Activity 进程都直接读取
这个小文件（不使用可能被多进程缓存的 SharedPreferences）。开关变化后会重启本地服务，
Activity 等 `/world/health` 恢复后刷新 WebView。

局域网访问只提供浏览器页面；其他玩家暂时不需要、也没有 Android 客户端。App 与 App
之间的直连方案见文末"后续方案"。

## 账号注册与 App 管理员

`main` 的账号页 `/register` 支持注册、登录、重设密码；无账号时 bootstrap 读取
`/world/accounts/policy`，按 `allowGuests` 使用 Local guest，不强制登录。
App 的"注册 / 登录"入口打开的就是这个页面。

App 设置里的 **本机（App/浏览器）注册的账号默认成为管理员**（默认开启）用于设备所有者：

- App 启动 Node 时设置环境变量 `FLORRIO_APP_ADMIN_REGISTRATIONS=1`，并把同样的变量
  传给 `world_host`；
- `tools/client/serve.mjs` 在代理 `/world/` 请求时，只有原始 TCP 来源确实是回环地址
  （127.0.0.1 / ::1）才添加内部请求头 `X-Florrio-App-Client: 1`；客户端自己伪造的
  同名头会被删除；
- `world_host` 只在环境变量开启且该头存在时，把本次 `/world/accounts/register`
  创建的账号写成 `is_admin=1`；
- 局域网浏览器从手机 IP 访问时不是回环连接，因此即使功能开启，局域网玩家注册的账号仍是普通账号；
- 关闭这个开关后需要重启本地服务，之后新注册的账号不再自动成为管理员；已有的管理员
  不会被降级（可在管理后台/数据库调整）。

这是"设备所有者在本机（App WebView 或浏览器 localhost）注册的账号默认管理"的简化实现。它信任本机回环来源，因此理论上
本机其他能访问 `127.0.0.1:8490` 的应用也能触发同样的注册路径；如需要更强隔离，可以后续
改成由 App 注入一次性 token 或在服务端增加显式的管理员授权机制。这个功能默认只安装在
用户自己的手机，且可以在设置里关闭。

## 本地服务看门狗

除了 Node 进程退出时重启 Node 的原有逻辑，App 还增加了 C++ 后端健康检查：

- 每 5 秒检查一次 `http://127.0.0.1:8490/world/health`；连续 3 次失败就销毁 Node 进程，
  由 Node 看门狗重启 `serve.mjs` 和 `world_host`；
- 首次启动同时等待 `/world/health` 和 `/world/accounts/policy` 返回 200 后才加载 WebView，
  避免账号策略接口先于后端就绪导致 "Account policy unavailable"；这也是 online 构建
  首次进入能正常加载的关键；
- 菜单里的"刷新"可以在服务恢复后重新加载页面。运行日志仍走 `adb logcat -s FlorrioWorld`。

## 保活模式（同包名方案）

保活 APK 的服务器运行在由 `KeepAliveService` 管理的独立进程 `:keepalive` 中：

- `android:process=":keepalive"`；
- `foregroundServiceType="specialUse"`（Android 14+ 需要 `FOREGROUND_SERVICE_SPECIAL_USE` 权限）；
- 持久通知显示"本地游戏服务器正在后台运行"，带"停止"按钮；
- `START_STICKY`、`stopWithTask="false"`，Activity 进程被回收不会带走服务器进程；
- 持有 partial WakeLock，防止 CPU 在锁屏后立即休眠（会增加耗电）；
- Node 进程由该服务进程拉起，并带看门狗：Node 退出时按 2 秒间隔重试，最多 5 次；
  后端 `/world/health` 连续失败 3 次也会触发 Node 重启；
- 打开 App 会再次向服务发送 start intent；服务收到时调用 `ensureStarted`，
  可在服务被回收或看门狗放弃后重新拉起本地服务；设置变化则发送 `ACTION_RESTART`；
- 如果某些 ROM 拒绝启动前台服务，Activity 会退回到本进程直接启动服务器。

设置 → 应用 → Florrio World → 电池 / 后台限制，设为"无限制"会明显提高国产 ROM 下的存活率。
本原型不做开机自启、也不做 JobScheduler/双进程互相拉起。

## 代理壳（VPN）构建

`florrio-world-shell-<main|online>-debug.apk` 与同通道另外两个 APK **使用同一个包名和同一签名**
（main 为 `cn.acombcom.florr`，online 为 `cn.acombcom.online`），只是构建模式不同。安装它会覆盖
同通道游戏 APK（同通道不能同时安装），但 `data/local/`、账号和设置全部保留；另一个通道包名
不同，可以同时安装。

- 不创建 WebView；Activity 只显示服务器状态、VPN 状态和本机/局域网地址，游戏请用系统浏览器打开；
- 启动时先调用 `VpnService.prepare()` 请求 VPN 授权。用户同意后，`KeepAliveService`
  （`:keepalive` 进程 + 前台服务 + 持久通知）建立 VPN，再启动 Node；
- VPN 只添加 `10.111.0.2/32` 一条不用的测试路由，不接管默认流量、不修改 DNS；它只是让 Android
  把 App 当成活动 VPN，从而明显降低后台进程被系统回收的概率；
- 状态页和持久通知显示 VPN 是否已连接。VPN 被系统或其他 VPN 撤销时，`onRevoke()` 会关闭 tun
  并更新状态，可从菜单「重新授权 VPN」重试；
- 拒绝 VPN 授权时不会启动本地服务器，页面会提示；可在同一菜单重新授权；
- 和同通道的 plain/keepalive 共用 `filesDir/florrio-world/` 里的存档、账号和运行时，不需要迁移数据；
- 默认只监听 `127.0.0.1`；在菜单「联机与账号设置」里开启局域网后监听 `0.0.0.0`，本机浏览器访问
  `http://localhost:8490/`，其他设备访问 `http://<手机IP>:8490/`；
- Android 同一时间只允许一个活动 VPN。设备上如果还有别的 VPN，本构建建立 VPN 时可能将其替换或
  触发系统提示；这也会影响该 VPN 的连接；
- 要回到内置 WebView 模式，直接安装 plain 或 keepalive APK 覆盖即可；VPN 授权会保留，但在这些
  构建里不会再建立 VPN；
- 正常结束服务请在通知栏点「停止」。`adb shell am force-stop` 会连同 VPN 和服务一起停掉。

## 签名

工作流读取以下仓库 Secrets：

| Secret | 内容 |
| --- | --- |
| `FLORRIO_KEYSTORE_BASE64` | 签名 keystore 的 Base64 |
| `FLORRIO_KEYSTORE_PASSWORD` | keystore 密码 |
| `FLORRIO_KEY_ALIAS` | 密钥别名（当前为 `florrio`） |
| `FLORRIO_KEY_PASSWORD` | 密钥密码（PKCS12 下与 keystore 密码相同） |

没有配置这些 Secrets 时，Gradle 会回退到 runner 的调试密钥；同一次构建里的六个 APK 仍然同签名，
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
apksigner verify --print-certs dist/florrio-world-plain-main-debug.apk
aapt dump badging dist/florrio-world-plain-main-debug.apk | grep -E 'package:|versionCode|versionName|native-code'
```

安装后：

```sh
adb install -r dist/florrio-world-keepalive-main-debug.apk
adb logcat -s FlorrioWorld
```

代理壳（VPN）构建覆盖安装同通道同一包名后，首次启动会弹出系统 VPN 授权；同意后日志中应出现
`KeepAliveService` / `Shell VPN established`，状态页显示“VPN：已连接”。如果被拒绝，服务器不会启动，
可用菜单「重新授权 VPN」重试。定时任务的产物在 Actions run 的 artifact
`florrio-world-apk-<YYYYMMDDHH>` 中；手动 Run workflow 的产物同时出现在 Release。

正常情况下可以看到：

```text
[serve] Verified 289 files; build 52618caec8c835bda88ce34c17aa6214ef3f7f84
[serve] World listening on 127.0.0.1:8490
[serve] Local C++ backend; runtime JS ...
```

## 与上游代码的最小改动

APK 的大部分逻辑都在 `android-apk/`、`.github/workflows/build-termux-apk.yml` 和
`tools/android-apk/prepare-runtime.py` 中；为了满足本机注册、联机和管理员需求，
`main` 和 `online` 适配分支上额外改了几处小逻辑：

- `tools/client/serve.mjs`：在原有 IPv4 监听之外为回环地址启动 `[::1]` TCP 转发，避免
  WebView 把 `localhost` 解析到 IPv6 后无响应；
- `tools/client/serve.mjs`：在代理 `/world/` 请求时，如果环境变量
  `FLORRIO_APP_ADMIN_REGISTRATIONS=1` 且 TCP 来源是回环地址，向内部请求添加
  `X-Florrio-App-Client: 1`（并删除客户端伪造的同名头）；
- `server/net/host.cpp`、`server/net/account_routes.*`：读取该开关和请求头，把
  "本次注册是否由 App 发起"传给账号注册处理；
- `server/store/guests.*`：`register_account` 增加可选的 `admin` 参数，写入
  `guests.is_admin`。

注册管理员相关改动默认关闭（没有环境变量时行为与上游完全一致）；IPv6 回环转发只增加
本地回环转发，常规 IPv4 访问和服务端协议没有变化。

## 后续方案：App 与 App 直连（本轮只评估，不实现）

当前"局域网联机"是一台手机上的 App 作为主机，其他玩家用浏览器访问。App 与 App
直连可以考虑以下阶段：

1. **加入方 App 加载主机 URL（可行性高）**：加入方只提供一个"加入局域网"入口，输入或
   扫描到 `http://<主机IP>:8490/` 后，直接让 WebView 打开该地址，甚至不启动本机
   `node`/`world_host`。服务端协议、账号页、联机和管理页都不需要改，主机 App 只需保持
   `0.0.0.0` 监听。账号 Token 属于主机 origin 的 `localStorage`，加入方切换主机时需要
   重新登录，这是客户端存储模型决定的。
2. **发现主机（可行性中等）**：最可靠的是二维码/手动输入"IP:端口"；其次是 Android NSD
   （mDNS）或 UDP 广播，后者可能需要 `WifiManager.MulticastLock` 并受路由器
   AP 隔离/组播限制；Wi-Fi Direct/蓝牙需要额外权限和配对流程，复杂度明显更高。
3. **安全与身份（需要设计）**：当前是可信局域网内的明文 HTTP，适合家庭网络；若做
   正式 App 直连，建议主机生成一次性邀请码或自签 TLS，并禁止把 App 管理员自动授予
   加入方。加入方注册的账号应保持普通账号，管理员只由主机 App 侧授予。
4. **自动发现/联机房间/云中转（低优先级）**：需要额外的发现协议、房间状态、NAT
   穿透或中继服务，属于后续版本，不在本次范围内。

结论：以"主机 App 保持 `0.0.0.0` 监听 + 加入方 App 直接 WebView 打开主机地址"为最小
可行方案，不需要改协议；自动发现和身份/加密需要额外开发。本轮不实现这些功能，只保留
当前局域网浏览器访问的主机模式。

## 已知边界

- 只支持 `arm64-v8a`；不支持 32 位设备、x86 模拟器。
- 这是原型：顶部 ActionBar 占用少量高度，没有独立启动页；仅对上游做了上面列出的
  最小适配，其余核心玩法逻辑未改。
- 首次启动需要解压约 37 MB 资源和 Termux 运行时；旧设备可能耗时几十秒。
- 局域网联机默认关闭；开启后是明文 HTTP，账号/管理页面暴露给局域网，请只在可信网络使用。
- 本机（App/浏览器）注册自动管理员默认开启，依赖回环来源标记；本机其他能访问
  `127.0.0.1:8490` 的应用理论上也能触发同一注册路径，如不信任本机环境请关闭该开关或
  后续改成一次性 token。
- 局域网浏览器用户注册的是普通账号；管理员需要由主机 App 侧创建或由现有管理员授予。
- App 与 App 直连、自动发现、房间/中继均未实现，仅见上面的可行性说明。
- Android System WebView 低于 Chrome/100 时，App 自动改用系统浏览器；WebView 版本较新
  但页面加载失败、渲染进程崩溃或客户端初始化失败时，也会自动回退（见"WebView 兼容与自动回退"）。
  浏览器可使用，WebView 需更新/修复后才能恢复内置体验。
- 同一通道的三个 APK 包名相同，不能同时安装；代理壳（VPN）只是浏览器服务器构建，数据与同通道
  游戏 APK 共用。main 和 online 包名不同，可以同时安装但数据目录独立。代理壳必须获得 VPN 授权，
  并会占用系统 VPN 通道；系统/其他 VPN 撤销授权后 VPN 会断开，需要重新授权。没有 VPN 授权时
  不会启动本地服务器。
- `world_host` 当前按"不要 strip"的要求保留 debug 信息，APK 约 85 MB；安装后解压出的
  native 库会更大，存储紧张时后续可以改用 `c++_shared` 或 strip。
- Bundle 的 Termux 二进制期望 Android 7+（minSdk 24）。版本化 SONAME 会被重命名（例如
  `libcrypto.so.4` → `libcrypto4.so`），并通过 `patchelf` 改写所有 `DT_NEEDED` 与 `$ORIGIN` rpath。
- `world_host` 通过 App 私有目录里的符号链接指向 `nativeLibraryDir` 中的可执行文件；
  Android 10 已实测可用。部分 Android 11+ 的 FUSE/SELinux 行为更严格，如果后续遇到
  `world_host` 无法执行，可把 `serve.mjs` 的 native binary 路径改为环境变量覆盖，
  避免私有目录符号链接。
- NDK 的 sysroot 里有 `libc++_shared.so`，但 Android 系统里没有它；脚本会从 Termux 的 `libc++`
  包把它打进 jniLibs（否则 Node/ICU 启动会报 `library "libc++_shared.so" not found`）。
- Node 的 OpenSSL 默认配置路径编译成了 Termux 的 `/data/data/com.termux/files/usr/etc/tls/openssl.cnf`。
  APK 会携带一份并设置 `OPENSSL_CONF`，否则应用无权读取 Termux 的目录，Node 会直接
  `OpenSSL configuration error` 并以 13 退出。
- `world_host` 用 Termux 的 `openssl3` 头文件和库构建（OpenSSL 3.6.x）；Node.js 自身需要 OpenSSL 4 的库，
  两套库会在 APK 里并存为不同文件名。
- WebView 的 Passkey / WebAuthn 支持取决于系统 WebView；如果原客户端某功能依赖 Passkey，手机上可能不完整。
