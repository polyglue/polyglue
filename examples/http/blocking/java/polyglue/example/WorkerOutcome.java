package polyglue.example;

import java.math.BigInteger;
import sample.blocking.BlockingReply;

/** What the worker saw: its native thread before and after the blocking call, and the reply. */
record WorkerOutcome(BigInteger before, BigInteger after, BlockingReply reply) {}
