package polyglue.example;

import java.io.File;
import java.lang.ref.WeakReference;
import java.net.MalformedURLException;
import java.net.URL;
import java.net.URLClassLoader;

/** Loads the app in a class loader of its own, as a plugin host does, closes it and requires the JVM to unload it. The second round proves that the app binary serves a new class loader afterwards. */
public final class UnloadCheck {
    private UnloadCheck() {}

    public static void main(String[] arguments) throws Exception {
        for (int round = 1; round <= 2; round++) {
            WeakReference<ClassLoader> loader = runPlugin();
            long deadline = System.nanoTime() + 30_000_000_000L;

            while (loader.get() != null) {
                if (System.nanoTime() > deadline) {
                    throw new IllegalStateException("The class loader of round " + round + " stays loaded after the app closed");
                }

                System.gc();
                Thread.sleep(10);
            }
        }

        System.out.println("Java app unloaded with its class loader and loaded again");
    }

    // The loader lives only in this method, so nothing of this class refers to it afterwards.
    private static WeakReference<ClassLoader> runPlugin() throws Exception {
        try (URLClassLoader loader = new URLClassLoader(classPath(), ClassLoader.getPlatformClassLoader())) {
            loader.loadClass("polyglue.example.UnloadedApp").getMethod("run").invoke(null);
            return new WeakReference<>(loader);
        }
    }

    private static URL[] classPath() throws MalformedURLException {
        String[] entries = System.getProperty("java.class.path").split(File.pathSeparator);
        URL[] urls = new URL[entries.length];

        for (int index = 0; index < entries.length; index++) {
            urls[index] = new File(entries[index]).toURI().toURL();
        }

        return urls;
    }
}
