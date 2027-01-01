package cn.acombcom.florr;

import android.content.Context;
import android.os.Build;
import android.system.Os;
import android.util.Log;

import java.io.BufferedReader;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Map;
import java.util.concurrent.locks.ReentrantLock;

/**
 * Owns the extracted runtime and the node.js child process.
 *
 * In the plain flavor this class runs in the Activity process.  In the
 * keep-alive flavor it runs in the {@code :keepalive} service process (see
 * KeepAliveService), which lets the Activity process be killed without taking
 * the local game server down with it.
 */
final class ServerManager {
    private static final String TAG = "FlorrioWorld";
    static final int PORT = 8490;
    private static final String RUNTIME_VERSION_FILE = "runtime-version.txt";
    private static final int MAX_RESTARTS = 5;
    private static final ReentrantLock LOCK = new ReentrantLock();

    private static Context appContext;
    private static File rootDir;
    private static File nativeDir;
    private static Process process;
    private static volatile boolean stopping;
    private static volatile boolean ready;
    private static volatile String serverMode = "";
    private static volatile String lastError = "";
    private static int restartCount;

    private ServerManager() {
    }

    static String getLastError() {
        String value = lastError;
        return value == null ? "" : value;
    }

    /**
     * Mode reported by the healthy server on the fixed port: {@code app},
     * {@code shell}, or an empty string when an older server did not announce
     * itself.  The game APK uses this to show that it is talking to the
     * standalone proxy-shell APK instead of its own server.
     */
    static String getServerMode() {
        String value = serverMode;
        return value == null ? "" : value;
    }

    static void ensureStarted(Context context) {
        ensureStarted(context.getApplicationContext(), true);
    }

    private static void ensureStarted(Context app, boolean resetAttempts) {
        LOCK.lock();
        try {
            if (process != null && isAlive(process)) {
                return;
            }
            stopping = false;
            if (resetAttempts) {
                restartCount = 0;
            }
            ready = false;
            lastError = "";
            if (isServerHealthy()) {
                String mode = getServerMode();
                if (!BuildConfig.SERVER_ONLY || mode.equals("shell")) {
                    // A server from a previous process, the keep-alive service
                    // or the standalone proxy shell is already answering.
                    // Starting a second node would only fail to bind the port.
                    ready = true;
                    Log.i(TAG, "Using the existing local server (mode="
                            + (mode.isEmpty() ? "unknown" : mode) + ")");
                    return;
                }
                // The proxy shell is meant to own the server.  Do not pretend
                // that an unrelated server on port 8490 belongs to it.
                lastError = "端口 " + PORT + " 已被另一个 Florrio 服务器占用"
                        + "（mode=" + (mode.isEmpty() ? "unknown" : mode)
                        + "）。请先停止游戏 App 的本地服务，再启动代理壳。";
                Log.w(TAG, lastError);
                return;
            }
            try {
                prepare(app);
                if (stopping) {
                    Log.i(TAG, "Server start cancelled before node was launched");
                    return;
                }
                start(app);
                if (stopping) {
                    terminateProcessLocked();
                }
            } catch (Throwable error) {
                lastError = error.toString();
                Log.e(TAG, "Unable to start the local server", error);
            }
        } finally {
            LOCK.unlock();
        }
    }

    static void stop() {
        stopping = true;
        ready = false;
        if (LOCK.tryLock()) {
            try {
                terminateProcessLocked();
            } finally {
                LOCK.unlock();
            }
            return;
        }
        // The starter thread is still extracting assets.  Do not block the
        // main thread (which would risk an ANR); let the starter notice
        // `stopping`, and clean up as soon as it releases the lock.
        Thread killer = new Thread(() -> {
            LOCK.lock();
            try {
                terminateProcessLocked();
            } finally {
                LOCK.unlock();
            }
        }, "florrio-stop");
        killer.setDaemon(true);
        killer.start();
    }

