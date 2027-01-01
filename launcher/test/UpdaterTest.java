package com.hyperviper.launcher;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.nio.file.*;
import java.security.*;
import java.security.spec.X509EncodedKeySpec;
import java.util.*;
import java.util.zip.*;

public class UpdaterTest {
    static PublicKey key(String file) throws Exception {
        return KeyFactory.getInstance("EC").generatePublic(new X509EncodedKeySpec(Files.readAllBytes(Paths.get(file))));
    }
    public static void main(String[] a) throws Exception {
        Updater u = new Updater(key(a[0]), new File(a[1]));
        for (Scanner in = new Scanner(System.in); in.hasNextLine(); ) {
            String[] c = in.nextLine().split(" ");
            String out;
            try {
                switch (c[0]) {
                    case "find": out = "" + Updater.find(Integer.parseInt(c[1]), 1500); break;
                    case "update": {
                        int[] waits = {0};
                        Updater.Answer r = u.ask(c[1], () -> waits[0]++);
                        out = "error=[" + r.error + "] waited=" + (waits[0] > 0) + " ";
                        if (r.build == null) out += "none";
                        else if (!u.isNew(r.build)) out += "current";
                        else { u.install(r.build, u.download(c[1], r.build)); out += "installed " + r.build.version; }
                        break;
                    }
                    case "current": out = Updater.current(c[1]); break;
                    case "first": out = "got " + Updater.first(1 << 20, 100, Arrays.copyOfRange(c, 1, c.length)).length; break;
                    case "online": {
                        Updater.Answer r = u.online(c[1]);
                        if (!u.isNew(r.build)) out = "current";
                        else { u.install(r.build, r.zip); out = "installed " + r.build.version; }
                        break;
                    }
                    case "damaged": {
                        Updater.Build b = u.ask(c[1], () -> {}).build;
                        byte[] z = u.download(c[1], b);
                        z[z.length / 2] ^= 1;
                        u.install(b, z);
                        out = "ACCEPTED";
                        break;
                    }
                    case "replay": out = "new=" + u.isNew(new Updater.Build(String.join(" ", Arrays.copyOfRange(c, 1, 5)))); break;
                    default: out = "?";
                }
            } catch (Exception e) {
                out = e.getClass().getSimpleName() + ": " + e.getMessage();
            }
            System.out.println(out);
        }
    }
}
