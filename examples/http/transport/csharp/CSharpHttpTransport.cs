using System.Collections.Generic;
using System.Linq;
using System.Net.Http;
using System.Threading;
using System.Threading.Tasks;
using Transport;

namespace TransportChecks;

// The C# HttpTransport. HttpClient sends and reads on sockets without holding a thread, so every fetch is an awaited Task.
public sealed class CSharpHttpTransport : HttpTransport
{
    private readonly HttpClient client = new HttpClient { Timeout = System.TimeSpan.FromSeconds(5) };

    public async Task<HttpReply> FetchAsync(HttpRequest input, byte[]? body, CancellationToken cancellationToken = default)
    {
        using var request = new HttpRequestMessage(new HttpMethod(input.Method), input.Url);

        if (body != null)
        {
            request.Content = new ByteArrayContent(body);
        }

        foreach (var field in input.Headers)
        {
            request.Headers.TryAddWithoutValidation(field.Name, field.Value);
        }

        using var response = await client.SendAsync(request, cancellationToken);
        var data = await response.Content.ReadAsByteArrayAsync(cancellationToken);
        var headers = new List<HttpHeader>();

        foreach (var field in response.Headers.Concat(response.Content.Headers))
        {
            headers.AddRange(field.Value.Select(value => new HttpHeader(field.Key, value)));
        }

        return new HttpReply((int)response.StatusCode, headers, data);
    }
}
