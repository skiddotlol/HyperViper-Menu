package com.hyperviper.launcher;

import java.io.ByteArrayInputStream;
import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.DatagramPacket;
import java.net.DatagramSocket;
import java.net.HttpURLConnection;
import java.net.InetAddress;
import java.net.InterfaceAddress;
import java.net.NetworkInterface;
import java.net.SocketTimeoutException;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.security.MessageDigest;
import java.security.PublicKey;
import java.security.Signature;
import java.util.Arrays;
import java.util.Base64;
import java.util.Collections;
import java.util.HashMap;
import java.util.HashSet;
import java.util.Map;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;
import java.util.zip.ZipEntry;
import java.util.zip.ZipInputStream;

final class Updater {
    static final int HTTP_PORT = 47800, FIND_PORT = 47801;
    static final String LIB = "libhyperviper-menu.so";
    private static final Set<String> WANTED = new HashSet<>(Arrays.asList(LIB, "run.sh", "load.js", "LICENSE"));
    private static final int MAX_ZIP = 64 << 20, MAX_FILE = 64 << 20;

    static final class Build {
        final String line, version, sha256;
        final long built;
        final int size;

        Build(String line) throws IOException {
            String[] p = line.split(" ");
            try {
                if (p.length != 4 || !p[3].matches("[0-9a-f]{64}")) throw new NumberFormatException();
                this.line = line;
                version = p[0];
                built = Long.parseLong(p[1]);
                size = Integer.parseInt(p[2]);
                sha256 = p[3];
            } catch (NumberFormatException e) {
                throw new IOException("The update couldn't be read");
            }
        }
    }

    static final class Answer {
        String error = "";
        Build build;
        byte[] zip;
    }

    private final PublicKey key;
    private final File folder;

    Updater(PublicKey key, File folder) {
        this.key = key;
        this.folder = folder;
    }

    Build installed() {
        try {
            return new Build(new String(Files.readAllBytes(new File(folder, "installed").toPath()), StandardCharsets.UTF_8));
        } catch (IOException e) {
            return null;
        }
    }

    static String find(int port, int waitMs) throws IOException {
        byte[] question = "HYPERVIPER?".getBytes(StandardCharsets.US_ASCII);
        try (DatagramSocket socket = new DatagramSocket()) {
            socket.setBroadcast(true);
            Set<InetAddress> targets = new HashSet<>();
            targets.add(InetAddress.getByName("255.255.255.255"));
            for (NetworkInterface n : Collections.list(NetworkInterface.getNetworkInterfaces()))
                for (InterfaceAddress a : n.getInterfaceAddresses())
                    if (a.getBroadcast() != null) targets.add(a.getBroadcast());
            long end = System.nanoTime() + waitMs * 1_000_000L;
            byte[] buffer = new byte[64];
            for (int round = 0; ; round++) {
                long left = (end - System.nanoTime()) / 1_000_000L;
                if (left <= 0) return null;
                if (round % 2 == 0)
                    for (InetAddress t : targets)
                        try {
                            socket.send(new DatagramPacket(question, question.length, t, port));
                        } catch (IOException ignored) {
                        }
                socket.setSoTimeout((int) Math.min(left, 250));
                DatagramPacket reply = new DatagramPacket(buffer, buffer.length);
                try {
                    socket.receive(reply);
                } catch (SocketTimeoutException e) {
                    continue;
                }
                String text = new String(buffer, 0, reply.getLength(), StandardCharsets.US_ASCII);
                if (text.matches("HYPERVIPER \\d{1,5}"))
                    return ipv4(reply.getAddress()) + ":" + text.substring(11);
            }
        }
    }

    private static String ipv4(InetAddress a) throws IOException {
        byte[] b = a.getAddress();
        return InetAddress.getByAddress(Arrays.copyOfRange(b, b.length - 4, b.length)).getHostAddress();
    }

    Answer ask(String pc, Runnable compiling) throws Exception {
        long end = System.nanoTime() + 180_000_000_000L;
        while (true) {
            String[] lines = new String(get(pc, "/update", 1 << 16), StandardCharsets.UTF_8).split("\n", -1);
            if (lines.length != 4) throw new IOException("The update couldn't be read");
            if (lines[0].equals("building")) {
                if (System.nanoTime() > end) throw new IOException("The newest build is taking too long to prepare");
                compiling.run();
                Thread.sleep(700);
                continue;
            }
            Answer a = new Answer();
            a.error = lines[1];
            if (!lines[2].isEmpty()) a.build = trusted(lines[2], lines[3]);
            return a;
        }
    }

    Answer online(String url) throws Exception {
        byte[] all = first(MAX_ZIP, 3000, current(url), url);
        int first = newline(all, 0), second = newline(all, first + 1);
        Answer a = new Answer();
        a.build = trusted(new String(all, 0, first, StandardCharsets.UTF_8),
                new String(all, first + 1, second - first - 1, StandardCharsets.UTF_8));
        a.zip = Arrays.copyOfRange(all, second + 1, all.length);
        return a;
    }

