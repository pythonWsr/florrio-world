package cn.acombcom.florr;

import android.Manifest;
import android.app.Activity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.graphics.Color;
import android.os.Build;
import android.os.Bundle;
import android.util.Log;
import android.util.TypedValue;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.webkit.ConsoleMessage;
import android.webkit.WebChromeClient;
import android.webkit.WebResourceError;
import android.webkit.WebResourceRequest;
import android.webkit.WebSettings;
import android.webkit.WebView;
import android.webkit.WebViewClient;
import android.widget.FrameLayout;
import android.widget.TextView;

public class MainActivity extends Activity {
    private static final String TAG = "FlorrioWorld";
    private static final int NOTIFICATION_PERMISSION_REQUEST = 8491;

    private WebView webView;
    private TextView statusView;
    private volatile boolean destroyed;
    private Thread startupThread;
    private volatile boolean fallbackServerStarted;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);

        buildUi();

        if (BuildConfig.KEEP_ALIVE) {
            // The game server lives in the :keepalive process.  Keeping the
            // server out of this process lets the Activity be recreated or
            // killed without stopping the local service.
            startKeepAliveService();
            requestNotificationPermission();
        }

        startLocalServer();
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
        statusView.setVisibility(View.GONE);
        webView.setVisibility(View.VISIBLE);
        webView.loadUrl("http://localhost:" + ServerManager.PORT + "/");
    }

    private void showError(String message) {
        Log.e(TAG, message + " " + ServerManager.getLastError());
        if (statusView == null) {
            return;
        }
        String details = ServerManager.getLastError();
        StringBuilder text = new StringBuilder();
        text.append(message).append('\n');
        text.append("请使用 adb logcat -s FlorrioWorld 查看日志。");
        if (details != null && !details.isEmpty()) {
            text.append("\n\n").append(details);
        }
        statusView.setText(text.toString());
        statusView.setVisibility(View.VISIBLE);
        if (webView != null) {
            webView.setVisibility(View.GONE);
        }
    }

    private void startKeepAliveService() {
        Intent intent = new Intent(this, KeepAliveService.class);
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
                && checkSelfPermission(Manifest.permission.POST_NOTIFICATIONS)
                != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.POST_NOTIFICATIONS},
                    NOTIFICATION_PERMISSION_REQUEST);
        }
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
