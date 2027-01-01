#include "review-c.h"

#include <polyglue/async.h>
#include <polyglue/service.h>
#include <stdint.h>
#include <transfers/approve.h>
#include <transfers/reviewer.h>

// Remembers the step it is asked about, and the check answers it later.
typedef struct pending_step {
    int64_t done;
    int asked;
    int destroyed;
    polyglue_completion completion;
} pending_step;

static polyglue_status review_step(void* cookie, int64_t done, int64_t total, polyglue_completion completion, polyglue_error_details** details) {
    (void)total;
    (void)details;
    pending_step* step = cookie;
    step->done = done;
    step->completion = completion;
    ++step->asked;
    return POLYGLUE_OK;
}

static void forget_step(void* cookie) {
    ++((pending_step*)cookie)->destroyed;
}

static int answer(const pending_step* step, uint8_t approved) {
    int failures = 0;
    failures += polyglue_async_complete(step->completion, &approved, sizeof(approved), NULL) != POLYGLUE_OK;
    failures += polyglue_async_end(step->completion, NULL) != POLYGLUE_OK;
    return failures;
}

int transfers_review_c_caller(void) {
    pending_step step = {0};
    polyglue_token reviewer = POLYGLUE_TOKEN_INIT;
    polyglue_token approve = POLYGLUE_TOKEN_INIT;
    polyglue_token outcome = POLYGLUE_TOKEN_INIT;
    polyglue_token approver = POLYGLUE_TOKEN_INIT;
    polyglue_token asked = POLYGLUE_TOKEN_INIT;
    uint8_t approved = 0;
    uint8_t refused = 1;
    int32_t late = 0;
    int failures = 0;
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    failures += polyglue_service_get(polyglue_service("transfers.Reviewer"), &reviewer, NULL) != POLYGLUE_OK;
    failures += transfers_approve_implement(review_step, &step, forget_step, NULL, &approve, NULL) != POLYGLUE_OK;

    // An empty callback is refused before the reviewer sees it.
    failures += transfers_reviewer_upload(reviewer, 1, empty, &asked, NULL) != POLYGLUE_INVALID_ARGUMENT || !polyglue_provider_is_empty(asked);

    // The step starts inside the call and answers after it, when the callback of the call no longer starts anything.
    failures += transfers_reviewer_begin(reviewer, 7, approve, NULL) != POLYGLUE_OK || step.asked != 1 || step.done != 7;
    failures += polyglue_provider_release(approve, NULL) != POLYGLUE_OK || step.destroyed != 0;
    failures += transfers_reviewer_late(reviewer, &late, NULL) != POLYGLUE_OK || late != POLYGLUE_STALE_HANDLE || step.asked != 1;
    failures += transfers_reviewer_outcome(reviewer, &outcome, NULL) != POLYGLUE_OK;
    failures += answer(&step, 1);

    // A thread of the reviewer completes the outcome.
    while (polyglue_async_take(outcome, &approved, sizeof(approved), NULL, NULL) == POLYGLUE_NOT_READY) {
    }

    failures += approved != 1 || step.destroyed != 1;
    failures += polyglue_async_operation_release(outcome, NULL) != POLYGLUE_OK;

    failures += transfers_reviewer_approver(reviewer, 2, &approver, NULL) != POLYGLUE_OK;
    failures += transfers_approve_call(approver, 3, 3, &asked, NULL) != POLYGLUE_OK;
    failures += polyglue_async_take(asked, &refused, sizeof(refused), NULL, NULL) != POLYGLUE_OK || refused != 0;
    failures += polyglue_async_operation_release(asked, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(approver, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(reviewer, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
