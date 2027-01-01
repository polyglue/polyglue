package polyglue.support;

import java.util.concurrent.Flow;

/** A subscription that never started has nothing to request or cancel. */
final class RefusedSubscription implements Flow.Subscription {
    @Override
    public void request(long count) {}

    @Override
    public void cancel() {}
}
