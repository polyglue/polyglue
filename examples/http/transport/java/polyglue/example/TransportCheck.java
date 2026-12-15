package polyglue.example;

import java.util.concurrent.TimeUnit;
import polyglue.support.ServiceRegistry;
import sample.transport.HttpTransport;
import sample.transport.TransportFixture;

/** C++ drives the fixture cases through the Java transport in the service slot, awaiting each fetch on HttpClient. */
public final class TransportCheck {
    private TransportCheck() {}

    public static void main(String[] arguments) throws Exception {
        if (arguments.length != 1) {
            throw new IllegalArgumentException("usage: TransportCheck <fixture port>");
        }

        final int port = Integer.parseInt(arguments[0]);
        ServiceRegistry.set(HttpTransport.class, new JavaHttpTransport());
        final String cases = TransportFixture.verify(port).get(60, TimeUnit.SECONDS);
        ServiceRegistry.clear(HttpTransport.class);
        System.out.println("Java HTTP transport passed: " + cases);
    }
}
