package com.hyperviper.launcher;

import android.animation.ObjectAnimator;
import android.animation.ValueAnimator;
import android.app.Activity;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.ColorStateList;
import android.graphics.Typeface;
import android.graphics.drawable.GradientDrawable;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.text.Editable;
import android.text.TextWatcher;
import android.view.Gravity;
import android.view.View;
import android.view.animation.DecelerateInterpolator;
import android.widget.EditText;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.Switch;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.PrintWriter;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.security.KeyFactory;
import java.security.spec.X509EncodedKeySpec;
import java.text.DateFormat;
import java.util.Date;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

import static com.hyperviper.launcher.Ui.*;

public final class MainActivity extends Activity {
    private static final String UNREACHABLE = "Updates can't be reached right now. You can still launch the build you have.";
    private static final String[] TABS = {"Launch", "Updates", "Console", "Settings"};

    private final Handler screen = new Handler(Looper.getMainLooper());
    private final ExecutorService work = Executors.newSingleThreadExecutor();
    private final ExecutorService rootWork = Executors.newSingleThreadExecutor();
    private final Root root = new Root();
    private SharedPreferences settings;
    private File folder, log, crash;
    private Updater updater;
    private String setupError;
    private volatile String onlineUrl = "";

    private final View[] pages = new View[TABS.length];
    private final TextView[] tabs = new TextView[TABS.length];
    private View marker, helpCard;
    private int tab = -1;

    private Ui.LaunchButton launch;
    private Ui.Light light;
    private TextView rootText, rootHelp, step, build, updateText, installedText, console;
    private ProgressBar progress;
    private boolean rooted, busy, watching;
    private boolean rootHelperShown;  // only auto-open the onboarding once per MainActivity instance
    private long launchedAt;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        settings = getSharedPreferences("settings", MODE_PRIVATE);
        folder = new File(getFilesDir(), "menu");
        log = new File(getFilesDir(), "launch.log");
        crash = new File(getFilesDir(), "crash.txt");
        Thread.UncaughtExceptionHandler usual = Thread.getDefaultUncaughtExceptionHandler();
        Thread.setDefaultUncaughtExceptionHandler((t, e) -> {
            try (PrintWriter out = new PrintWriter(crash)) {
                e.printStackTrace(out);
            } catch (IOException ignored) {
            }
            if (usual != null) usual.uncaughtException(t, e);
        });

