package polyglue.support.kotlin

import kotlinx.coroutines.channels.Channel

// Native code calls signal() when a watched subscription has an event, from any thread, and the collector waits on the channel.
internal class StreamWake(private val events: Channel<Unit>) {
    fun signal() {
        events.trySend(Unit)
    }
}
