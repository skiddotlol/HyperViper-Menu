package com.hyperviper.launcher;

import java.io.File;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashSet;
import java.util.Set;
import java.util.concurrent.TimeUnit;

final class Root {
    private static final String[] PLACES = {"su", "/system/bin/su", "/system/xbin/su", "/sbin/su", "/debug_ramdisk/su",
            "/data/adb/ksu/bin/su", "/data/local/tmp/su"};
    private String su;

    synchronized boolean check(String custom) {
        Set<String> tries = new LinkedHashSet<>();
        if (!custom.isEmpty()) tries.add(custom);
        if (su != null) tries.add(su);
        for (String p : PLACES) tries.add(p);
        su = null;
        for (String s : tries) {
            String out = run(s, "id -u\n", 20);
            if (lastLine(out).equals("0")) {
                su = s;
                return true;
            }
        }
        return false;
    }

    synchronized boolean start(File script, File log, boolean restart) {
        if (su == null) return false;
        String command = "setsid sh -c 'sh \"$1\" $2 > \"$3\" 2>&1; echo \"EXIT $?\" >> \"$3\"' x " + quote(script) + " "
                + (restart ? "restart" : "''") + " " + quote(log) + " < /dev/null > /dev/null 2>&1 &\necho started\n";
        String out = run(su, command, 20);
        return lastLine(out).equals("started");
    }

    private static String lastLine(String s) {
        return s == null ? "" : s.trim().substring(s.trim().lastIndexOf('\n') + 1).trim();
    }

    private static String quote(File f) {
        return "'" + f.getPath().replace("'", "'\\''") + "'";
    }

    private static String run(String program, String input, int seconds) {
        Process p;
        try {
            p = new ProcessBuilder(program).redirectErrorStream(true).start();
        } catch (IOException e) {
            return null;
        }
        try {
            try (OutputStream in = p.getOutputStream()) {
                in.write((input + "exit\n").getBytes(StandardCharsets.UTF_8));
            } catch (IOException e) {
                return null;
            }
            if (!p.waitFor(seconds, TimeUnit.SECONDS)) return null;
            return new String(Updater.readAll(p.getInputStream(), 1 << 16), StandardCharsets.UTF_8);
        } catch (IOException | InterruptedException e) {
            return null;
        } finally {
            p.destroy();
        }
    }
}
