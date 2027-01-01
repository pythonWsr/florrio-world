package cn.acombcom.florr;

import android.app.Notification;
import android.app.NotificationChannel;
import android.app.NotificationManager;
import android.app.PendingIntent;
import android.app.Service;
import android.content.Context;
import android.content.Intent;
import android.content.pm.ServiceInfo;
import android.graphics.drawable.Icon;
import android.os.Build;
import android.os.IBinder;
import android.os.PowerManager;
import android.util.Log;

/**
 * Foreground service + separate process ("proxy shell") for the keep-alive
 * flavor.  The node.js game server is a child of this process, not of the
 * WebView Activity process.  A persistent notification keeps Android from
 * treating the app as an ordinary cached background process.
 */
public class KeepAliveService extends Service {
    private static final String TAG = "FlorrioWorld";
    private static final String CHANNEL_ID = "florrio_keepalive";
    private static final int NOTIFICATION_ID = 8490;
    static final String ACTION_STOP = "cn.acombcom.florr.action.STOP_KEEPALIVE";
    static final String ACTION_RESTART = "cn.acombcom.florr.action.RESTART_KEEPALIVE";

    private PowerManager.WakeLock wakeLock;

    @Override
    public void onCreate() {
        super.onCreate();
        createNotificationChannel();
        acquireWakeLock();
        startInForeground();
        new Thread(() -> {
            Log.i(TAG, "KeepAliveService is preparing the local server");
            ServerManager.ensureStarted(getApplicationContext());
        }, "florrio-keepalive-start").start();
    }

    @Override
    public int onStartCommand(Intent intent, int flags, int startId) {
        if (intent != null && ACTION_STOP.equals(intent.getAction())) {
            Log.i(TAG, "Stopping keep-alive service and local server");
            ServerManager.stop();
            stopForeground(Service.STOP_FOREGROUND_REMOVE);
            stopSelf();
            return START_NOT_STICKY;
        }
        if (intent != null && ACTION_RESTART.equals(intent.getAction())) {
            // App settings changed (LAN listening / app admin registration).
            // The node monitor relaunches the process and re-reads the files.
            new Thread(() -> ServerManager.restartServer(getApplicationContext()),
                    "florrio-keepalive-restart").start();
            return START_STICKY;
        }
        // Opening the Activity also delivers a start intent.  Recover a server
        // that has given up after repeated restarts, or was stopped while the
        // Activity was in the background.
        new Thread(() -> ServerManager.ensureStarted(getApplicationContext()),
                "florrio-keepalive-ensure").start();
        return START_STICKY;
    }

    @Override
    public void onTaskRemoved(Intent rootIntent) {
        Log.i(TAG, "Task removed; the foreground service keeps the server alive");
        super.onTaskRemoved(rootIntent);
    }

    @Override
    public IBinder onBind(Intent intent) {
        return null;
    }

    @Override
    public void onDestroy() {
        releaseWakeLock();
        super.onDestroy();
    }

    private void startInForeground() {
        Notification notification = buildNotification();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
            startForeground(
                    NOTIFICATION_ID,
                    notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE);
        } else {
            startForeground(NOTIFICATION_ID, notification);
        }
    }

    private void createNotificationChannel() {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) {
            return;
        }
        NotificationManager manager =
                (NotificationManager) getSystemService(Context.NOTIFICATION_SERVICE);
        if (manager == null) {
            return;
        }
        NotificationChannel channel = new NotificationChannel(
                CHANNEL_ID,
                BuildConfig.SERVER_ONLY ? "Florrio World 代理壳后台运行" : "Florrio World 后台运行",
                NotificationManager.IMPORTANCE_LOW);
        channel.setDescription(BuildConfig.SERVER_ONLY
                ? "保持独立的 Florrio World 代理壳服务器在后台运行"
                : "保持本地 Florrio World 游戏服务器在后台运行");
        channel.setShowBadge(false);
        manager.createNotificationChannel(channel);
    }

    private Notification buildNotification() {
        Intent openIntent = new Intent(this, MainActivity.class);
        openIntent.setFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP | Intent.FLAG_ACTIVITY_CLEAR_TOP);
        PendingIntent contentIntent = PendingIntent.getActivity(
                this,
                0,
                openIntent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        Intent stopIntent = new Intent(this, KeepAliveService.class);
        stopIntent.setAction(ACTION_STOP);
        PendingIntent stopPending = PendingIntent.getService(
                this,
                1,
                stopIntent,
                PendingIntent.FLAG_UPDATE_CURRENT | PendingIntent.FLAG_IMMUTABLE);

        Notification.Builder builder;
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.O) {
            builder = new Notification.Builder(this, CHANNEL_ID);
        } else {
            builder = new Notification.Builder(this);
        }
        builder.setSmallIcon(R.drawable.ic_stat_florrio)
                .setContentTitle(BuildConfig.SERVER_ONLY
                        ? "Florrio World 代理壳" : "Florrio World")
                .setContentText(BuildConfig.SERVER_ONLY
                        ? "代理壳服务器正在后台运行（端口 8490）"
                        : "本地游戏服务器正在后台运行")
                .setContentIntent(contentIntent)
                .setOngoing(true)
                .setShowWhen(false)
                .setCategory(Notification.CATEGORY_SERVICE)
                .addAction(new Notification.Action.Builder(
                        Icon.createWithResource(this, R.drawable.ic_stat_florrio),
                        "停止",
                        stopPending).build());
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.O) {
            builder.setPriority(Notification.PRIORITY_LOW);
        }
        return builder.build();
    }

    private void acquireWakeLock() {
        PowerManager powerManager = (PowerManager) getSystemService(Context.POWER_SERVICE);
        if (powerManager == null) {
            return;
        }
        wakeLock = powerManager.newWakeLock(
                PowerManager.PARTIAL_WAKE_LOCK, "FlorrioWorld:keepalive");
        wakeLock.setReferenceCounted(false);
        wakeLock.acquire();
    }

    private void releaseWakeLock() {
        if (wakeLock != null && wakeLock.isHeld()) {
            wakeLock.release();
        }
        wakeLock = null;
    }
}