        setContentView(buildScreen());
        show(0);
        showInstalled();
        readConsole();
        String earlier = output();
        if (!earlier.isEmpty() && !earlier.contains("\nEXIT ") && System.currentTimeMillis() - log.lastModified() < 120_000) {
            launchedAt = log.lastModified();
            watching = true;
            setBusy(true);
            screen.post(this::watchLaunch);
        }
        work.execute(() -> {
            setUp();
            screen.post(() -> {
                showInstalled();
                if (setupError == null && settings.getBoolean("checkOnOpen", true)) checkForUpdates();
            });
        });
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (!rooted) checkRoot();
    }

    @Override
    protected void onDestroy() {
        screen.removeCallbacksAndMessages(null);
        work.shutdown();
        rootWork.shutdown();
        super.onDestroy();
    }

    private void setUp() {
        File old = new File(getFilesDir(), "menu-ac");
        File[] left = old.listFiles();
        if (left != null) for (File f : left) f.delete();
        old.delete();
        try {
            onlineUrl = new String(asset("online.txt"), StandardCharsets.UTF_8).trim();
            byte[] key = asset("update-key.der");
            updater = new Updater(KeyFactory.getInstance("EC").generatePublic(new X509EncodedKeySpec(key)), folder);
            Updater.Build own = new Updater.Build(new String(asset("menu.txt"), StandardCharsets.UTF_8).trim());
            if (updater.isNew(own)) updater.install(own, asset("menu.zip"));
            File injector = new File(folder, "frida-inject");
            long size = Long.parseLong(new String(asset("frida-size.txt"), StandardCharsets.UTF_8).trim());
            if (injector.length() != size) {
                say("Unpacking (first start only)...");
                File temp = new File(folder, "frida-inject.new");
                try (InputStream in = getAssets().open("frida-inject"); FileOutputStream out = new FileOutputStream(temp)) {
                    byte[] buffer = new byte[1 << 18];
                    for (int n; (n = in.read(buffer)) > 0; ) out.write(buffer, 0, n);
                }
                if (temp.length() != size || !temp.renameTo(injector)) throw new IOException("not enough space on the headset?");
                say("");
            }
            setupError = null;
        } catch (Exception e) {
            setupError = "Couldn't unpack the menu: " + e.getMessage();
            say(setupError);
        }
    }

    private String update() throws Exception {
        if (updater == null) throw new IOException(setupError);
        Updater.Answer near = null, online = null;
        Exception why = null;
        String address = settings.getString("pc", "").trim();
        try {
            if (address.isEmpty()) address = Updater.find(Updater.FIND_PORT, 1000);
            else if (!address.contains(":")) address += ":" + Updater.HTTP_PORT;
            if (address != null) near = updater.ask(address, () -> say("Preparing the newest build..."));
        } catch (Exception e) {
            why = e;
        }
        if (!onlineUrl.isEmpty()) {
            try {
                online = updater.online(onlineUrl);
            } catch (Exception e) {
                why = e;
            }
        }
        if (near == null && online == null) {
            if (why != null) throw why;
            return UNREACHABLE;
        }
        Updater.Answer best = near == null || near.build == null || (online != null && online.build.built > near.build.built) ? online : near;
        String result = "You have the newest build.";
        if (best != null && best.build != null && updater.isNew(best.build)) {
            say("Downloading build " + best.build.version + "...");
            updater.install(best.build, best.zip != null ? best.zip : updater.download(address, best.build));
            result = "Installed build " + best.build.version + ".";
        }
        if (near != null && !near.error.isEmpty()) result = "The newest build has an error, so the last working one is kept:\n" + near.error;
        return result;
    }

    private static String updateError(Exception e) {
        if (e instanceof java.net.SocketException || e instanceof java.net.SocketTimeoutException || e instanceof java.net.UnknownHostException
                || e instanceof javax.net.ssl.SSLException)
            return UNREACHABLE;
        return "Update failed: " + e.getMessage();
    }

    private void checkForUpdates() {
        if (busy) return;
        setBusy(true);
        say("Checking for updates...");
        work.execute(() -> {
            String result;
            try {
                result = update();
            } catch (Exception e) {
                result = updateError(e);
            }
            String shown = result;
            screen.post(() -> {
                updateText.setText(shown);
                step.setText(shown.split("\n")[0]);
                showInstalled();
                setBusy(false);
            });
        });
    }

    private void checkRoot() {
        light.show(AMBER);
        rootText.setText("Checking for root...");
        String custom = settings.getString("su", "").trim();
        rootWork.execute(() -> {
            boolean yes = root.check(custom);
            screen.post(() -> showRoot(yes));
        });
    }

    private void launch() {
        if (busy || !rooted) return;
        setBusy(true);
        boolean restart = settings.getBoolean("restart", false), updateFirst = settings.getBoolean("updateFirst", true);
        work.execute(() -> {
            String note = "";
            if (setupError != null) setUp();
            if (setupError != null) {
                screen.post(() -> setBusy(false));
                return;
            }
            if (updateFirst) {
                say("Checking for a new build...");
                try {
                    note = update();
                } catch (Exception e) {
                    note = updateError(e);
                }
            }
            boolean started = false;
            try (FileOutputStream out = new FileOutputStream(log)) {
                out.write(("Build " + updater.installed().version + "\n" + (note.isEmpty() ? "" : note + "\n")).getBytes(StandardCharsets.UTF_8));
            } catch (IOException e) {
                say("Couldn't write the log: " + e.getMessage());
            }
            File output = new File(getFilesDir(), "script.log");
            try {
                new FileOutputStream(output).close();
                started = root.start(new File(folder, "run.sh"), output, restart);
            } catch (IOException e) {
                say("Couldn't write the log: " + e.getMessage());
            }
            boolean ok = started;
            String updated = note;
            screen.post(() -> {
                showInstalled();
                if (!updated.isEmpty()) updateText.setText(updated);
                if (!ok) {
                    step.setText("Root stopped working. Turn it on again, then press Check Again.");
                    showRoot(false);
                    setBusy(false);
                    return;
                }
                launchedAt = System.currentTimeMillis();
                watching = true;
                watchLaunch();
            });
        });
    }

    private void say(String s) {
        screen.post(() -> {
            step.setText(s);
            if (!s.isEmpty()) updateText.setText(s);
        });
    }

    private String output() {
        return read(new File(getFilesDir(), "script.log"));
    }

    private void watchLaunch() {
        if (!watching) return;
        progress.setIndeterminate(false);
        String out = output();
        readConsole();
        float seconds = (System.currentTimeMillis() - launchedAt) / 1000f;
        String[] lines = out.trim().split("\n");
        String last = lines[lines.length - 1];
        boolean done = last.startsWith("EXIT ");
        if (done || seconds > 240) {
            watching = false;
            setBusy(false);
            progress.setProgress(done && last.equals("EXIT 0") ? 1000 : 0, true);
            String stop = "It stopped without saying why. See the Console tab.";
            for (String l : lines) if (l.startsWith("STOP: ")) stop = l.substring(6);
            step.setText(done && last.equals("EXIT 0") ? "HyperViper is loaded! Hold Y in the game to open it."
                    : done ? stop : "This is taking too long. See the Console tab.");
            return;
        }
        String[] marks = {"Stopping", "Opening", "Waiting 30", "Loading into", "Loaded. Waiting"};
        int[] from = {60, 120, 180, 640, 740}, to = {110, 170, 620, 720, 980};
        for (int i = marks.length - 1; i >= 0; i--) {
            if (!out.contains(marks[i])) continue;
            int now = Math.max(from[i], progress.getProgress());
            progress.setProgress(Math.min(to[i], now + 5), true);
            break;
        }
        if (!last.isEmpty()) step.setText(last);
        screen.postDelayed(this::watchLaunch, 400);
    }

    private void readConsole() {
        String text = read(crash);
        if (!text.isEmpty()) text = "The launcher crashed last time:\n" + text + "\n";
        text += read(log) + output();
        String shown = text.isEmpty() ? "Nothing here yet. Press Launch and the commands' output shows up here." : text;
        if (!shown.contentEquals(console.getText())) console.setText(shown);
    }

    private void setBusy(boolean on) {
        busy = on;
        progress.animate().alpha(on ? 1 : 0).setDuration(250);
        if (on) progress.setProgress(0);
        progress.setIndeterminate(on && !watching);
        launch.setReady(rooted && !on);
    }

    private void showRoot(boolean yes) {
        rooted = yes;
        light.show(yes ? GREEN : RED);
        rootText.setText(yes ? "Rooted! Ready To Launch" : "Not Rooted");
        helpCard.setVisibility(yes ? View.GONE : View.VISIBLE);
        launch.setReady(yes && !busy);
        if (!yes && !rootHelperShown && !busy) openRootHelper(true);  // first time no root: auto-open the onboarding
    }

    private void openRootHelper(boolean auto) {
        rootHelperShown = true;
        try {
            Intent i = new Intent(this, RootOnboardActivity.class);
            if (auto) i.addFlags(Intent.FLAG_ACTIVITY_SINGLE_TOP);
            startActivity(i);
        } catch (Exception e) {
            // If the activity isn't registered, fall back silently; the inline help card stays.
        }
    }

    private void showInstalled() {
        Updater.Build b = updater == null ? null : updater.installed();
        String when = b == null ? "" : DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT).format(new Date(b.built * 1000));
        build.setText(b == null ? "" : "Build " + b.version);
        installedText.setText(b == null ? "Unpacking..." : "Build " + b.version + "\nMade " + when);
    }

    private void show(int to) {
        if (to == tab) return;
        int from = tab;
        tab = to;
        for (int i = 0; i < TABS.length; i++) {
            tabs[i].setTextColor(i == to ? TEXT : DIM);
            View page = pages[i];
            page.animate().cancel();
            if (i == to) {
                page.setVisibility(View.VISIBLE);
                page.setAlpha(0);
                page.setTranslationY(dp(this, from < 0 ? 0 : to > from ? 36 : -36));
                page.animate().alpha(1).translationY(0).setDuration(240).setInterpolator(new DecelerateInterpolator()).withEndAction(null);
            } else if (i == from) {
                page.animate().alpha(0).setDuration(120).withEndAction(() -> page.setVisibility(View.INVISIBLE));
            } else {
                page.setVisibility(View.INVISIBLE);
            }
        }
        marker.animate().translationY(to * dp(this, 56)).setDuration(240).setInterpolator(new DecelerateInterpolator());
        if (to == 2) readConsole();
    }

    private View buildScreen() {
        FrameLayout all = new FrameLayout(this);
        View glow = new View(this);
        GradientDrawable g = new GradientDrawable(GradientDrawable.Orientation.TL_BR, new int[] {0xFF6A1BB8, 0xFF220A3D, 0xFF000000});
        glow.setBackground(g);
        all.addView(glow, new FrameLayout.LayoutParams(FILL, FILL));
        ObjectAnimator fade = ObjectAnimator.ofFloat(glow, "alpha", 0.75f, 0.2f).setDuration(3200);
        fade.setRepeatCount(ValueAnimator.INFINITE);
        fade.setRepeatMode(ValueAnimator.REVERSE);
        fade.start();

        LinearLayout split = new LinearLayout(this);
        all.addView(split, new FrameLayout.LayoutParams(FILL, FILL));
        split.addView(buildTabs(), new LinearLayout.LayoutParams(dp(this, 212), FILL));
        FrameLayout content = new FrameLayout(this);
        split.addView(content, new LinearLayout.LayoutParams(0, FILL, 1));
        LinearLayout[] bodies = {launchPage(), updatesPage(), consolePage(), settingsPage()};
        for (int i = 0; i < bodies.length; i++) {
            bodies[i].setPadding(dp(this, 28), dp(this, 28), dp(this, 28), dp(this, 28));
            ScrollView scroll = new ScrollView(this);
            scroll.setFillViewport(true);
            scroll.setVerticalScrollBarEnabled(false);
            scroll.addView(bodies[i]);
            pages[i] = scroll;
            content.addView(scroll, new FrameLayout.LayoutParams(FILL, FILL));
        }
        return all;
    }

    private View buildTabs() {
        LinearLayout side = column(this);
        side.setBackgroundColor(0x66000000);
        side.setPadding(dp(this, 14), dp(this, 28), dp(this, 14), dp(this, 20));
        TextView name = text(this, "HyperViper", 24, TEXT, true);
        name.setPadding(dp(this, 12), 0, 0, 0);
        side.addView(name);
        TextView sub = text(this, "Launcher", 14, DIM, false);
        sub.setPadding(dp(this, 12), 0, 0, 0);
        side.addView(sub);

        FrameLayout stack = new FrameLayout(this);
        marker = new View(this);
        marker.setBackground(box(this, 14, PURPLE, DEEP));
        stack.addView(marker, new FrameLayout.LayoutParams(FILL, dp(this, 48)));
        for (int i = 0; i < TABS.length; i++) {
            int index = i;
            TextView t = text(this, TABS[i], 17, DIM, true);
            t.setGravity(Gravity.CENTER_VERTICAL);
            t.setPadding(dp(this, 18), 0, 0, 0);
            t.setOnClickListener(v -> show(index));
            springy(t);
            FrameLayout.LayoutParams p = new FrameLayout.LayoutParams(FILL, dp(this, 48));
            p.topMargin = i * dp(this, 56);
            stack.addView(t, p);
            tabs[i] = t;
        }
        side.addView(stack, size(this, FILL, WRAP, 26));
        return side;
    }

    private LinearLayout launchPage() {
        LinearLayout page = column(this);
        page.setGravity(Gravity.CENTER_VERTICAL);
        page.addView(text(this, "HyperViper GT Server", 34, TEXT, true));
        build = text(this, "", 15, DIM, false);
        page.addView(build);

        LinearLayout row = row(this);
        launch = new Ui.LaunchButton(this);
        launch.setOnClickListener(v -> launch());
        row.addView(launch, new LinearLayout.LayoutParams(dp(this, 270), dp(this, 96)));
        light = new Ui.Light(this);
        LinearLayout.LayoutParams p = new LinearLayout.LayoutParams(dp(this, 34), dp(this, 34));
        p.leftMargin = dp(this, 20);
        row.addView(light, p);
        rootText = text(this, "", 19, TEXT, true);
        rootText.setPadding(dp(this, 8), 0, 0, 0);
        row.addView(rootText, new LinearLayout.LayoutParams(0, WRAP, 1));
        row.setClipToPadding(false);
        row.setClipChildren(false);
        page.setClipChildren(false);
        page.addView(row, size(this, FILL, WRAP, 28));

        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        progress.setAlpha(0);
        progress.setProgressTintList(ColorStateList.valueOf(0xFFB046FF));
        progress.setIndeterminateTintList(ColorStateList.valueOf(0xFFB046FF));
        page.addView(progress, size(this, FILL, dp(this, 14), 22));
        step = text(this, "", 16, DIM, false);
        page.addView(step, size(this, FILL, WRAP, 6));

        LinearLayout help = card(this);
        rootHelp = text(this, "The menu needs root to get into the game. No root yet? Tap Get Root for a guided Wireless Debugging walkthrough.", 15, DIM, false);
        helpCard = help;
        help.addView(rootHelp);
        LinearLayout helpButtons = row(this);
        helpButtons.addView(button(this, "Get Root", () -> openRootHelper(false)));
        TextView checkAgain = button(this, "Check Again", () -> {
            if (!busy) checkRoot();
        });
        LinearLayout.LayoutParams caLp = new LinearLayout.LayoutParams(WRAP, WRAP);
        caLp.leftMargin = dp(this, 10);
        helpButtons.addView(checkAgain, caLp);
        help.addView(helpButtons, size(this, WRAP, WRAP, 12));
        page.addView(help, size(this, FILL, WRAP, 22));
        return page;
    }

    private LinearLayout updatesPage() {
        LinearLayout page = column(this);
        page.addView(text(this, "Updates", 28, TEXT, true));
        LinearLayout have = card(this);
        have.addView(text(this, "Installed", 14, DIM, true));
        installedText = text(this, "", 18, TEXT, false);
        have.addView(installedText, size(this, FILL, WRAP, 4));
        page.addView(have, size(this, FILL, WRAP, 18));
        LinearLayout get = card(this);
        get.addView(text(this, "Newest", 14, DIM, true));
        updateText = text(this, "Check to see if there's a newer build.", 16, TEXT, false);
        get.addView(updateText, size(this, FILL, WRAP, 4));
        get.addView(button(this, "Check For Updates", this::checkForUpdates), size(this, WRAP, WRAP, 14));
        page.addView(get, size(this, FILL, WRAP, 14));
        TextView how = text(this, "Every update is checked before it's installed, and anything that isn't a real HyperViper build is blocked.", 14, DIM, false);
        page.addView(how, size(this, FILL, WRAP, 16));
        return page;
    }

    private LinearLayout consolePage() {
        LinearLayout page = column(this);
        LinearLayout top = row(this);
        top.addView(text(this, "Console", 28, TEXT, true), new LinearLayout.LayoutParams(0, WRAP, 1));
        top.addView(button(this, "Copy", () -> ((ClipboardManager) getSystemService(CLIPBOARD_SERVICE))
                .setPrimaryClip(ClipData.newPlainText("HyperViper", console.getText()))));
        page.addView(top);
        LinearLayout box = card(this);
        console = text(this, "", 13, TEXT, false);
        console.setTypeface(Typeface.MONOSPACE);
        console.setTextIsSelectable(true);
        box.addView(console);
        page.addView(box, size(this, FILL, WRAP, 18));
        return page;
    }

    private LinearLayout settingsPage() {
        LinearLayout page = column(this);
        page.addView(text(this, "Settings", 28, TEXT, true));
        LinearLayout card = card(this);
        toggle(card, "checkOnOpen", true, "Check for updates when opened", "Gets the newest build as soon as the launcher starts.");
        toggle(card, "updateFirst", true, "Update before every launch", "Makes sure you always play with the newest build.");
        toggle(card, "restart", false, "Always restart the game", "Also stops any other menu that's loaded. Otherwise it only restarts when it has to.");
        page.addView(card, size(this, FILL, WRAP, 18));

        LinearLayout more = card(this);
        field(more, "pc", "Update address", "Found automatically");
        field(more, "su", "Root command", "Found automatically");
        page.addView(more, size(this, FILL, WRAP, 14));

        LinearLayout about = card(this);
        about.addView(text(this, "About", 17, TEXT, true));
        about.addView(text(this, "HyperViper Menu is based on ii's Stupid Menu by Goldentrophy Software. Free software under the GPL-3.0 license; "
                + "every update includes its source code. Uses Frida to load the menu.\n\nWorks in private and modded lobbies, and when you're not in a lobby. "
                + "Modding can get your account banned.", 14, DIM, false), size(this, FILL, WRAP, 4));
        page.addView(about, size(this, FILL, WRAP, 14));
        return page;
    }

    private void toggle(LinearLayout into, String id, boolean usual, String title, String info) {
        LinearLayout row = row(this);
        LinearLayout words = column(this);
        words.addView(text(this, title, 17, TEXT, true));
        words.addView(text(this, info, 14, DIM, false));
        row.addView(words, new LinearLayout.LayoutParams(0, WRAP, 1));
        Switch s = new Switch(this);
        int[][] states = {{android.R.attr.state_checked}, {}};
        s.setThumbTintList(new ColorStateList(states, new int[] {0xFFC27BFF, 0xFF8E7BA8}));
        s.setTrackTintList(new ColorStateList(states, new int[] {PURPLE, 0xFF4A3766}));
        s.setChecked(settings.getBoolean(id, usual));
        s.setContentDescription(title);
        s.setOnCheckedChangeListener((v, on) -> settings.edit().putBoolean(id, on).apply());
        row.addView(s);
        row.setOnClickListener(v -> s.toggle());
        into.addView(row, size(this, FILL, WRAP, into.getChildCount() == 0 ? 0 : 16));
    }

    private void field(LinearLayout into, String id, String title, String hint) {
        into.addView(text(this, title, 15, TEXT, true), size(this, FILL, WRAP, into.getChildCount() == 0 ? 0 : 16));
        EditText e = input(this, hint, settings.getString(id, ""));
        e.addTextChangedListener(new TextWatcher() {
            @Override public void beforeTextChanged(CharSequence s, int a, int b, int c) {}
            @Override public void onTextChanged(CharSequence s, int a, int b, int c) {}
            @Override public void afterTextChanged(Editable s) {
                settings.edit().putString(id, s.toString()).apply();
            }
        });
        into.addView(e, size(this, FILL, WRAP, 6));
    }

    private byte[] asset(String name) throws IOException {
        try (InputStream in = getAssets().open(name)) {
            return Updater.readAll(in, 64 << 20);
        }
    }

    private static String read(File f) {
        try {
            byte[] all = Files.readAllBytes(f.toPath());
            int from = Math.max(0, all.length - 60_000);
            return new String(all, from, all.length - from, StandardCharsets.UTF_8);
        } catch (IOException e) {
            return "";
        }
    }
}
