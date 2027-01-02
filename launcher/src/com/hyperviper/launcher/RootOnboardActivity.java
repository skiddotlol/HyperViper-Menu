// SPDX-License-Identifier: GPL-3.0-or-later
package com.hyperviper.launcher;

import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.net.Uri;
import android.net.nsd.NsdManager;
import android.net.nsd.NsdServiceInfo;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.provider.Settings;
import android.text.InputFilter;
import android.text.InputType;
import android.view.Gravity;
import android.view.View;
import android.view.ViewGroup;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ScrollView;
import android.widget.TextView;

import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

import static com.hyperviper.launcher.Ui.*;

/** Walks the user through getting root via Wireless Debugging.
 *  MainActivity opens this when no root is detected. */
public final class RootOnboardActivity extends Activity {
    private static final String WADB_SERVICE_TYPE = "_adb-tls-pairing._tcp.";

    // PatriotRoot mirror on the HyperViper release page. Split by headset: Q2 needs the
    // hollywood payloads (1.23), Q3/Q3S need the eureka/panther payloads (1.19). Same
    // kernel exploit in both; only the userland payloads and the UI gate differ.
    private static final String PATRIOTROOT_URL_Q2 = "https://github.com/skiddotlol/HyperViper-Menu/releases/latest/download/PatriotRoot-1.23.apk";
    private static final String PATRIOTROOT_URL_Q3 = "https://github.com/skiddotlol/HyperViper-Menu/releases/latest/download/PatriotRoot-1.19.apk";
    private static final String PATRIOTROOT_URL_ALL = "https://github.com/skiddotlol/HyperViper-Menu/releases/latest";

    private final Handler screen = new Handler(Looper.getMainLooper());
    private final ExecutorService rootWork = Executors.newSingleThreadExecutor();
    private final Root root = new Root();

