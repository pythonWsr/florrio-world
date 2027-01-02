# Florrio World Android APK 0.1.{{VERSION}}

- versionName: `0.1.{{VERSION}}`
- versionCode: `{{VERSION}}`
- main 构建: `{{MAIN_SHA}}`
- online 构建: `{{ONLINE_SHA}}`
- Actions 运行: {{RUN_URL}}
- Actions artifact: `florrio-world-apk-{{VERSION}}`
- 本 Release 为手动构建；每 4 小时的自动同步构建只上传到 Actions artifact，不自动发布 Release。

## 推荐下载

| 使用场景 | 推荐文件 | 原因 |
| --- | --- | --- |
| 想在 App 内直接玩（首选） | `florrio-world-keepalive-online-debug.apk` | online 服务端/管理端适配更完整；保留内置 WebView；`:keepalive` 前台服务保活。 |
| 只把手机当服务器、用浏览器玩 | `florrio-world-shell-online-debug.apk` | VPN 代理壳，后台存活率最高；不内嵌 WebView。 |
| 想与上游 `main` 保持一致 | 对应的 `-main-` 文件 | 代码基于上游 `main` 分支。 |
| 临时测试、不需要后台存活 | `florrio-world-plain-*-debug.apk` | 最简模式，退出 App 后服务即停止。 |

如果更希望使用 main 分支的服务端行为，把推荐文件名里的 `-online-` 换成 `-main-` 即可。

## 三种构建模式

| 模式 | 内置 WebView | 后台存活 | 说明 |
| --- | --- | --- | --- |
| plain | 是 | 弱 | 服务器与 WebView 位于同一个 Activity 进程；退出 App 后服务随之停止。 |
| keepalive | 是 | 强 | 服务器运行在独立的 `:keepalive` 进程 + 前台服务 + 持久通知中；仍保留 App 内 WebView。 |
| shell | 否 | 很强 | 代理壳（VPN）构建：用 `VpnService` + 前台服务运行服务器；不内嵌 WebView，用系统浏览器游玩。 |

**WebView 行为**：plain / keepalive 启动时检测系统 WebView；Chrome/100 及以上默认在 App 内运行；低于 100、加载无响应、主框架错误、渲染进程崩溃、账号策略或客户端初始化失败时，会自动改用系统浏览器并显示回退原因。

**shell 模式**：没有内置 WebView；首次启动需要授权系统 VPN。VPN 只添加一条测试路由，不接管默认流量、不改 DNS，仅用于提高后台存活率；它会占用系统 VPN 通道，可能与其他 VPN 冲突。拒绝 VPN 授权时不会启动本地服务器，可在菜单「重新授权 VPN」重试。

**首次进入**：plain / keepalive 会同时等待 `/world/health` 和 `/world/accounts/policy` 返回 200 后才加载 WebView，避免因账号策略或用户信息尚未就绪而出现 `Account policy unavailable` / `Client initialization failed`。

## main 与 online 的区别

| 通道 | 分支 | 包名 | 特点 |
| --- | --- | --- | --- |
| main | `main` | `cn.acombcom.florr` | 与上游 main 保持一致 |
| online | `online` | `cn.acombcom.online` | 服务端/管理后台适配更完整（推荐） |

- 同一通道的 plain / keepalive / shell 使用同一个包名，不能同时安装；互相覆盖时会保留 `data/local/` 存档、账号和设置。
- main 与 online 包名不同，可以同时安装；两者的数据目录（存档、账号、设置、WebView localStorage）互相独立，不自动互通。
- 两套本地服务器都使用 8490 端口，同一时间请只运行一套。切换通道前，先在通知栏停止旧服务并完全退出旧 App，避免后启动的版本复用到仍在运行的旧本地服务器。
- 所有文件使用同一签名密钥，均为 Debug APK，可直接侧载安装。

## 文件清单

| 文件 | 通道 | 模式 | 包名 |
| --- | --- | --- | --- |
| `florrio-world-plain-main-debug.apk` | main | plain | `cn.acombcom.florr` |
| `florrio-world-keepalive-main-debug.apk` | main | keepalive | `cn.acombcom.florr` |
| `florrio-world-shell-main-debug.apk` | main | shell | `cn.acombcom.florr` |
| `florrio-world-plain-online-debug.apk` | online | plain | `cn.acombcom.online` |
| `florrio-world-keepalive-online-debug.apk` | online | keepalive | `cn.acombcom.online` |
| `florrio-world-shell-online-debug.apk` | online | shell | `cn.acombcom.online` |
