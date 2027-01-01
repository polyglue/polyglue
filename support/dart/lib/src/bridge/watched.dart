/// What a watch waits for: the end of an operation, the next item of a stream, or the reader of a stream that asks for more.
enum Watched { operation, item, demand }