    private static void terminateProcessLocked() {
        Process current = process;
        process = null;
        ready = false;
        if (current != null) {
            current.destroy();
        }
    }

    /**
     * Restart the node server so that changed on-disk settings (LAN listening
     * and app-registration admin) take effect.  The node monitor performs the
     * actual relaunch, which reads the settings again.
     */
    static void restartServer(Context context) {
        Context app = context.getApplicationContext();
        Process current;
        LOCK.lock();
        try {
            restartCount = 0;
            stopping = false;
            ready = false;
            current = process;
            if (current != null) {
                current.destroy();
            }
        } finally {
            LOCK.unlock();
        }
        if (current == null) {
            ensureStarted(app);
        }
    }

    /**
     * Poll 127.0.0.1:8490 until serve.mjs answers or the timeout expires.
     * Kept independent from the node process object so that the Activity can
     * wait for a server that is owned by the :keepalive service process.
     */
    static boolean waitUntilReady(long timeoutMillis) {
        long deadline = System.currentTimeMillis() + timeoutMillis;
        while (System.currentTimeMillis() < deadline) {
            if (isServerHealthy()) {
                ready = true;
                return true;
            }
            try {
                Thread.sleep(300L);
            } catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
                return false;
            }
        }
        return false;
    }

    static boolean isServerHealthy() {
        HttpURLConnection connection = null;
        try {
            URL url = new URL("http://127.0.0.1:" + PORT + "/world/health");
            connection = (HttpURLConnection) url.openConnection();
            connection.setConnectTimeout(1000);
            connection.setReadTimeout(1000);
            connection.setUseCaches(false);
            connection.setInstanceFollowRedirects(false);
            connection.setRequestProperty("Accept-Encoding", "identity");
            boolean healthy = connection.getResponseCode() == HttpURLConnection.HTTP_OK;
            if (healthy) {
                String mode = connection.getHeaderField("X-Florrio-Server-Mode");
                serverMode = mode == null ? "" : mode.trim();
            } else {
                serverMode = "";
            }
            return healthy;
        } catch (IOException error) {
            serverMode = "";
            return false;
        } finally {
            if (connection != null) {
                connection.disconnect();
            }
        }
    }

    private static void prepare(Context app) throws IOException {
        appContext = app;
        File filesDir = app.getFilesDir();
        rootDir = new File(filesDir, "florrio-world");
        nativeDir = new File(app.getApplicationInfo().nativeLibraryDir);
        ensureDirectory(rootDir);
        ensureDirectory(new File(filesDir, "tmp"));

        String wantedVersion = readAssetText(app, "runtime/" + RUNTIME_VERSION_FILE);
        File marker = new File(rootDir, RUNTIME_VERSION_FILE);
        String installedVersion = readText(marker);
        boolean copyAll = !wantedVersion.equals(installedVersion);
        if (!copyAll && !runtimeLooksComplete()) {
            copyAll = true;
        }
        if (copyAll) {
            Log.i(TAG, "Extracting runtime assets into " + rootDir
                    + " (first launch or new asset version)");
            long started = System.currentTimeMillis();
            copyAssetTree(app, "runtime", rootDir, "");
            writeText(marker, wantedVersion);
            Log.i(TAG, "Runtime assets extracted in "
                    + (System.currentTimeMillis() - started) + " ms");
        }

        ensureDirectory(new File(rootDir, "data/local"));
        ensureDirectory(new File(rootDir, "build/world/native"));
        ensureDirectory(new File(app.getFilesDir(), "tmp"));
        installWorldHost();
    }

    private static boolean runtimeLooksComplete() {
        String[] required = {
                "tools/client/serve.mjs",
                "tools/protocol/spec.mjs",
                "tests/browser/network-fixture.mjs",
                "reference/client-manifest.json",
                "data/client.json",
                "package.json",
                "web/index.html",
        };
        for (String relative : required) {
            if (!new File(rootDir, relative).isFile()) {
                Log.w(TAG, "Runtime is missing " + relative + "; re-extracting");
                return false;
            }
        }
        return true;
    }

    private static void installWorldHost() throws IOException {
        File host = new File(nativeDir, "libworld_host.so");
        File node = new File(nativeDir, "libnode.so");
        if (!host.isFile()) {
            throw new IOException("Missing native library: " + host);
        }
        if (!node.isFile()) {
            throw new IOException("Missing native library: " + node);
        }
        // The package manager extracts native libraries as 0555/0755, but try
        // to make sure they are executable on ROMs with unusual permissions.
        host.setExecutable(true, false);
        node.setExecutable(true, false);

        File link = new File(rootDir, "build/world/native/world_host");
        ensureDirectory(link.getParentFile());
        // File.delete() removes the symlink itself, including dangling links.
        link.delete();
        try {
            Os.symlink(host.getAbsolutePath(), link.getAbsolutePath());
            Log.i(TAG, "world_host is a symlink to " + host);
            return;
        } catch (Throwable error) {
            Log.w(TAG, "Could not create world_host symlink; copying instead", error);
        }
        try (InputStream input = new FileInputStream(host);
             OutputStream output = new FileOutputStream(link)) {
            copyStream(input, output);
        }
        if (!link.setExecutable(true, false)) {
            Log.w(TAG, "Could not mark " + link + " executable");
        }
        Log.i(TAG, "world_host copied to " + link);
    }

    private static void start(Context app) throws IOException {
        if (appContext == null) {
            throw new IOException("ServerManager was not prepared");
        }
        File node = new File(nativeDir, "libnode.so");
        boolean lan = AppSettings.lanEnabled(app);
        String host = lan ? "0.0.0.0" : "127.0.0.1";
        List<String> command = new ArrayList<>();
        command.add(node.getAbsolutePath());
        command.add("tools/client/serve.mjs");
        command.add("--host");
        command.add(host);
        command.add("--port");
        command.add(String.valueOf(PORT));

        ProcessBuilder builder = new ProcessBuilder(command);
        builder.directory(rootDir);
        Map<String, String> environment = builder.environment();
        // Do not let an app-process preload (if any) leak into the Termux
        // Node runtime.  Its libraries are loaded from nativeLibraryDir.
        environment.remove("LD_PRELOAD");
        environment.put("LD_LIBRARY_PATH", nativeDir.getAbsolutePath());
        environment.put("HOME", app.getFilesDir().getAbsolutePath());
        environment.put("TMPDIR", new File(app.getFilesDir(), "tmp").getAbsolutePath());
        environment.put("WORLD_PREVIEW_HOST", host);
        environment.put("WORLD_PREVIEW_PORT", String.valueOf(PORT));
        environment.put("FLORRIO_APP_SERVER_MODE",
                BuildConfig.SERVER_ONLY ? "shell" : "app");
        environment.put(
                "PATH",
                "/product/bin:/apex/com.android.runtime/bin:"
                        + "/apex/com.android.art/bin:/system/bin:/system/xbin:"
                        + "/odm/bin:/vendor/bin:/vendor/xbin");
        File certificates = new File(rootDir, "etc/tls/cert.pem");
        if (certificates.isFile()) {
            environment.put("SSL_CERT_FILE", certificates.getAbsolutePath());
            environment.put("SSL_CERT_DIR", certificates.getParentFile().getAbsolutePath());
        }
        // Node's OpenSSL was built with Termux's /data/data/com.termux prefix
        // as the default config directory.  That path is not readable from
        // this app, and OpenSSL treats a failed default config load as fatal
        // (Node exits 13).  Point it at the bundle copied from the APK.
        File opensslConfig = new File(rootDir, "etc/tls/openssl.cnf");
        if (opensslConfig.isFile()) {
            environment.put("OPENSSL_CONF", opensslConfig.getAbsolutePath());
        }
        // The APK can opt in to granting administrator rights to accounts
        // registered from its own WebView (loopback).  serve.mjs marks those
        // requests with a trusted header; world_host only honours it when this
        // flag is present.
        if (AppSettings.appAdminEnabled(app)) {
            environment.put("FLORRIO_APP_ADMIN_REGISTRATIONS", "1");
        } else {
            environment.remove("FLORRIO_APP_ADMIN_REGISTRATIONS");
        }
        builder.redirectErrorStream(true);

        Process launched = builder.start();
        process = launched;
        ready = false;
        Log.i(TAG, "Started node: " + node + " tools/client/serve.mjs");
        startLogReader(launched);
        startMonitor(launched, app);
        startHealthMonitor(launched);
    }

    private static void startLogReader(final Process launched) {
        Thread reader = new Thread(() -> {
            try (BufferedReader buffered = new BufferedReader(
                    new InputStreamReader(launched.getInputStream(), StandardCharsets.UTF_8))) {
                String line;
                while ((line = buffered.readLine()) != null) {
                    Log.i(TAG, "[serve] " + line);
                }
            } catch (IOException error) {
                Log.w(TAG, "node output reader stopped", error);
            }
        }, "florrio-node-log");
        reader.setDaemon(true);
        reader.start();
    }

    private static void startMonitor(final Process launched, final Context app) {
        Thread monitor = new Thread(() -> {
            int exitCode;
            try {
                exitCode = launched.waitFor();
            } catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
                return;
            }
            Log.i(TAG, "node exited with code " + exitCode);
            boolean shouldRestart = false;
            LOCK.lock();
            try {
                if (process == launched) {
                    process = null;
                    ready = false;
                }
                if (!stopping) {
                    if (restartCount < MAX_RESTARTS) {
                        restartCount++;
                        shouldRestart = true;
                    } else {
                        lastError = "node exited too many times (code " + exitCode + ")";
                        Log.e(TAG, lastError);
                    }
                }
            } finally {
                LOCK.unlock();
            }
            if (!shouldRestart) {
                return;
            }
            try {
                Thread.sleep(2000L);
            } catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
                return;
            }
            // Node handles SIGTERM by closing the listener gracefully.  Give
            // the old listener time to disappear so that ensureStarted() does
            // not mistake it for an external server and skip launching the
            // replacement.
            long listenerDeadline = System.currentTimeMillis() + 10000L;
            while (!stopping && System.currentTimeMillis() < listenerDeadline
                    && isServerHealthy()) {
                try {
                    Thread.sleep(200L);
                } catch (InterruptedException interrupted) {
                    Thread.currentThread().interrupt();
                    return;
                }
            }
            if (!stopping) {
                ensureStarted(app, false);
            }
        }, "florrio-node-monitor");
        monitor.setDaemon(true);
        monitor.start();
    }

    private static void startHealthMonitor(final Process launched) {
        Thread monitor = new Thread(() -> {
            try {
                // Give the node server and world_host time to become ready.
                Thread.sleep(15000L);
            } catch (InterruptedException interrupted) {
                Thread.currentThread().interrupt();
                return;
            }
            int failures = 0;
            long healthySince = 0L;
            while (!stopping && isCurrentProcess(launched)) {
                if (isServerHealthy()) {
                    failures = 0;
                    long now = System.currentTimeMillis();
                    if (healthySince == 0L) {
                        healthySince = now;
                    } else if (now - healthySince >= 60000L) {
                        resetRestartCount();
                    }
                } else {
                    healthySince = 0L;
                    failures++;
                    if (failures >= 3) {
                        if (requestNodeRestart(launched)) {
                            return;
                        }
                        failures = 0;
                    }
                }
                try {
                    Thread.sleep(5000L);
                } catch (InterruptedException interrupted) {
                    Thread.currentThread().interrupt();
                    return;
                }
            }
        }, "florrio-health");
        monitor.setDaemon(true);
        monitor.start();
    }

    private static boolean isCurrentProcess(Process candidate) {
        LOCK.lock();
        try {
            return process == candidate;
        } finally {
            LOCK.unlock();
        }
    }

    private static boolean requestNodeRestart(Process launched) {
        LOCK.lock();
        try {
            if (process != launched || stopping || !isAlive(launched)) {
                return false;
            }
            Log.w(TAG, "Backend health check failed; restarting node");
            ready = false;
            launched.destroy();
            return true;
        } finally {
            LOCK.unlock();
        }
    }

    private static void resetRestartCount() {
        LOCK.lock();
        try {
            restartCount = 0;
        } finally {
            LOCK.unlock();
        }
    }

    private static boolean isAlive(Process candidate) {
        try {
            candidate.exitValue();
            return false;
        } catch (IllegalThreadStateException running) {
            return true;
        }
    }

    private static void copyAssetTree(Context app, String assetPath, File destination,
                                      String relativePath) throws IOException {
        String[] children = app.getAssets().list(assetPath);
        if (children == null || children.length == 0) {
            if (isUserDataPath(relativePath)) {
                return;
            }
            InputStream opened;
            try {
                opened = app.getAssets().open(assetPath);
            } catch (IOException notAFile) {
                // An empty directory in the asset tree.
                destination.mkdirs();
                return;
            }
            File parent = destination.getParentFile();
            if (parent != null) {
                parent.mkdirs();
            }
            try (InputStream input = opened;
                 OutputStream output = new FileOutputStream(destination)) {
                copyStream(input, output);
            }
            return;
        }
        destination.mkdirs();
        for (String child : children) {
            String childPath = relativePath.isEmpty() ? child : relativePath + "/" + child;
            if (isUserDataPath(childPath)) {
                Log.i(TAG, "Keeping existing user data at " + childPath);
                continue;
            }
            copyAssetTree(
                    app,
                    assetPath + "/" + child,
                    new File(destination, child),
                    childPath);
        }
    }

    private static boolean isUserDataPath(String relativePath) {
        return relativePath.equals("data/local") || relativePath.startsWith("data/local/");
    }

    private static String readAssetText(Context app, String assetPath) {
        try (InputStream input = app.getAssets().open(assetPath)) {
            java.io.ByteArrayOutputStream buffer = new java.io.ByteArrayOutputStream();
            InputStream source = input;
            byte[] chunk = new byte[4096];
            int read;
            while ((read = source.read(chunk)) >= 0) {
                buffer.write(chunk, 0, read);
            }
            return buffer.toString("UTF-8").trim();
        } catch (IOException missing) {
            // Fallback for builds that predate runtime-version.txt.
            return BuildConfig.VERSION_NAME + ":" + BuildConfig.VERSION_CODE;
        }
    }

    private static String readText(File file) {
        if (!file.isFile()) {
            return "";
        }
        try (InputStream input = new FileInputStream(file)) {
            java.io.ByteArrayOutputStream buffer = new java.io.ByteArrayOutputStream();
            byte[] chunk = new byte[4096];
            int read;
            while ((read = input.read(chunk)) >= 0) {
                buffer.write(chunk, 0, read);
            }
            return buffer.toString("UTF-8").trim();
        } catch (IOException error) {
            Log.w(TAG, "Could not read " + file, error);
            return "";
        }
    }

    private static void writeText(File file, String value) throws IOException {
        File parent = file.getParentFile();
        if (parent != null) {
            parent.mkdirs();
        }
        try (OutputStream output = new FileOutputStream(file)) {
            output.write(value.getBytes(StandardCharsets.UTF_8));
            output.write('\n');
        }
    }

    private static void ensureDirectory(File directory) throws IOException {
        if (directory.isDirectory()) {
            return;
        }
        if (!directory.mkdirs() && !directory.isDirectory()) {
            throw new IOException("Could not create directory " + directory);
        }
    }

    private static void copyStream(InputStream input, OutputStream output) throws IOException {
        byte[] buffer = new byte[64 * 1024];
        int read;
        while ((read = input.read(buffer)) >= 0) {
            output.write(buffer, 0, read);
        }
    }
}
