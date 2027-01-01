package cn.acombcom.florr;

import android.content.Context;
import android.util.Log;

import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.nio.charset.StandardCharsets;

/**
 * Small file-backed settings shared by the Activity process and the
 * {@code :keepalive} process.  SharedPreferences is not a reliable cross-process
 * store, so the few values used by both processes are plain files under the
 * runtime directory.
 */
final class AppSettings {
    private static final String TAG = "FlorrioWorld";
    private static final String DIRECTORY = "florrio-world";
    private static final String LAN_ENABLED = "lan-enabled";
    private static final String APP_ADMIN_ENABLED = "app-admin-registrations";
    private static final String SHELL_VPN_ACTIVE = "shell-vpn-active";

    private AppSettings() {
    }

    static boolean lanEnabled(Context context) {
        return readFlag(context, LAN_ENABLED, false);
    }

    static void setLanEnabled(Context context, boolean enabled) {
        writeFlag(context, LAN_ENABLED, enabled);
    }

    static boolean appAdminEnabled(Context context) {
        return readFlag(context, APP_ADMIN_ENABLED, true);
    }

    static void setAppAdminEnabled(Context context, boolean enabled) {
        writeFlag(context, APP_ADMIN_ENABLED, enabled);
    }

    static boolean shellVpnActive(Context context) {
        return readFlag(context, SHELL_VPN_ACTIVE, false);
    }

    static void setShellVpnActive(Context context, boolean active) {
        writeFlag(context, SHELL_VPN_ACTIVE, active);
    }

    private static File settingFile(Context context, String name) {
        File directory = new File(context.getFilesDir(), DIRECTORY);
        if (!directory.isDirectory() && !directory.mkdirs() && !directory.isDirectory()) {
            Log.w(TAG, "Could not create settings directory " + directory);
        }
        return new File(directory, name);
    }

    private static boolean readFlag(Context context, String name, boolean fallback) {
        File file = settingFile(context, name);
        if (!file.isFile()) {
            return fallback;
        }
        try (FileInputStream input = new FileInputStream(file)) {
            byte[] buffer = new byte[32];
            int read = input.read(buffer);
            if (read <= 0) {
                return fallback;
            }
            String value = new String(buffer, 0, read, StandardCharsets.UTF_8).trim();
            if ("1".equals(value) || "true".equalsIgnoreCase(value)) {
                return true;
            }
            if ("0".equals(value) || "false".equalsIgnoreCase(value)) {
                return false;
            }
        } catch (IOException error) {
            Log.w(TAG, "Could not read setting " + name, error);
        }
        return fallback;
    }

    private static void writeFlag(Context context, String name, boolean enabled) {
        File file = settingFile(context, name);
        try (FileOutputStream output = new FileOutputStream(file)) {
            output.write((enabled ? "1" : "0").getBytes(StandardCharsets.UTF_8));
        } catch (IOException error) {
            Log.w(TAG, "Could not write setting " + name, error);
        }
    }
}
