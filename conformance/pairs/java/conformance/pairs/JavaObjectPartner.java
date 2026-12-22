package conformance.pairs;

import java.util.concurrent.CompletableFuture;
import polyglue.support.PolyGlueStatus;

/** The partner that Java implements for interface references and callbacks. */
final class JavaObjectPartner implements ObjectPartner {
    private Step keptStep;
    private Step lateStep;

    @Override
    public Counter createCounter(String label, int start) {
        return new JavaCounter(label, start);
    }

    @Override
    public NamedCounter createNamed(String label, String owner) {
        return new JavaNamedCounter(label, owner);
    }

    @Override
    public Counter echoCounter(Counter counter) {
        return counter;
    }

    @Override
    public Counter echoNamed(NamedCounter counter) {
        return counter;
    }

    @Override
    public String useCounter(Counter counter, int amount) {
        return counter.label() + ":" + counter.add(amount);
    }

    @Override
    public String useNamed(NamedCounter counter, int amount) {
        return counter.label() + ":" + counter.owner() + ":" + counter.add(amount);
    }

    @Override
    public int callScoped(Step step) {
        lateStep = step;
        return step.invoke(1) + step.invoke(2) + step.invoke(3);
    }

    @Override
    public boolean refusesLateStep() {
        return JavaRecorder.failure(() -> lateStep.invoke(1)) != PolyGlueStatus.Ok;
    }

    @Override
    public void keep(Step step) {
        keptStep = step;
    }

    @Override
    public int callKept(int value) {
        return keptStep.invoke(value);
    }

    @Override
    public void forget() {
        keptStep = null;
    }

    @Override
    public boolean callOnce(Step step, int value) {
        step.invoke(value);
        return JavaRecorder.failure(() -> step.invoke(value)) != PolyGlueStatus.Ok;
    }

    @Override
    public int callFromThread(Step step, int value) {
        CompletableFuture<Integer> answer = new CompletableFuture<>();
        new Thread(() -> answer.completeAsync(() -> step.invoke(value), Runnable::run)).start();
        return answer.join();
    }

    @Override
    public Step createStep(int amount) {
        return value -> value + amount;
    }
}
