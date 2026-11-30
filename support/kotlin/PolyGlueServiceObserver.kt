package polyglue.support

/** Receives the change signals of one service slot on the thread that changed it. */
internal fun interface PolyGlueServiceObserver {
    fun signal()
}