    static String current(String url) {
        Matcher m = Pattern.compile("(https://raw\\.githubusercontent\\.com/)([^/]+/[^/]+)/([^/]+)/(.+)").matcher(url);
        if (!m.matches()) return url;
        try {
            String list = new String(getUrl("https://github.com/" + m.group(2) + ".git/info/refs?service=git-upload-pack", 1 << 20),
                    StandardCharsets.UTF_8);
            Matcher commit = Pattern.compile("[0-9a-f]{4}([0-9a-f]{40}) refs/heads/" + Pattern.quote(m.group(3)) + "\n").matcher(list);
            if (commit.find()) return m.group(1) + m.group(2) + "/" + commit.group(1) + "/" + m.group(4);
        } catch (IOException e) {
        }
        return url;
    }

    static byte[] first(int most, int waitMs, String... urls) throws Exception {
        IOException why = null;
        for (int round = 0; round < 2; round++) {
            if (round > 0) Thread.sleep(waitMs);
            for (String url : urls)
                try {
                    return getUrl(url, most);
                } catch (IOException e) {
                    why = e;
                }
        }
        throw why;
    }

    private static int newline(byte[] all, int from) throws IOException {
        for (int i = from; i < Math.min(all.length, from + 1000); i++) if (all[i] == '\n') return i;
        throw new IOException("The update couldn't be read");
    }

    private Build trusted(String line, String signature) throws IOException {
        if (!signed(line, signature)) throw new SecurityException("Blocked: that isn't a real HyperViper build");
        return new Build(line);
    }

    private boolean signed(String line, String signature) {
        try {
            Signature s = Signature.getInstance("SHA256withECDSA");
            s.initVerify(key);
            s.update(line.getBytes(StandardCharsets.UTF_8));
            return s.verify(Base64.getDecoder().decode(signature));
        } catch (Exception e) {
            return false;
        }
    }

    boolean isNew(Build b) {
        Build now = installed();
        return now == null || (b.built > now.built && !b.sha256.equals(now.sha256));
    }

    byte[] download(String pc, Build b) throws IOException {
        if (b.size > MAX_ZIP) throw new IOException("That update is too big");
        return get(pc, "/menu.zip", b.size);
    }

    void install(Build b, byte[] zip) throws Exception {
        StringBuilder hash = new StringBuilder();
        for (byte x : MessageDigest.getInstance("SHA-256").digest(zip)) hash.append(String.format("%02x", x));
        if (!hash.toString().equals(b.sha256)) throw new IOException("The download was damaged. Try again");
        Map<String, byte[]> files = new HashMap<>();
        try (ZipInputStream in = new ZipInputStream(new ByteArrayInputStream(zip))) {
            for (ZipEntry e; (e = in.getNextEntry()) != null; )
                if (WANTED.contains(e.getName())) files.put(e.getName(), readAll(in, MAX_FILE));
        }
        if (!files.keySet().equals(WANTED)) throw new IOException("That update is missing files");
        Files.createDirectories(folder.toPath());
        Files.deleteIfExists(new File(folder, "installed").toPath());
        for (Map.Entry<String, byte[]> f : files.entrySet()) replace(f.getKey(), f.getValue());
        replace("installed", b.line.getBytes(StandardCharsets.UTF_8));
    }

    private void replace(String name, byte[] data) throws IOException {
        File temp = new File(folder, name + ".new");
        try (FileOutputStream out = new FileOutputStream(temp)) {
            out.write(data);
        }
        Files.move(temp.toPath(), new File(folder, name).toPath(), StandardCopyOption.REPLACE_EXISTING);
    }

    private static byte[] get(String pc, String path, int most) throws IOException {
        return getUrl("http://" + pc + path, most);
    }

    private static byte[] getUrl(String url, int most) throws IOException {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        c.setConnectTimeout(3000);
        c.setReadTimeout(15000);
        c.setInstanceFollowRedirects(false);
        c.setUseCaches(false);
        try {
            if (c.getResponseCode() != 200) throw new IOException("Updates answered with error " + c.getResponseCode());
            try (InputStream in = c.getInputStream()) {
                return readAll(in, most);
            }
        } finally {
            c.disconnect();
        }
    }

    static byte[] readAll(InputStream in, int most) throws IOException {
        ByteArrayOutputStream out = new ByteArrayOutputStream();
        byte[] buffer = new byte[1 << 16];
        for (int n; (n = in.read(buffer)) > 0; ) {
            if (out.size() + n > most) throw new IOException("The file is bigger than it should be");
            out.write(buffer, 0, n);
        }
        return out.toByteArray();
    }
}
