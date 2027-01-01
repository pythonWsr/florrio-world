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
import android.net.Uri;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.Menu;
import android.view.MenuItem;
import android.view.View;
import android.view.WindowManager;
import android.webkit.ConsoleMessage;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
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
    private static final String LOCAL_ORIGIN = "http://localhost:" + ServerManager.PORT;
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

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        getWindow().setSoftInputMode(WindowManager.LayoutParams.SOFT_INPUT_ADJUST_RESIZE);

        webViewChromeMajor = detectWebViewChromeMajor();
        browserMode = webViewChromeMajor < MIN_EMBEDDED_CHROME;
        Log.i(TAG, "System WebView Chrome major=" + webViewChromeMajor
                + ", browserMode=" + browserMode);

        buildUi();
        ActionBar actionBar = getActionBar();
        if (actionBar != null) {
            actionBar.setTitle(getTitle());
        }
        updateLanSubtitle();

        if (BuildConfig.KEEP_ALIVE) {
            startKeepAliveService(null);
            requestNotificationPermission();
        }
        startLocalServer();
    }

    @Override
    protected void onResume() {
        super.onResume();
        updateLanSubtitle();
        // Returning to the app should make sure the local server is alive
        // again, even if the foreground service was recycled in the meantime.
        if (BuildConfig.KEEP_ALIVE) {
            startKeepAliveService(null);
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
            reload.setTitle(browserMode ? "打开浏览器游戏" : "刷新");
        }
        return super.onPrepareOptionsMenu(menu);
    }

    private void buildUi() {
        FrameLayout root = new FrameLayout(this);
        root.setBackgroundColor(Color.BLACK);

        webView = new WebView(this);
        webView.setBackgroundColor(Color.BLACK);
        webView.setVisibility(View.GONE);
        configureWebView();
        root.addView(webView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));

        statusView = new TextView(this);
        statusView.setTextColor(Color.WHITE);
        statusView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 16);
        statusView.setGravity(Gravity.CENTER);
        int padding = dp(24);
        statusView.setPadding(padding, padding, padding, padding);
        statusView.setText("正在启动 Florrio World…\n首次启动需要解压游戏资源，请稍候。");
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
        });
        webView.setWebViewClient(new WebViewClient() {
            @Override
            public boolean shouldOverrideUrlLoading(WebView view, WebResourceRequest request) {
                return false;
            }

            @Override
            public void onReceivedError(WebView view, WebResourceRequest request,
                                        WebResourceError error) {
                if (request != null && request.isForMainFrame()) {
                    showError("页面加载失败：" + error.getDescription());
                }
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
        if (browserMode) {
            statusView.setText(browserModeMessage());
            statusView.setVisibility(View.VISIBLE);
            browserButton.setVisibility(View.VISIBLE);
            webView.setVisibility(View.GONE);
            return;
        }
        statusView.setVisibility(View.GONE);
        webView.setVisibility(View.VISIBLE);
        webView.loadUrl(LOCAL_ORIGIN + "/");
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
        webView.loadUrl(LOCAL_ORIGIN + path);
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
        text.append("系统 WebView：Chrome/").append(webViewChromeMajor);
        if (browserMode) {
            text.append("（低于 Chrome/").append(MIN_EMBEDDED_CHROME)
                    .append("，使用系统浏览器）");
        } else {
            text.append("（可用于内置 WebView）");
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
                    if (webView != null) {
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
