package polyglue.support

// One take from a native stream: the call status, then for an event its kind, its terminal status and the decoded item.
internal class StreamEvent<out T>(val status: Int, val kind: Int, val terminal: Int, val item: T?)
