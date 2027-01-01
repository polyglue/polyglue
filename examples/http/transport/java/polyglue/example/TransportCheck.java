package polyglue.example;

import java.util.Arrays;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import java.util.concurrent.TimeUnit;
import polyglue.support.PolyGlueRuntimeError;
import polyglue.support.PolyGlueStatus;
import polyglue.support.ServiceRegistry;
import sample.transport.HttpReply;
import sample.transport.HttpRequest;
import sample.transport.HttpTransport;
import sample.transport.TransportFixture;

/** C++ drives the fixture cases through the Java transport in the service slot, awaiting each fetch on HttpClient. */
public final class TransportCheck {
    private TransportCheck() {}

    public static void main(String[] arguments) throws Exception {
        if (arguments.length != 1) {
            throw new IllegalArgumentException("usage: TransportCheck <fixture port>");
        }

        System.loadLibrary("samples");
        final int port = Integer.parseInt(arguments[0]);
        final JavaHttpTransport transport = new JavaHttpTransport();
        ServiceRegistry.set(HttpTransport.class, transport);
        final String cases = TransportFixture.verify(port).get(60, TimeUnit.SECONDS);
        verifyCapture(port);
        verifyReplacement(transport, port);
        System.out.println("Java HTTP transport passed: " + cases);
    }

    // The call copies its arguments before it returns, so a later change of the array never reaches the transport.
    private static void verifyCapture(int port) throws Exception {
        final byte[] body = {1, 2, 3};
        final CompletableFuture<HttpReply> reply = ServiceRegistry.get(HttpTransport.class).fetch(new HttpRequest("http://127.0.0.1:" + port + "/echo", "POST", List.of()), body);
        Arrays.fill(body, (byte) 9);

        if (!Arrays.equals(reply.get(30, TimeUnit.SECONDS).body(), new byte[] {1, 2, 3})) {
            throw new AssertionError("Java changed the body of a fetch that already started");
        }
    }

    // Java closes while one of its fetches is in flight. The C++ transport that took its place answers meanwhile, and the fetch still ends with its reply.
    private static void verifyReplacement(JavaHttpTransport transport, int port) throws Exception {
        TransportFixture.replaceDuringFetch(port).get(30, TimeUnit.SECONDS);
        final PolyGlueStatus closing = close(50);
        final String replaced = TransportFixture.fetchText("replacement").get(30, TimeUnit.SECONDS);
        transport.fetch(new HttpRequest("http://127.0.0.1:" + port + "/release", "GET", List.of()), null).get(30, TimeUnit.SECONDS);
        final String held = TransportFixture.finishFetch().get(30, TimeUnit.SECONDS);
        final PolyGlueStatus closed = close(5000);

        if (closing != PolyGlueStatus.DrainPending || !replaced.equals("replacement") || !held.equals("held") || closed != PolyGlueStatus.Ok) {
            throw new AssertionError("Java transport replacement failed: " + closing + ", " + replaced + ", " + held + ", " + closed);
        }
    }

    private static PolyGlueStatus close(long timeoutMillis) {
        try {
            ServiceRegistry.close(timeoutMillis);
            return PolyGlueStatus.Ok;
        } catch (PolyGlueRuntimeError error) {
            return error.getStatus();
        }
    }
}
