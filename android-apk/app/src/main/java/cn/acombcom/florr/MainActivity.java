package cn.acombcom.florr;

import android.app.ActionBar;
import android.app.Activity;
import android.app.AlertDialog;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.DialogInterface;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.graphics.Bitmap;
import android.net.VpnService;
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.os.SystemClock;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.view.WindowManager;
import android.webkit.ConsoleMessage;
import android.webkit.RenderProcessGoneDetail;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebResourceResponse;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;
import android.widget.Toast;

import java.net.Inet4Address;
import java.net.InetAddress;
import java.net.NetworkInterface;
import java.util.ArrayList;
import java.util.Collections;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public class MainActivity extends Activity {
    private static final String TAG = "FlorrioWorld";
    private static final int NOTIFICATION_PERMISSION_REQUEST = 8491;
    private static final int VPN_PERMISSION_REQUEST = 8492;
    private static final String LOCAL_ORIGIN = "http://localhost:" + ServerManager.PORT;
    private static final String LOOPBACK_IP_ORIGIN = "http://127.0.0.1:" + ServerManager.PORT;
    private static final long INITIAL_LOAD_TIMEOUT_MS = 12000L;
    private static final long EXTENDED_LOAD_TIMEOUT_MS = 30000L;
    private static final long PAGE_READY_TIMEOUT_MS = 45000L;
    private static final String PAGE_READY_PROBE =
            "(function(){try{"
                    + "var e=document.getElementById('errorDialog');"
                    + "if(e&&getComputedStyle(e).display!=='none')return 'ERROR:'+(e.textContent||'');"
                    + "var l=document.getElementById('loading');"
                    + "if(l&&getComputedStyle(l).display==='none')return 'READY';"
                    + "var s=document.getElementById('loading-step');"
                    + "return 'LOADING:'+(s?s.textContent:'');"
                    + "}catch(x){return 'ERROR:'+(x&&x.message||x);}})()";
    // The main-branch client uses modern JS/WASM features.  Chrome 100 is a
    // conservative floor for the system WebView; older phones (Huawei Android
    // 10 WebView 83 is common) get the browser fallback.
    private static final int MIN_EMBEDDED_CHROME = 100;

    private WebView webView;
    private TextView statusView;
    private Button browserButton;
    private volatile boolean destroyed;
    private Thread startupThread;
    private volatile boolean fallbackServerStarted;
    private boolean browserMode;
    private int webViewChromeMajor;
    private final Handler mainHandler = new Handler(Looper.getMainLooper());
    private boolean watchingInitialLoad;
    private boolean initialProgressSeen;
    private boolean initialLoadExtended;
    private boolean triedLoopbackIpOrigin;
    private String expectedInitialUrl;
    private String activeWebOrigin = LOCAL_ORIGIN;
    private final Runnable initialLoadWatchdog = this::onInitialLoadTimeout;
    private final Runnable pageCheckRunnable = this::pollPageReady;
    private long pageCheckStartedAt;
    private boolean pageCheckActive;
    private boolean browserFallbackRequested;
    private String browserFallbackReason = "";
    private boolean shellServerReady;
    private boolean vpnPromptPending;
    private boolean vpnPromptDenied;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);

        if (BuildConfig.SERVER_ONLY) {
            // The proxy shell never embeds a WebView; game pages are opened in
            // the system browser.
            browserMode = true;
            webViewChromeMajor = 0;
        } else {
            webViewChromeMajor = detectWebViewChromeMajor();
            browserMode = webViewChromeMajor < MIN_EMBEDDED_CHROME;
        }
        Log.i(TAG, "System WebView Chrome major=" + webViewChromeMajor
                + ", browserMode=" + browserMode);

        buildUi();
        ActionBar actionBar = getActionBar();
        if (actionBar != null) {
            actionBar.setTitle(getTitle());
        }
        updateLanSubtitle();

        if (BuildConfig.KEEP_ALIVE) {
            if (BuildConfig.SERVER_ONLY) {
                startShellServiceWithVpnConsent();
            } else {
                startKeepAliveService(null);
                requestNotificationPermission();
            }
        }
        if (!BuildConfig.SERVER_ONLY) {
            startLocalServer();
        }
    }

    @Override
    protected void onResume() {
        super.onResume();
        updateLanSubtitle();
        if (shellServerReady) {
            refreshShellStatus();
        }
        // Returning to the app should make sure the local server is alive
        // again, even if the foreground service was recycled in the meantime.
        if (BuildConfig.KEEP_ALIVE) {
            if (BuildConfig.SERVER_ONLY) {
                startShellServiceWithVpnConsent();
            } else {
                startKeepAliveService(null);
            }
        } else {
            new Thread(() -> ServerManager.ensureStarted(getApplicationContext()),
                    "florrio-resume-ensure").start();
        }
    }

    @Override
    public boolean onCreateOptionsMenu(Menu menu) {
        getMenuInflater().inflate(R.menu.main, menu);
        return true;
    }

    @Override
    public boolean onOptionsItemSelected(MenuItem item) {
        int id = item.getItemId();
        if (id == R.id.action_register) {
            openLocalPage("/register");
            return true;
        }
        if (id == R.id.action_admin) {
            openLocalPage("/admin");
            return true;
        }
        if (id == R.id.action_lan_settings) {
            showSettingsDialog();
            return true;
        }
        if (id == R.id.action_browser_game) {
            openInBrowser("/");
            return true;
        }
        if (id == R.id.action_browser_register) {
            openInBrowser("/register");
            return true;
        }
        if (id == R.id.action_browser_admin) {
            openInBrowser("/admin");
            return true;
        }
        if (id == R.id.action_reload) {
            if (BuildConfig.SERVER_ONLY) {
                vpnPromptDenied = false;
                vpnPromptPending = false;
                startShellServiceWithVpnConsent();
                return true;
            }
            if (browserMode) {
                openInBrowser("/");
            } else if (webView != null) {
                webView.reload();
            }
            return true;
        }
        return super.onOptionsItemSelected(item);
    }

    @Override
    public boolean onPrepareOptionsMenu(Menu menu) {
        MenuItem reload = menu.findItem(R.id.action_reload);
        if (reload != null) {
            if (BuildConfig.SERVER_ONLY) {
                reload.setVisible(true);
                reload.setTitle("重新授权 VPN");
            } else {
                reload.setVisible(true);
                reload.setTitle(browserMode ? "打开浏览器游戏" : "刷新");
            }
        }
        return super.onPrepareOptionsMenu(menu);
    }

    private void buildUi() {
        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);

        if (!BuildConfig.SERVER_ONLY) {
            webView = new WebView(this);
            webView.setBackgroundColor(Color.BLACK);
            webView.setVisibility(View.GONE);
            configureWebView();
            root.addView(webView, new FrameLayout.LayoutParams(
                    FrameLayout.LayoutParams.MATCH_PARENT,
                    FrameLayout.LayoutParams.MATCH_PARENT));
        }

        statusView = new TextView(this);
        statusView.setTextColor(Color.WHITE);
        statusView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        statusView.setGravity(Gravity.CENTER);
        int padding = dp(24);
        statusView.setPadding(padding, padding, padding, padding);
        statusView.setText(BuildConfig.SERVER_ONLY
                ? "正在启动 Florrio World 代理壳…\n首次启动需要解压游戏资源，请稍候。"
                : "正在启动 Florrio World…\n首次启动需要解压游戏资源，请稍候。");
        root.addView(statusView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));

        browserButton = new Button(this);
        browserButton.setText("在浏览器中打开游戏");
        browserButton.setVisibility(View.GONE);
        browserButton.setOnClickListener(view -> openInBrowser("/"));
        FrameLayout.LayoutParams buttonParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.CENTER_HORIZONTAL | Gravity.BOTTOM);
        buttonParams.bottomMargin = dp(64);
        root.addView(browserButton, buttonParams);

        setContentView(root);
    }

    private void configureWebView() {
        WebSettings settings = webView.getSettings();
        settings.setJavaScriptEnabled(true);
        settings.setDomStorageEnabled(true);
        settings.setDatabaseEnabled(true);
        settings.setMediaPlaybackRequiresUserGesture(false);
        settings.setAllowFileAccess(false);
        settings.setAllowContentAccess(false);
        settings.setJavaScriptCanOpenWindowsAutomatically(false);
        settings.setSupportMultipleWindows(false);
        settings.setLoadWithOverviewMode(true);
        settings.setUseWideViewPort(true);
        settings.setCacheMode(WebSettings.LOAD_DEFAULT);
        if (BuildConfig.DEBUG) {
            WebView.setWebContentsDebuggingEnabled(true);
        }

        webView.setWebChromeClient(new WebChromeClient() {
            @Override
            public boolean onConsoleMessage(ConsoleMessage message) {
                Log.i(TAG, "[console] " + message.message()
                        + " (" + message.sourceId() + ":" + message.lineNumber() + ")");
                return true;
            }

            @Override
            public void onProgressChanged(WebView view, int newProgress) {
                super.onProgressChanged(view, newProgress);
                if (watchingInitialLoad && newProgress >= 10) {
                    initialProgressSeen = true;
                }
            }
        });
        webView.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                return false;
            }

            @Override
            public void onPageStarted(WebView view, String url, Bitmap favicon) {
                Log.i(TAG, "WebView page started: " + url);
                super.onPageStarted(view, url, favicon);
                if (watchingInitialLoad && expectedInitialUrl != null
                        && url != null && !url.equals(expectedInitialUrl)) {
                    // The page navigated somewhere else (for example the game
                    // redirected to /register); stop treating it as the initial
                    // game load so the watchdog cannot mis-fire later.
                    stopInitialLoadWatch();
                }
            }

            @Override
            public void onPageFinished(WebView view, String url) {
                Log.i(TAG, "WebView page finished: " + url);
                super.onPageFinished(view, url);
                if (!watchingInitialLoad || expectedInitialUrl == null || url == null
                        || !url.equals(expectedInitialUrl)) {
                    return;
                }
                watchingInitialLoad = false;
                cancelInitialLoadWatchdog();
                schedulePageReadyCheck();
            }

            @Override
            public void onReceivedError(WebView view, WebResourceRequest request,
                                        WebResourceError error) {
                if (request == null || !request.isForMainFrame()) {
                    return;
                }
                String message = "页面加载失败：" + error.getDescription();
                Log.w(TAG, message + " " + request.getUrl());
                if (watchingInitialLoad) {
                    if (expectedInitialUrl != null && request.getUrl() != null
                            && !request.getUrl().toString().equals(expectedInitialUrl)) {
                        return;
                    }
                    if (!tryLoopbackFallback()) {
                        enterBrowserFallback(message);
                    }
                } else {
                    showError(message);
                }
            }

            @Override
            public void onReceivedHttpError(WebView view, WebResourceRequest request,
                                            WebResourceResponse response) {
                if (request == null || !request.isForMainFrame() || response == null
                        || response.getStatusCode() < 400) {
                    return;
                }
                String message = "页面返回错误：" + response.getStatusCode();
                Log.w(TAG, message + " " + request.getUrl());
                if (watchingInitialLoad) {
                    if (expectedInitialUrl != null && request.getUrl() != null
                            && !request.getUrl().toString().equals(expectedInitialUrl)) {
                        return;
                    }
                    if (!tryLoopbackFallback()) {
                        enterBrowserFallback(message);
                    }
                } else {
                    showError(message);
                }
            }

            @Override
            public boolean onRenderProcessGone(WebView view, RenderProcessGoneDetail detail) {
                Log.e(TAG, "WebView renderer gone"
                        + (detail == null ? "" : ", didCrash=" + detail.didCrash()));
                if (view == webView) {
                    webView = null;
                }
                view.setVisibility(View.GONE);
                view.destroy();
                if (!BuildConfig.SERVER_ONLY) {
                    enterBrowserFallback("内置 WebView 渲染进程已退出");
                }
                return true;
            }
        });
    }

    private void startLocalServer() {
        if (startupThread != null && startupThread.isAlive()) {
            return;
        }
        startupThread = new Thread(() -> {
            if (!BuildConfig.KEEP_ALIVE) {
                ServerManager.ensureStarted(getApplicationContext());
            }
            // In the keep-alive flavor the service process extracts the assets
            // on first launch, so give it a little more time than the plain
            // flavor's 60 second window.
            boolean ok = ServerManager.waitUntilReady(BuildConfig.KEEP_ALIVE ? 180_000L : 60_000L);
            runOnUiThread(() -> onServerReady(ok));
        }, "florrio-start");
        startupThread.start();
    }

    private void onServerReady(boolean ok) {
        if (destroyed || isFinishing()) {
            return;
        }
        if (!ok) {
            showError("本地服务启动超时。");
            return;
        }
        updateLanSubtitle();
        if (BuildConfig.SERVER_ONLY) {
            shellServerReady = true;
            refreshShellStatus();
            return;
        }
        if (browserMode) {
            statusView.setText(browserModeMessage());
            statusView.setVisibility(View.VISIBLE);
            browserButton.setVisibility(View.VISIBLE);
            webView.setVisibility(View.GONE);
            return;
        }
        statusView.setVisibility(View.GONE);
        webView.setVisibility(View.VISIBLE);
        loadInitialGamePage(LOCAL_ORIGIN);
    }

    private void loadInitialGamePage(String origin) {
        if (webView == null || BuildConfig.SERVER_ONLY) {
            return;
        }
        cancelInitialLoadWatchdog();
        cancelPageReadyCheck();
        watchingInitialLoad = true;
        initialProgressSeen = false;
        initialLoadExtended = false;
        activeWebOrigin = origin;
        expectedInitialUrl = origin + "/";
        Log.i(TAG, "Loading initial page " + expectedInitialUrl
                + " (WebView Chrome/" + webViewChromeMajor + ")");
        webView.loadUrl(expectedInitialUrl);
        mainHandler.postDelayed(initialLoadWatchdog, INITIAL_LOAD_TIMEOUT_MS);
    }

    /**
     * If the first load stays completely silent (no progress), retry once via
     * the IPv4 loopback literal.  Some WebView builds resolve localhost to ::1
     * and sit on a refused/hanging IPv6 connection, while 127.0.0.1 works.
     */
    private boolean tryLoopbackFallback() {
        if (triedLoopbackIpOrigin) {
            return false;
        }
        if (expectedInitialUrl == null
                || expectedInitialUrl.startsWith(LOOPBACK_IP_ORIGIN)) {
            return false;
        }
        triedLoopbackIpOrigin = true;
        Log.w(TAG, "Initial WebView load made no progress; retrying via "
                + LOOPBACK_IP_ORIGIN);
        loadInitialGamePage(LOOPBACK_IP_ORIGIN);
        return true;
    }

    private void onInitialLoadTimeout() {
        if (BuildConfig.SERVER_ONLY || destroyed || !watchingInitialLoad
                || webView == null) {
            return;
        }
        if (!initialProgressSeen) {
            if (tryLoopbackFallback()) {
                return;
            }
            enterBrowserFallback("内置 WebView 无法加载本地页面（连接无响应）");
            return;
        }
        if (!initialLoadExtended) {
            initialLoadExtended = true;
            Log.w(TAG, "Initial WebView page is still loading; extending the wait");
            mainHandler.postDelayed(initialLoadWatchdog, EXTENDED_LOAD_TIMEOUT_MS);
            return;
        }
        enterBrowserFallback("内置 WebView 页面加载超时");
    }

    private void cancelInitialLoadWatchdog() {
        mainHandler.removeCallbacks(initialLoadWatchdog);
    }

    private void stopInitialLoadWatch() {
        watchingInitialLoad = false;
        cancelInitialLoadWatchdog();
        cancelPageReadyCheck();
    }

    private void schedulePageReadyCheck() {
        if (BuildConfig.SERVER_ONLY || webView == null || browserFallbackRequested) {
            return;
        }
        cancelPageReadyCheck();
        pageCheckActive = true;
        pageCheckStartedAt = SystemClock.uptimeMillis();
        mainHandler.postDelayed(pageCheckRunnable, 500L);
    }

    private void cancelPageReadyCheck() {
        pageCheckActive = false;
        mainHandler.removeCallbacks(pageCheckRunnable);
    }

    private void pollPageReady() {
        if (BuildConfig.SERVER_ONLY || !pageCheckActive || browserFallbackRequested
                || webView == null) {
            return;
        }
        webView.evaluateJavascript(PAGE_READY_PROBE, value -> {
            if (!pageCheckActive || browserFallbackRequested || webView == null) {
                return;
            }
            String text = value == null ? "" : value;
            if (text.contains("READY")) {
                pageCheckActive = false;
                Log.i(TAG, "Game page reported ready in the embedded WebView");
                return;
            }
            if (text.contains("ERROR:")) {
                pageCheckActive = false;
                String reason = text.replace("\\n", " ").replace("\"", "").trim();
                if (reason.length() > 160) {
                    reason = reason.substring(0, 160) + "…";
                }
                enterBrowserFallback("客户端初始化失败：" + reason);
                return;
            }
            long elapsed = SystemClock.uptimeMillis() - pageCheckStartedAt;
            if (elapsed >= PAGE_READY_TIMEOUT_MS) {
                pageCheckActive = false;
                enterBrowserFallback("游戏页面未在 "
                        + (PAGE_READY_TIMEOUT_MS / 1000) + " 秒内完成加载");
                return;
            }
            mainHandler.postDelayed(pageCheckRunnable, 2000L);
        });
    }

    private void enterBrowserFallback(String reason) {
        if (BuildConfig.SERVER_ONLY) {
            showError(reason);
            return;
        }
        if (browserFallbackRequested) {
            return;
        }
        browserFallbackRequested = true;
        browserFallbackReason = reason == null ? "" : reason;
        stopInitialLoadWatch();
        browserMode = true;
        Log.w(TAG, "Embedded WebView failed (" + browserFallbackReason
                + "); switching to the system browser");
        if (webView != null) {
            webView.stopLoading();
            webView.setVisibility(View.GONE);
        }
        if (statusView != null) {
            statusView.setText(browserModeMessage());
            statusView.setVisibility(View.VISIBLE);
        }
        if (browserButton != null) {
            browserButton.setVisibility(View.VISIBLE);
        }
        invalidateOptionsMenu();
        Toast.makeText(this, "内置 WebView 无法正常加载，已改用系统浏览器",
                Toast.LENGTH_LONG).show();
        openInBrowser("/");
    }

    private void refreshShellStatus() {
        if (!BuildConfig.SERVER_ONLY || statusView == null) {
            return;
        }
        updateLanSubtitle();
        statusView.setText(shellReadyMessage());
        statusView.setVisibility(View.VISIBLE);
        if (browserButton != null) {
            browserButton.setVisibility(View.VISIBLE);
        }
        if (webView != null) {
            webView.setVisibility(View.GONE);
        }
    }

    private String shellReadyMessage() {
        StringBuilder text = new StringBuilder();
        text.append("Florrio World 代理壳正在运行（端口 ")
                .append(ServerManager.PORT).append("）。\n\n");
        text.append("VPN：").append(AppSettings.shellVpnActive(this)
                ? "已连接（系统 VPN 正在保持后台运行）"
                : "未连接（系统可能会回收后台服务；请用右上角菜单「重新授权 VPN」）")
                .append("\n\n");
        text.append("本机浏览器：").append(LOCAL_ORIGIN).append("/\n");
        if (AppSettings.lanEnabled(this)) {
            List<String> urls = localUrls();
            if (urls.isEmpty()) {
                text.append("局域网访问已开启，但未检测到 IPv4 地址。\n");
            } else {
                text.append("局域网浏览器：\n");
                for (String url : urls) {
                    text.append(url).append('\n');
                }
            }
        } else {
            text.append("局域网访问未开启，可在右上角菜单「联机与账号设置」中开启。\n");
        }
        text.append("\n这是代理壳（VPN）构建：与游戏 APK 使用同一个包名，安装它会替换游戏 APK，"
                + "但会保留存档和账号。\n");
        text.append("本构建不含 WebView，请用系统浏览器打开上面的地址游玩。\n");
        text.append("关闭此页面不会停止服务；可在通知栏点「停止」。\n");
        return text.toString();
    }

    private void showError(String message) {
        Log.e(TAG, message + " " + ServerManager.getLastError());
        if (statusView == null) {
            return;
        }
        String details = ServerManager.getLastError();
        StringBuilder text = new StringBuilder();
        text.append(message).append('\n');
        text.append("请使用 adb logcat -s FlorrioWorld 查看日志，或通过右上角菜单刷新/打开浏览器页面。");
        if (details != null && !details.isEmpty()) {
            text.append("\n\n").append(details);
        }
        statusView.setText(text.toString());
        statusView.setVisibility(View.VISIBLE);
        if (webView != null) {
            webView.setVisibility(View.GONE);
        }
    }

    private void startKeepAliveService(String action) {
        Intent intent = new Intent(this, KeepAliveService.class);
        if (action != null) {
            intent.setAction(action);
        }
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
                startForegroundService(intent);
            } else {
                startService(intent);
            }
        } catch (RuntimeException error) {
            Log.e(TAG, "Could not start the keep-alive service", error);
            // Fall back to starting the server in this process so that the
            // game still launches on ROMs that reject foreground services.
            fallbackServerStarted = true;
            new Thread(() -> ServerManager.ensureStarted(getApplicationContext()),
                    "florrio-fallback-start").start();
        }
    }

    private void startShellServiceWithVpnConsent() {
        if (vpnPromptPending || vpnPromptDenied) {
            return;
        }
        Intent consent = VpnService.prepare(this);
        if (consent == null) {
            startLocalServer();
            requestNotificationPermission();
            startKeepAliveService(null);
            return;
        }
        vpnPromptPending = true;
        try {
            startActivityForResult(consent, VPN_PERMISSION_REQUEST);
        } catch (RuntimeException error) {
            vpnPromptPending = false;
            Log.e(TAG, "Could not request the VPN permission", error);
            showError("无法请求 VPN 权限。");
        }
    }

    @Override
    protected void onActivityResult(int requestCode, int resultCode, Intent data) {
        super.onActivityResult(requestCode, resultCode, data);
        if (requestCode != VPN_PERMISSION_REQUEST) {
            return;
        }
        vpnPromptPending = false;
        if (resultCode == RESULT_OK) {
            vpnPromptDenied = false;
            startLocalServer();
            requestNotificationPermission();
            startKeepAliveService(null);
        } else {
            vpnPromptDenied = true;
            showError("需要授予 VPN 权限，代理壳才能使用系统 VPN 保持后台运行。\n"
                    + "可通过右上角菜单「重新授权 VPN」重试。");
        }
    }

    private void requestNotificationPermission() {
        if (Build.VERSION.SDK_INT >= 33
                && checkSelfPermission(android.Manifest.permission.POST_NOTIFICATIONS)
                != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{android.Manifest.permission.POST_NOTIFICATIONS},
                    NOTIFICATION_PERMISSION_REQUEST);
        }
    }

    private void openLocalPage(String path) {
        if (browserMode) {
            openInBrowser(path);
            return;
        }
        if (webView == null) {
            return;
        }
        if (statusView != null) {
            statusView.setVisibility(View.GONE);
        }
        webView.setVisibility(View.VISIBLE);
        webView.loadUrl(activeWebOrigin + path);
    }

    private void openInBrowser(String path) {
        try {
            startActivity(new Intent(Intent.ACTION_VIEW,
                    Uri.parse(LOCAL_ORIGIN + path)));
        } catch (RuntimeException error) {
            Log.w(TAG, "No browser available", error);
            Toast.makeText(this, "无法打开浏览器", Toast.LENGTH_SHORT).show();
        }
    }

    private void showSettingsDialog() {
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        int padding = dp(20);
        layout.setPadding(padding, dp(8), padding, 0);

        CheckBox lanBox = new CheckBox(this);
        lanBox.setText("允许局域网访问（监听 0.0.0.0）");
        lanBox.setChecked(AppSettings.lanEnabled(this));
        layout.addView(lanBox);

        CheckBox adminBox = new CheckBox(this);
        adminBox.setText("本机（App/浏览器）注册的账号默认成为管理员");
        adminBox.setChecked(AppSettings.appAdminEnabled(this));
        layout.addView(adminBox);

        TextView info = new TextView(this);
        info.setTextSize(TypedValue.COMPLEX_UNIT_SP, 13);
        info.setPadding(0, dp(12), 0, 0);
        info.setText(lanInfoText());
        layout.addView(info);

        new AlertDialog.Builder(this)
                .setTitle("联机与账号设置")
                .setView(layout)
                .setPositiveButton("应用并重启服务",
                        (DialogInterface.OnClickListener) (dialog, which) ->
                                applySettings(lanBox.isChecked(), adminBox.isChecked()))
                .setNegativeButton("取消", null)
                .setNeutralButton("复制地址",
                        (DialogInterface.OnClickListener) (dialog, which) ->
                                copyLanAddress())
                .show();
    }

    private String lanInfoText() {
        List<String> urls = localUrls();
        StringBuilder text = new StringBuilder();
        if (urls.isEmpty()) {
            text.append("未检测到局域网 IPv4 地址，请先连接 Wi-Fi。");
        } else {
            text.append("局域网访问地址：\n");
            for (String url : urls) {
                text.append(url).append('\n');
            }
        }
        text.append("\n其他玩家在同一 Wi-Fi 下用浏览器打开上面的地址即可注册和游玩。\n");
        text.append("开启后请只在可信网络中保留此设置。\n");
        text.append("应用设置会重启本地服务并刷新当前页面。\n");
        if (BuildConfig.SERVER_ONLY) {
            text.append("代理壳（VPN）模式：服务器由本 App 独立运行，不依赖系统 WebView。\n");
            text.append("VPN：").append(AppSettings.shellVpnActive(this)
                    ? "已连接" : "未连接").append("。\n");
        } else {
            text.append("系统 WebView：Chrome/").append(webViewChromeMajor);
            if (browserFallbackRequested) {
                text.append("（内置 WebView 加载失败，已改用系统浏览器）");
            } else if (browserMode) {
                text.append("（低于 Chrome/").append(MIN_EMBEDDED_CHROME)
                        .append("，使用系统浏览器）");
            } else {
                text.append("（可用于内置 WebView）");
            }
        }
        return text.toString();
    }

    private void copyLanAddress() {
        List<String> urls = localUrls();
        if (urls.isEmpty()) {
            Toast.makeText(this, "未检测到局域网地址", Toast.LENGTH_SHORT).show();
            return;
        }
        ClipboardManager clipboard = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        if (clipboard == null) {
            return;
        }
        clipboard.setPrimaryClip(ClipData.newPlainText("Florrio World LAN", urls.get(0)));
        Toast.makeText(this, "已复制局域网地址", Toast.LENGTH_SHORT).show();
    }

    private void applySettings(boolean lanEnabled, boolean appAdminEnabled) {
        AppSettings.setLanEnabled(this, lanEnabled);
        AppSettings.setAppAdminEnabled(this, appAdminEnabled);
        updateLanSubtitle();
        if (BuildConfig.KEEP_ALIVE) {
            startKeepAliveService(KeepAliveService.ACTION_RESTART);
        } else {
            new Thread(() -> ServerManager.restartServer(getApplicationContext()),
                    "florrio-settings-restart").start();
        }
        waitForServerRestart();
    }

    private void waitForServerRestart() {
        Thread waiter = new Thread(() -> {
            // Wait for the old server to go away before waiting for the new
            // one.  This is normally a short window.
            long deadline = System.currentTimeMillis() + 15000L;
            while (System.currentTimeMillis() < deadline && ServerManager.isServerHealthy()) {
                try {
                    Thread.sleep(200L);
                } catch (InterruptedException interrupted) {
                    Thread.currentThread().interrupt();
                    return;
                }
            }
            boolean ready = ServerManager.waitUntilReady(60000L);
            runOnUiThread(() -> {
                if (destroyed) {
                    return;
                }
                if (ready) {
                    updateLanSubtitle();
                    if (BuildConfig.SERVER_ONLY) {
                        refreshShellStatus();
                    } else if (!browserMode && webView != null) {
                        webView.reload();
                    }
                    Toast.makeText(this, "设置已应用", Toast.LENGTH_SHORT).show();
                } else {
                    showError("服务重启后仍未就绪。");
                }
            });
        }, "florrio-settings-wait");
        waiter.setDaemon(true);
        waiter.start();
    }

    private void updateLanSubtitle() {
        ActionBar actionBar = getActionBar();
        if (actionBar == null) {
            return;
        }
        if (!AppSettings.lanEnabled(this)) {
            actionBar.setSubtitle("仅本机");
            return;
        }
        List<String> urls = localUrls();
        if (urls.isEmpty()) {
            actionBar.setSubtitle("局域网已开启（未检测到 IPv4 地址）");
        } else {
            actionBar.setSubtitle("局域网 " + urls.get(0));
        }
    }

    private List<String> localUrls() {
        List<String> preferred = new ArrayList<>();
        List<String> others = new ArrayList<>();
        try {
            for (NetworkInterface network : Collections.list(NetworkInterface.getNetworkInterfaces())) {
                if (!network.isUp() || network.isLoopback() || isCarrierOrTunnel(network.getName())) {
                    continue;
                }
                for (InetAddress address : Collections.list(network.getInetAddresses())) {
                    if (!(address instanceof Inet4Address)) {
                        continue;
                    }
                    if (address.isLoopbackAddress() || address.isLinkLocalAddress()) {
                        continue;
                    }
                    String url = "http://" + address.getHostAddress() + ":" + ServerManager.PORT + "/";
                    if (address.isSiteLocalAddress()) {
                        if (!preferred.contains(url)) {
                            preferred.add(url);
                        }
                    } else if (!others.contains(url)) {
                        others.add(url);
                    }
                }
            }
        } catch (Exception error) {
            Log.w(TAG, "Unable to enumerate LAN addresses", error);
        }
        preferred.addAll(others);
        return preferred;
    }

    /**
     * Cellular (rmnet/ccmni/wwan), VPN (tun/ppp) and tunnel interfaces have
     * addresses that are not reachable by other devices on the same Wi-Fi.
     * Showing those as a LAN address is misleading, especially on phones with
     * mobile data enabled alongside Wi-Fi.
     */
    private boolean isCarrierOrTunnel(String name) {
        if (name == null) {
            return true;
        }
        return name.startsWith("rmnet") || name.startsWith("ccmni")
                || name.startsWith("pdp") || name.startsWith("wwan")
                || name.startsWith("tun") || name.startsWith("ppp")
                || name.startsWith("dummy") || name.startsWith("ifb");
    }

    private int detectWebViewChromeMajor() {
        try {
            String userAgent = WebSettings.getDefaultUserAgent(this);
            Log.i(TAG, "System WebView UA: " + userAgent);
            if (userAgent != null) {
                Matcher matcher = Pattern.compile("Chrome/(\\d+)").matcher(userAgent);
                if (matcher.find()) {
                    return Integer.parseInt(matcher.group(1));
                }
            }
        } catch (RuntimeException error) {
            Log.w(TAG, "Could not detect the system WebView version", error);
        }
        return 0;
    }

    private String browserModeMessage() {
        String version = webViewChromeMajor > 0
                ? "Chrome/" + webViewChromeMajor : "未知版本";
        if (browserFallbackRequested) {
            return "内置 WebView 无法正常显示游戏页面。\n原因："
                    + browserFallbackReason + "\n\n"
                    + "本地服务器仍在运行，已自动尝试在系统浏览器中打开 "
                    + LOCAL_ORIGIN + "/。\n"
                    + "也可以点下方按钮重新打开，或使用右上角菜单进入注册/管理页面。\n\n"
                    + "系统 WebView：" + version + "。";
        }
        return "系统 WebView 版本过旧（" + version
                + "，需要至少 Chrome/" + MIN_EMBEDDED_CHROME + "）。\n\n"
                + "原版客户端无法在当前 WebView 中初始化，管理后台也可能因为缺少 "
                + "replaceChildren 等新 API 而报错。\n"
                + "请点下方按钮，或使用右上角菜单「在浏览器中打开」进入游戏。\n\n"
                + "本地服务器已经运行；浏览器地址是 " + LOCAL_ORIGIN + "/。\n"
                + "更新 Android System WebView 后，下次启动会自动改用内置 WebView。";
    }

    @Override
    public void onBackPressed() {
        if (webView != null && webView.canGoBack()) {
            webView.goBack();
            return;
        }
        super.onBackPressed();
    }

    @Override
    protected void onDestroy() {
        destroyed = true;
        mainHandler.removeCallbacksAndMessages(null);
        if (!BuildConfig.KEEP_ALIVE || fallbackServerStarted) {
            ServerManager.stop();
        }
        if (webView != null) {
            webView.stopLoading();
            webView.loadUrl("about:blank");
            webView.destroy();
            webView = null;
        }
        super.onDestroy();
    }

    private int dp(int value) {
        return Math.round(TypedValue.applyDimension(
                TypedValue.COMPLEX_UNIT_DIP, value, getResources().getDisplayMetrics()));
    }
}