    private TextView portStatus, rootStatus;
    private EditText codeInput;
    private Light light;
    private NsdManager nsd;
    private NsdManager.DiscoveryListener listener;
    private volatile int foundPort = -1;
    private volatile String foundHost = "";
    private boolean rooted = false;
    private boolean checking = false;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        setContentView(buildScreen());
        checkRoot();
        startPortScan();
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (!rooted) checkRoot();
        if (foundPort < 0) startPortScan();
    }

    @Override
    protected void onDestroy() {
        stopPortScan();
        rootWork.shutdown();
        super.onDestroy();
    }

    // ---- UI ----

    private View buildScreen() {
        FrameLayout all = new FrameLayout(this);
        all.setBackgroundColor(0xFF0A0513);

        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.setVerticalScrollBarEnabled(false);
        all.addView(scroll, new FrameLayout.LayoutParams(FILL, FILL));

        LinearLayout body = column(this);
        body.setPadding(dp(this, 28), dp(this, 28), dp(this, 28), dp(this, 28));
        scroll.addView(body);

        // Header: title + light + status
        LinearLayout header = row(this);
        light = new Light(this);
        header.addView(light, new LinearLayout.LayoutParams(dp(this, 34), dp(this, 34)));
        LinearLayout titleCol = column(this);
        LinearLayout.LayoutParams tlp = new LinearLayout.LayoutParams(0, ViewGroup.LayoutParams.WRAP_CONTENT, 1);
        tlp.leftMargin = dp(this, 14);
        titleCol.addView(text(this, "Get Root", 30, TEXT, true));
        rootStatus = text(this, "Checking root...", 14, DIM, false);
        titleCol.addView(rootStatus);
        header.addView(titleCol, tlp);
        body.addView(header);

        // Intro
        body.addView(text(this,
                "HyperViper needs root to load into the game. Walk through the steps below — root stays until the Quest reboots, " +
                "so you'll repeat this after every restart.",
                15, DIM, false), size(this, FILL, WRAP, 14));

        // Step 1 — Install PatriotRoot (device-keyed)
        body.addView(buildPatriotRootStep(), size(this, FILL, WRAP, 18));

        // Step 2 — Turn on Wireless Debugging
        body.addView(stepCard(2, "Turn on Wireless Debugging",
                "Open Android Settings → System → Developer Options, then turn on Wireless debugging. " +
                "If Developer Options isn't visible, open Settings → About headset and tap Build number seven times.",
                "Open Developer Options", this::openDeveloperSettings), size(this, FILL, WRAP, 18));

        // Step 3 — Pair with 6-digit code
        LinearLayout step2 = cardWithTag("Step 3", "Pair with a 6-digit code");
        step2.addView(text(this,
                "In Wireless debugging, tap \"Pair device with pairing code\". Android shows an IP:PORT and a 6-digit code. " +
                "HyperViper watches the port for you — you just read the code.",
                15, TEXT, false), size(this, FILL, WRAP, 6));
        portStatus = text(this, "Port: searching\u2026", 14, AMBER, true);
        step2.addView(portStatus, size(this, FILL, WRAP, 12));

        codeInput = input(this, "6-digit code", "");
        codeInput.setInputType(InputType.TYPE_CLASS_NUMBER);
        codeInput.setFilters(new InputFilter[]{new InputFilter.LengthFilter(6)});
        codeInput.setTextSize(22);
        codeInput.setGravity(Gravity.CENTER);
        codeInput.setLetterSpacing(0.25f);
        step2.addView(codeInput, size(this, FILL, WRAP, 6));

        LinearLayout codeRow = row(this);
        codeRow.addView(button(this, "Copy Code", this::copyCode));
        TextView rescan = button(this, "Rescan Port", () -> {
            foundPort = -1;
            portStatus.setText("Port: searching\u2026");
            portStatus.setTextColor(AMBER);
            startPortScan();
        });
        LinearLayout.LayoutParams rsp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        rsp.leftMargin = dp(this, 10);
        codeRow.addView(rescan, rsp);
        step2.addView(codeRow, size(this, FILL, WRAP, 12));
        body.addView(step2, size(this, FILL, WRAP, 18));

        // Step 4 — Finish root, come back
        LinearLayout step3 = cardWithTag("Step 4", "Finish root, then come back");
        step3.addView(text(this,
                "Run your root method with the pairing code above. When it reports root is live, come back and press Check Root. " +
                "The light goes green and Launch HyperViper lights up.",
                15, TEXT, false), size(this, FILL, WRAP, 6));
        LinearLayout buttons = row(this);
        buttons.addView(button(this, "Check Root Now", this::checkRoot));
        TextView go = button(this, "Launch HyperViper", this::launchMain);
        LinearLayout.LayoutParams glp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        glp.leftMargin = dp(this, 10);
        buttons.addView(go, glp);
        step3.addView(buttons, size(this, FILL, WRAP, 12));
        body.addView(step3, size(this, FILL, WRAP, 18));

        return all;
    }

    private LinearLayout stepCard(int n, String title, String bodyText, String actionLabel, Runnable action) {
        LinearLayout c = cardWithTag("Step " + n, title);
        c.addView(text(this, bodyText, 15, TEXT, false), size(this, FILL, WRAP, 6));
        c.addView(button(this, actionLabel, action), size(this, FILL, WRAP, 12));
        return c;
    }

    private LinearLayout buildPatriotRootStep() {
        LinearLayout c = cardWithTag("Step 1", "Install PatriotRoot");
        String device = Build.DEVICE == null ? "" : Build.DEVICE.toLowerCase();
        String model = Build.MODEL == null ? "" : Build.MODEL;
        String headsetLabel;
        String downloadUrl;
        String downloadLabel;
        String note;
        switch (device) {
            case "eureka":
                headsetLabel = "Quest 3 (eureka)";
                downloadUrl = PATRIOTROOT_URL_Q3;
                downloadLabel = "Download PatriotRoot 1.19 (Q3)";
                note = "PatriotRoot 1.19 is the Q3/Q3S build. It refuses Q2 by design.";
                break;
            case "panther":
                headsetLabel = "Quest 3S (panther)";
                downloadUrl = PATRIOTROOT_URL_Q3;
                downloadLabel = "Download PatriotRoot 1.19 (Q3S)";
                note = "PatriotRoot 1.19 is the Q3/Q3S build. It refuses Q2 by design.";
                break;
            case "hollywood":
                headsetLabel = "Quest 2 (hollywood)";
                downloadUrl = PATRIOTROOT_URL_Q2;
                downloadLabel = "Download PatriotRoot 1.23 (Q2)";
                note = "PatriotRoot 1.23 is the Q2 build, pinned to kernel 4.19.325 on build 52371960032600150.";
                break;
            default:
                headsetLabel = "Unknown headset" + (model.isEmpty() ? "" : " (" + model + ")");
                downloadUrl = PATRIOTROOT_URL_ALL;
                downloadLabel = "Open PatriotRoot Releases";
                note = "Couldn't read the headset codename (got \"" + device + "\"). Grab the build that matches your Quest.";
                break;
        }
        c.addView(text(this, "Detected: " + headsetLabel, 14, PURPLE, true), size(this, FILL, WRAP, 6));
        c.addView(text(this,
                "PatriotRoot takes root through a kernel exploit. Install the APK that matches this headset, open it, " +
                "then come back here for the pairing step.",
                15, TEXT, false), size(this, FILL, WRAP, 6));
        c.addView(text(this, note, 13, DIM, false), size(this, FILL, WRAP, 10));
        c.addView(button(this, downloadLabel, () -> openUrl(downloadUrl)), size(this, FILL, WRAP, 12));
        return c;
    }

    private void openUrl(String url) {
        try {
            Intent i = new Intent(Intent.ACTION_VIEW, Uri.parse(url));
            i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(i);
        } catch (Exception e) {
            rootStatus.setText("Couldn't open browser — copy this URL: " + url);
            ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            if (cm != null) cm.setPrimaryClip(ClipData.newPlainText("patriotroot url", url));
        }
    }

    private LinearLayout cardWithTag(String tag, String title) {
        LinearLayout c = card(this);
        LinearLayout titleRow = row(this);
        TextView tagView = text(this, tag, 11, PURPLE, true);
        tagView.setPadding(dp(this, 10), dp(this, 4), dp(this, 10), dp(this, 4));
        tagView.setBackground(box(this, 8, OFF_DEEP));
        titleRow.addView(tagView);
        TextView titleView = text(this, title, 18, TEXT, true);
        LinearLayout.LayoutParams tvp = new LinearLayout.LayoutParams(ViewGroup.LayoutParams.WRAP_CONTENT, ViewGroup.LayoutParams.WRAP_CONTENT);
        tvp.leftMargin = dp(this, 10);
        titleRow.addView(titleView, tvp);
        c.addView(titleRow);
        return c;
    }

    // ---- actions ----

    private void openDeveloperSettings() {
        Intent[] tries = {
                new Intent(Settings.ACTION_APPLICATION_DEVELOPMENT_SETTINGS),
                new Intent("android.settings.DEVELOPMENT_SETTINGS"),
                new Intent(Settings.ACTION_DEVICE_INFO_SETTINGS),
                new Intent(Settings.ACTION_SETTINGS),
        };
        for (Intent i : tries) {
            try {
                i.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
                startActivity(i);
                return;
            } catch (Exception ignored) {}
        }
        rootStatus.setText("Couldn't open Settings — open it by hand.");
    }

    private void copyCode() {
        String code = codeInput.getText().toString().trim();
        if (code.isEmpty()) {
            rootStatus.setText("Enter the 6-digit code first.");
            return;
        }
        ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
        if (cm != null) {
            cm.setPrimaryClip(ClipData.newPlainText("pairing code", code));
            rootStatus.setText("Code copied to clipboard.");
        }
    }

    private void launchMain() {
        if (!rooted) { rootStatus.setText("Root isn't live yet — finish step 3 first."); return; }
        Intent back = new Intent(this, MainActivity.class);
        back.addFlags(Intent.FLAG_ACTIVITY_CLEAR_TOP | Intent.FLAG_ACTIVITY_SINGLE_TOP);
        startActivity(back);
        finish();
    }

    private void checkRoot() {
        if (checking) return;
        checking = true;
        light.show(AMBER);
        rootStatus.setText("Checking root...");
        rootWork.execute(() -> {
            boolean yes = root.check("");
            screen.post(() -> {
                checking = false;
                rooted = yes;
                light.show(yes ? GREEN : RED);
                rootStatus.setText(yes ? "Root is live \u2014 you can launch HyperViper."
                        : "No root yet. Follow the steps below.");
            });
        });
    }

    // ---- port scan via mDNS ----

    private void startPortScan() {
        stopPortScan();
        nsd = (NsdManager) getSystemService(Context.NSD_SERVICE);
        if (nsd == null) {
            portStatus.setText("Port: mDNS not available on this device.");
            portStatus.setTextColor(AMBER);
            return;
        }
        listener = new NsdManager.DiscoveryListener() {
            @Override public void onStartDiscoveryFailed(String t, int c) {
                screen.post(() -> { portStatus.setText("Port: discovery failed (" + c + ")"); portStatus.setTextColor(AMBER); });
            }
            @Override public void onStopDiscoveryFailed(String t, int c) {}
            @Override public void onDiscoveryStarted(String t) {
                screen.post(() -> { portStatus.setText("Port: searching\u2026"); portStatus.setTextColor(AMBER); });
            }
            @Override public void onDiscoveryStopped(String t) {}
            @Override public void onServiceFound(NsdServiceInfo info) {
                try {
                    nsd.resolveService(info, new NsdManager.ResolveListener() {
                        @Override public void onResolveFailed(NsdServiceInfo i, int c) {}
                        @Override public void onServiceResolved(NsdServiceInfo i) {
                            int port = i.getPort();
                            String host = i.getHost() != null ? i.getHost().getHostAddress() : "";
                            foundPort = port;
                            foundHost = host != null ? host : "";
                            screen.post(() -> {
                                portStatus.setText("Port found: " + port + (foundHost.isEmpty() ? "" : " (" + foundHost + ")"));
                                portStatus.setTextColor(GREEN);
                            });
                        }
                    });
                } catch (Exception ignored) {}
            }
            @Override public void onServiceLost(NsdServiceInfo info) {}
        };
        try {
            nsd.discoverServices(WADB_SERVICE_TYPE, NsdManager.PROTOCOL_DNS_SD, listener);
        } catch (Exception e) {
            portStatus.setText("Port: " + e.getMessage());
            portStatus.setTextColor(AMBER);
        }
    }

    private void stopPortScan() {
        if (nsd != null && listener != null) {
            try { nsd.stopServiceDiscovery(listener); } catch (Exception ignored) {}
        }
        listener = null;
    }
}
