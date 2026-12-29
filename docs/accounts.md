# 账号注册与登录

启动服务后访问 `/register`（`/register/`、`/register.html` 同样可用），页面提供「注册账号」「登录」「重设密码」三个页签。注册时提供用户名、密码和图形验证码，用户名直接作为游戏内的永久昵称保存。登录时使用已注册的用户名和密码。注册或登录成功后，页面将账号 Token 写入 `localStorage.cp6_player_id` 并确认写入成功，随后自动跳转游戏主页 `/`，不通过 URL 传递 Token。存储失败时保留在账号页并显示提示；注册已经成功的账号可在允许本地存储后切换到「登录」重试。

用户名沿用游戏的永久昵称规则：3–13 位，只允许 ASCII 英文字母、数字、`_`、`-`，至少含 3 位字母或数字，两个符号不能相邻，包括 `_-`、`-_`。用户名不区分大小写且永久唯一，与已有游客昵称共用命名空间。规则来自当前原件的[昵称提示提取物](../reference/52618cae/embedded/i18n/en_US/ui.txt)及现有 `Guests::set_name` 校验。

密码区分大小写，保留首尾空格，长度为 8–128 个 UTF-8 字节，不接受 NUL。英文字符各占 1 字节，中文等字符占多个字节。这是本地独立账号页的密码规则。

账号和游戏存档共用 `data/local/guests.sqlite`。数据库自动迁移到 schema 50，`account_passwords` 保存 scrypt/1 校验值和独立随机盐（N=32768，r=8，p=1，32 字节校验值，16 字节随机盐以十六进制保存），不保存明文密码。账号、永久昵称和密码凭据在同一个事务中提交；初始库存沿用现有发放流程。密码计算使用有界工作线程队列，不阻塞游戏主循环。`account_tokens` 仅保存重设后的登录 Token，存档关联键保持稳定；游戏连接通过共享内存标记检查失效，不在每帧查询数据库。

已有账号可在「重设密码」中粘贴登录 Token 或选择「使用本机登录 Token」，输入新密码后提交。游客首次设置密码时沿用游戏昵称，尚未取名的游客需要按提示补填永久用户名。成功后点击「前往登录」，使用用户名和新密码登录。重设密码本身不切换本机账号。密码和新 Token 在同一事务中提交。旧密码、旧 Token 和旧登录链接立即失效，已有游戏连接会退出，旧连接凭据也不能恢复登录。重新登录后使用新 Token，游戏进度、公会、Passkey 和权限保持不变。

启动时，bootstrap 先获取全局游客策略。管理员关闭「是否允许游客」后，没有本地 token 或 token 无效的访问会跳转 `/register`；已有有效 token（包括原有游客存档）仍可进入。配置或验证服务不可用时停止启动并显示重试提示，不将服务异常当作账号失效。

原有 `/?token=...` 登录链接继续可用。打开链接时，页面先向服务端验证 token 存在，再写入 `localStorage.cp6_player_id` 并确认写入成功，然后加载原版 `client.js`。原生账号握手继续使用这一 token，昵称、库存和进度由服务端正常投影。链接中的 token 在写入后从当前地址栏移除；刷新继续使用本地存储中的同一账号。页面和响应禁用 Referrer 传播。无效链接在允许游客时显示错误，禁止游客时跳转 `/register`；存储失败会停止客户端启动，不回退创建游客。

独立页面不会给原游戏画布增加控件，也不修改原客户端 JS/Wasm。原生登录入口和 Ready 流程保持原样。Token 和登录链接都是持有即可登录的凭据，应妥善保管；外网部署使用 HTTPS。

## HTTP 接口

接口使用同源 JSON，除标注为 GET 的接口外均使用 POST；响应不缓存。

`GET /world/accounts/policy` 公开返回 `{"allowGuests":true}`。bootstrap 在原客户端加载前读取 `allowGuests` 决定是否需要身份验证。

| 路由 | 请求 | 成功响应 |
| --- | --- | --- |
| `GET /world/accounts/captcha` | 无请求体 | `200`，包含随机 `id`、BMP 图像 Data URL `image`、`expiresIn:300`；不返回明文答案 |
| `/world/accounts/register` | `{"username":"Petal_1","password":"example-password","captchaId":"...","captchaAnswer":"23456"}` | `201`，`{"username":"Petal_1","token":"...","url":"/?token=..."}` |
| `/world/accounts/token` | `{"username":"Petal_1","password":"example-password"}`，用户名不区分大小写；登录页调用此接口验证密码 | `200`，返回账号当前的 Token |
| `/world/accounts/reset-password` | `{"token":"...","password":"new-password"}`，未取名时返回 `400 name-required`，补充 `username` 后重试 | `200`，返回永久用户名、新 Token 和新登录链接 |
| `/world/accounts/verify` | `{"token":"..."}` | `204`，仅验证当前 Token 有效，不创建账号 |

无效输入返回 `400`，用户名重复返回 `409`，用户名密码错误或未知 token 返回 `401`。请求过大返回 `413`，非 JSON 返回 `415`，并发队列已满返回 `429`，账号服务暂不可用返回 `503`。未知用户名与错误密码使用相同的通用错误，响应不包含 Token。

