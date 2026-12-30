#include "../src/dsp/PsolaPendingGrainQueue.h"

#include <cstdio>

int main()
{
    int failures = 0;
    const auto check = [&failures](bool ok, const char* label)
    {
        std::printf("%s %s\n", ok ? "PASS" : "FAIL", label);
        if (!ok) ++failures;
    };

    tunex::PsolaPendingGrainQueue::Event storage[4]{};
    tunex::PsolaPendingGrainQueue queue;
    check(queue.configure(storage, 4), "configures caller-owned pending event storage");

    const tunex::PsolaPendingGrainQueue::Event events[] = {
        {150, 200, 40.0f, 2.0f},
        {200, 200, 40.0f, 2.0f},
        {250, 300, 40.0f, 2.0f}
    };
    check(queue.enqueue(events, 3) && queue.size() == 3,
          "queues ordered synthesis events without allocation");

    tunex::PsolaPendingGrainQueue::Event event;
    check(!queue.popReady(239, event) && queue.size() == 3,
          "waits until the complete right-hand source grain is available");
    check(queue.popReady(240, event) && event.synthesisSample == 150 &&
          event.sourceCenter == 200,
          "releases the first event at its exact lookahead boundary");
    check(queue.popReady(240, event) && event.synthesisSample == 200,
          "preserves FIFO order for events sharing a source grain");
    check(!queue.popReady(339, event),
          "holds the next event until its own source lookahead is ready");
    check(queue.popReady(340, event) && event.synthesisSample == 250,
          "releases the next source grain when its lookahead arrives");

    const tunex::PsolaPendingGrainQueue::Event unordered[] = {
        {400, 500, 40.0f, 1.0f},
        {399, 600, 40.0f, 1.0f}
    };
    check(!queue.enqueue(unordered, 2) && queue.empty(),
          "rejects unordered events atomically");

    const tunex::PsolaPendingGrainQueue::Event invalid[] = {
        {500, 500, 40.0f, 8.0f}
    };
    check(!queue.enqueue(invalid, 1),
          "rejects invalid pitch ratios");

    const tunex::PsolaPendingGrainQueue::Event full[] = {
        {600, 700, 40.0f, 1.0f},
        {700, 800, 40.0f, 1.0f},
        {800, 900, 40.0f, 1.0f},
        {900, 1000, 40.0f, 1.0f},
        {1000, 1100, 40.0f, 1.0f}
    };
    check(!queue.enqueue(full, 5) && queue.empty(),
          "rejects a batch larger than queue capacity without partial writes");

    check(queue.enqueue(events, 3), "queue accepts events again after rejection");
    queue.reset();
    check(queue.empty() && !queue.popReady(10000, event),
          "reset discards pending events");

    std::printf("\n%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
