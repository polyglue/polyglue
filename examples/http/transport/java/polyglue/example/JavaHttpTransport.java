package polyglue.example;

import java.net.URI;
import java.net.http.HttpClient;
import java.net.http.HttpResponse;
import java.time.Duration;
import java.util.ArrayList;
import java.util.List;
import java.util.concurrent.CompletableFuture;
import sample.transport.HttpHeader;
import sample.transport.HttpReply;
import sample.transport.HttpRequest;
import sample.transport.HttpTransport;

/** The Java HttpTransport. HttpClient sends and reads on its own selector, so every fetch is a future that holds no thread while it waits. */
public final class JavaHttpTransport implements HttpTransport {
    private final HttpClient client = HttpClient.newBuilder().version(HttpClient.Version.HTTP_1_1).connectTimeout(Duration.ofSeconds(5)).build();

    @Override
    public CompletableFuture<HttpReply> fetch(HttpRequest input, byte[] body) {
        final java.net.http.HttpRequest.BodyPublisher publisher = body == null ? java.net.http.HttpRequest.BodyPublishers.noBody() : java.net.http.HttpRequest.BodyPublishers.ofByteArray(body);
        final java.net.http.HttpRequest.Builder builder = java.net.http.HttpRequest.newBuilder(URI.create(input.url())).timeout(Duration.ofSeconds(5)).method(input.method(), publisher);

        // Only GET() sends no body at all. An empty publisher still announces a body of zero bytes.
        if (body == null && input.method().equals("GET")) {
            builder.GET();
        }

        for (HttpHeader field : input.headers()) {
            builder.header(field.name(), field.value());
        }

        return client.sendAsync(builder.build(), HttpResponse.BodyHandlers.ofByteArray()).thenApply(JavaHttpTransport::reply);
    }

    private static HttpReply reply(HttpResponse<byte[]> response) {
        final List<HttpHeader> headers = new ArrayList<>();
        response.headers().map().forEach((name, values) -> values.forEach(value -> headers.add(new HttpHeader(name, value))));
        return new HttpReply(response.statusCode(), headers, response.body());
    }
}