注册缺少验证码字段时返回 `400 captcha-required`；答案错误、过期、未知或已使用的验证码返回 `400 invalid-captcha`。每个验证码只允许校验一次，答错也会消耗；后续注册失败同样需要新验证码。验证码按随机 ID 独立保存，不以 IP 共享或替换，五分钟后失效，进程重启后清空。存储最多保留 16,384 个未消费且尚未清理的验证码，容量已满时返回 `503 account-unavailable`；应用的有界账号工作队列仍保留过载保护，但不执行每 IP 注册冷却或验证码刷新限速。

## Nginx 注册防刷

应用仅保留验证码，Nginx 负责限制请求频率。以下配置针对注册提交的真实接口，而不是 `/register` 页面 GET；不影响登录、密码重置或游戏连接。它限制的是**注册尝试**，包括验证码错误、重名等失败请求，不是成功注册数。

先将 Node 入口绑定回环地址，端口应与 `proxy_pass` 一致：

```sh
npm start -- --host 127.0.0.1 --port 8490
```

`origin` 是浏览器来源校验，不控制监听地址。回环监听能阻止外部直接绕过 Nginx，但不能阻止本机其他进程访问；Nginx 与应用需要处在同一主机网络命名空间，否则应使用私网和防火墙限制入口来源。

以下两段合并到现有 Nginx 配置中。第一段放在 `http {}` 内，第二段放在处理该站点的现有 `server {}` 内；原有 TLS、静态资源及 WebSocket 配置保持不变。

```nginx
# http {}
map $request_method $world_registration_key {
    default "";
    POST    $binary_remote_addr;
}
map $request_method $world_captcha_key {
    default "";
    GET     $binary_remote_addr;
}
limit_req_zone $world_registration_key zone=world_registration:10m rate=1r/m;
limit_req_zone $world_captcha_key zone=world_captcha:10m rate=1r/s;
```

```nginx
# Existing server {}
location = /world/accounts/register {
    client_max_body_size 4k;
    limit_req zone=world_registration;
    limit_req_status 429;
    error_page 429 = @world_registration_limited;

    proxy_pass http://127.0.0.1:8490;
    proxy_http_version 1.1;
    proxy_set_header Host $http_host;
    proxy_intercept_errors off;
}

location = /world/accounts/captcha {
    limit_req zone=world_captcha burst=2 nodelay;
    limit_req_status 429;
    error_page 429 = @world_captcha_limited;

    proxy_pass http://127.0.0.1:8490;
    proxy_http_version 1.1;
    proxy_set_header Host $http_host;
    proxy_cache off;
    proxy_intercept_errors off;
}

location @world_registration_limited {
    default_type application/json;
    add_header Cache-Control "no-store" always;
    add_header Retry-After "60" always;
    return 429 '{"error":"too-many-requests","retryAfter":60}';
}

location @world_captcha_limited {
    default_type application/json;
    add_header Cache-Control "no-store" always;
    add_header Retry-After "1" always;
    return 429 '{"error":"too-many-requests","retryAfter":1}';
}
```

注册限制不设置 `burst`，避免突发额度放行连续注册；同一 IP 再次提交需等待约 60 秒，失败请求也计入额度。若希望允许输错后快速重试，可改成 `rate=5r/m`，并将注册响应中的两个 `60` 改成 `12`，但这不再是每分钟一次尝试。验证码单独限速，避免刷新验证码消耗注册额度，也避免验证码生成接口被无限请求。

若 Nginx 直接面对客户端，使用上述 `$binary_remote_addr` 即可，不要拿客户端可伪造的 `X-Forwarded-For` 直接作为限流键。若 Nginx 前还有 CDN/LB，须先在 Nginx `real_ip` 模块中只信任该 CDN/LB 的真实出口网段并采用其约定的客户端 IP 头，再使用 `$binary_remote_addr`。不要设置 `set_real_ip_from 0.0.0.0/0` 或 `::/0`。应用的验证码无需读取任何真实 IP 转发头。

部署前执行 `nginx -t`，检查成功后再 reload。连续发送两次相同 IP 的注册 POST，应依次得到应用的正常校验响应和 Nginx 的 JSON `429`，即使第一次验证码错误也应如此；不同 IP 应有独立额度。Nginx 多实例不会自动共享此额度，共用出口的用户则会共用额度。简易图形验证码只能增加自动化成本，不能替代边缘限流。

以上仅配置账号 HTTP 接口，不代表完整的 HTTPS/WebSocket 部署。当前 Node 入口仍按 `http://${Host}` 校验 WebSocket Origin，给 Nginx 添加 HTTPS 后不会自动兼容游戏 WebSocket 或 Passkey；相关来源校验需要单独处理，不能通过将 `origin` 设为 `127.0.0.1` 解决。

## 验证

```sh
npm run build
ctest --test-dir build/world/native --output-on-failure
npm run test:unit
npm run test:accounts
npm run verify:reference
```

原生测试覆盖命名规则、密码校验、重名及并发注册、事务回滚、schema 14 迁移和重启恢复；Node 测试覆盖 HTTP 入口和客户端启动顺序；浏览器测试覆盖注册与登录直接写入本地存储并跳转、存储失败、密码重设、错误密码、移动布局、原有 Token 链接兼容，以及原版游戏中的昵称及存档。浏览器测试使用临时存档，不修改日常存档。
