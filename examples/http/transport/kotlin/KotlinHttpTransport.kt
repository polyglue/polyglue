package polyglue.example

import java.net.URI
import java.net.http.HttpClient
import java.net.http.HttpResponse
import java.time.Duration
import kotlinx.coroutines.future.await
import sample.transport.kotlin.HttpHeader
import sample.transport.kotlin.HttpReply
import sample.transport.kotlin.HttpRequest
import sample.transport.kotlin.HttpTransport

/** The Kotlin HttpTransport. HttpClient sends and reads on its own selector, and the fetch suspends on its future without holding a thread. */
class KotlinHttpTransport : HttpTransport {
    private val client = HttpClient.newBuilder().version(HttpClient.Version.HTTP_1_1).connectTimeout(Duration.ofSeconds(5)).build()

    override suspend fun fetch(input: HttpRequest, body: ByteArray?): HttpReply {
        val publisher = if (body == null) java.net.http.HttpRequest.BodyPublishers.noBody() else java.net.http.HttpRequest.BodyPublishers.ofByteArray(body)
        val builder = java.net.http.HttpRequest.newBuilder(URI.create(input.url)).timeout(Duration.ofSeconds(5)).method(input.method, publisher)

        // Only GET() sends no body at all. An empty publisher still announces a body of zero bytes.
        if (body == null && input.method == "GET") {
            builder.GET()
        }

        input.headers.forEach { field -> builder.header(field.name, field.value) }

        val response = client.sendAsync(builder.build(), HttpResponse.BodyHandlers.ofByteArray()).await()
        val headers = response.headers().map().flatMap { (name, values) -> values.map { value -> HttpHeader(name, value) } }
        return HttpReply(response.statusCode(), headers, response.body())
    }
}
