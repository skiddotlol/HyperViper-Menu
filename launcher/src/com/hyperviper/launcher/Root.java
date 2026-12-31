// SPDX-License-Identifier: GPL-3.0-or-later
package com.hyperviper.launcher;

import java.io.File;
import java.io.IOException;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;
import java.util.LinkedHashSet;
import java.util.Set;
import java.util.concurrent.TimeUnit;

/** Runs commands as root through whichever `su` this headset has. */
final class Root {
    private static final String[] PLACES = {"su", "/system/bin/su", "/system/xbin/su", "/sbin/su", "/debug_ramdisk/su",
            "/data/adb/ksu/bin/su", "/data/local/tmp/su"};
    private String su;  // the one that worked

    /** Asks for root, which may show a permission popup. `custom` is tried first if it isn't empty. */
    synchronized boolean check(String custom) {
        Set<String> tries = new LinkedHashSet<>();
        if (!custom.isEmpty()) tries.add(custom);
        if (su != null) tries.add(su);
        for (String p : PLACES) tries.add(p);
        su = null;
        for (String s : tries) {
            // Commands go in through stdin, because every kind of su accepts that
            String out = run(s, "id -u\n", 20);
            if (lastLine(out).equals("0")) {
                su = s;
                return true;
            }
        }
        return false;
    }

    /** Starts the menu's script so that it keeps going when the game takes over the screen. */
    synchronized boolean start(File script, File log, boolean restart) {
        if (su == null) return false;
        String command = "setsid sh -c 'sh \"$1\" $2 > \"$3\" 2>&1; echo \"EXIT $?\" >> \"$3\"' x " + quote(script) + " "
                + (restart ? "restart" : "''") + " " + quote(log) + " < /dev/null > /dev/null 2>&1 &\necho started\n";
        String out = run(su, command, 20);
        return lastLine(out).equals("started");
    }

    /** Runs a short shell script as root and waits. Returns its stdout+stderr joined, or null on timeout / no root. */
    synchronized String runOnce(String shellCommand, int seconds) {
        if (su == null) return null;
        return run(su, shellCommand + "\n", seconds);
    }

    /** Some kinds of su print a notice first. */
    private static String lastLine(String s) {
        return s == null ? "" : s.trim().substring(s.trim().lastIndexOf('\n') + 1).trim();
    }

    private static String quote(File f) {
        return "'" + f.getPath().replace("'", "'\\''") + "'";
    }

    /** What the command printed, or null if it couldn't run or took too long. */
    private static String run(String program, String input, int seconds) {
        Process p;
        try {
            p = new ProcessBuilder(program).redirectErrorStream(true).start();
        } catch (IOException e) {
            return null;  // no such program, or not allowed to use it
        }
        try {
            try (OutputStream in = p.getOutputStream()) {
                in.write((input + "exit\n").getBytes(StandardCharsets.UTF_8));
            } catch (IOException e) {
                return null;  // it refused and closed at once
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
