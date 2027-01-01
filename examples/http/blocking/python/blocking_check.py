"""Calls the blocking C++ client from an application-owned thread while the main thread keeps a heartbeat. The fixture delays its reply by 0.3 seconds, so the heartbeat proves the call released the interpreter and the main thread never waited on the request."""

import sys
import threading
import time

from blocking.blocking_http_client import BlockingHttpClient
from blocking.blocking_reply import BlockingReply
from blocking.native_thread import NativeThread
from polyglue_support.error import PolyGlueError
from polyglue_support.status import PolyGlueStatus


class BlockingCheck:
    def __init__(self, port: str) -> None:
        self.url = f"http://127.0.0.1:{port}/delay"
        self.client = BlockingHttpClient.create()
        self.reply: BlockingReply | None = None
        self.before = 0
        self.after = 0

    def work(self) -> None:
        self.before = NativeThread.current()
        self.reply = self.client.request_blocking(self.url)
        self.after = NativeThread.current()

    def run(self) -> None:
        main_thread = NativeThread.current()
        worker = threading.Thread(target=self.work)
        worker.start()
        heartbeats = 0

        while worker.is_alive():
            heartbeats += 1
            time.sleep(0.01)

        worker.join()
        reply = self.reply
        same_thread = reply is not None and reply.thread == self.before and self.after == self.before and self.before != main_thread

        if reply is None or reply.status != 200 or reply.body != b"late" or not same_thread or heartbeats < 3:
            raise SystemExit(f"Python blocking worker failed: {reply}, {heartbeats} heartbeats")

        try:
            self.client.request_blocking("http://127.0.0.1:1/delay")
        except PolyGlueError as error:
            if error.status is not PolyGlueStatus.PROVIDER_FAILED or error.message != "The connection was refused":
                raise SystemExit(f"Python blocking worker failed: {error}") from error
        else:
            raise SystemExit("Python blocking worker failed: a refused connection returned")

        print("Python blocking worker passed")


if __name__ == "__main__":
    BlockingCheck(sys.argv[1]).run()
