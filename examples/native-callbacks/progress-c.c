#include "progress-c.h"

#include <polyglue/executor.h>
#include <polyglue/service.h>
#include <stdint.h>
#include <transfers/downloader.h>
#include <transfers/inspect.h>
#include <transfers/plan.h>
#include <transfers/progress.h>
#include <transfers/receipt.h>
#include <transfers/survey.h>
#include <transfers/task.h>

static _Thread_local int ownerThread = 0;
static polyglue_token keptProgress = POLYGLUE_TOKEN_INIT;
static int cProgressCalls = 0;
static polyglue_token callerAttachment = POLYGLUE_TOKEN_INIT;
static polyglue_token downloader = POLYGLUE_TOKEN_INIT;
static polyglue_token progress = POLYGLUE_TOKEN_INIT;
static polyglue_token inspect = POLYGLUE_TOKEN_INIT;
static polyglue_token survey = POLYGLUE_TOKEN_INIT;

static uint8_t transfers_check_is_current(void* cookie) {
    (void)cookie;
    return ownerThread ? 1 : 0;
}

static polyglue_status transfers_check_progress(void* cookie, int64_t done, int64_t total, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    (void)done;
    (void)total;
    ++cProgressCalls;
    const uint8_t goesOn = 1;
    return polyglue_submit(reply, &goesOn, sizeof(goesOn), details);
}

// Reads the total of the receipt the downloader lends for this call.
static polyglue_status transfers_check_inspect(void* cookie, polyglue_token receipt, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int64_t total = 0;
    const polyglue_status status = transfers_receipt_total(receipt, &total, details);

    if (status != POLYGLUE_OK) {
        return status;
    }

    const uint8_t accepted = total == 4 ? 1 : 0;
    return polyglue_submit(reply, &accepted, sizeof(accepted), details);
}

// Counts the steps the progress callback the downloader lends for this call accepts.
static polyglue_status transfers_check_survey(void* cookie, int64_t size, polyglue_token lentProgress, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int64_t done = 0;
    uint8_t goesOn = 1;

    while (done < size && goesOn) {
        const polyglue_status status = transfers_progress_call(lentProgress, done + 1, size, &goesOn, details);

        if (status != POLYGLUE_OK) {
            return status;
        }

        done += goesOn ? 1 : 0;
    }

    // The reference stays, but the loan ends with this call.
    const polyglue_status kept = polyglue_provider_retain(lentProgress, &keptProgress, details);

    if (kept != POLYGLUE_OK) {
        return kept;
    }

    return polyglue_submit(reply, &done, sizeof(done), details);
}

int transfers_check_c_caller_open(void) {
    static const polyglue_executor caller = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, NULL, transfers_check_is_current, NULL};
    polyglue_token context = POLYGLUE_TOKEN_INIT;
    ownerThread = 1;
    int failures = 0;
    failures += polyglue_runtime_context(&context, NULL) != POLYGLUE_OK;
    failures += polyglue_context_attach(context, &caller, POLYGLUE_ENTRY_OWNER_THREAD, &callerAttachment, NULL) != POLYGLUE_OK;
    failures += polyglue_service_get(polyglue_service("transfers.Downloader"), &downloader, NULL) != POLYGLUE_OK;
    failures += transfers_progress_implement(transfers_check_progress, NULL, NULL, &callerAttachment, &progress, NULL) != POLYGLUE_OK;
    failures += transfers_inspect_implement(transfers_check_inspect, NULL, NULL, &callerAttachment, &inspect, NULL) != POLYGLUE_OK;
    failures += transfers_survey_implement(transfers_check_survey, NULL, NULL, &callerAttachment, &survey, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

int transfers_check_c_caller_run(void) {
    int64_t done = 0;
    int32_t status = POLYGLUE_OK;
    int failures = 0;
    failures += transfers_downloader_run(downloader, 3, progress, &done, NULL) != POLYGLUE_OK || done != 3 || cProgressCalls != 3;
    failures += transfers_downloader_elsewhere(downloader, progress, &status, NULL) != POLYGLUE_OK || status != POLYGLUE_WRONG_EXECUTOR || cProgressCalls != 3;

    uint8_t audited = 0;
    failures += transfers_downloader_audit(downloader, 4, inspect, &audited, NULL) != POLYGLUE_OK || audited != 1;
    int64_t maybe = 0;
    failures += transfers_downloader_maybe(downloader, 2, NULL, &maybe, NULL) != POLYGLUE_OK || maybe != -1;
    failures += transfers_downloader_maybe(downloader, 2, &progress, &maybe, NULL) != POLYGLUE_OK || maybe != 2;
    int64_t surveyed = 0;
    failures += transfers_downloader_survey(downloader, 4, survey, &surveyed, NULL) != POLYGLUE_OK || surveyed != 3;
    uint8_t stale = 0;
    failures += transfers_progress_call(keptProgress, 1, 4, &stale, NULL) != POLYGLUE_STALE_HANDLE;
    polyglue_provider_clear(&keptProgress);

    const polyglue_bytes_view name = polyglue_text("fetch");
    const transfers_task task = {name, progress, NULL};
    int64_t started = 0;
    failures += transfers_downloader_start(downloader, task, &started, NULL) != POLYGLUE_OK || started != 1;
    const transfers_plan plan = {TRANSFERS_PLAN_PACED, &progress};
    int64_t charted = 0;
    failures += transfers_downloader_chart(downloader, plan, &charted, NULL) != POLYGLUE_OK || charted != 1;
    const polyglue_map board = {&name, &progress, 1};
    int64_t boarded = 0;
    failures += transfers_downloader_board(downloader, board, &boarded, NULL) != POLYGLUE_OK || boarded != 1;

    // The downloader keeps the task, the plan, the board and their C progress callback, so it forgets them before the C attachment closes.
    failures += transfers_downloader_forget(downloader, NULL) != POLYGLUE_OK;

    polyglue_token pacer = POLYGLUE_TOKEN_INIT;
    uint8_t goesOn = 0;
    uint8_t repeats = 1;
    uint8_t stops = 1;
    failures += transfers_downloader_pacer(downloader, 2, &pacer, NULL) != POLYGLUE_OK;
    failures += transfers_progress_call(pacer, 1, 3, &goesOn, NULL) != POLYGLUE_OK || goesOn != 1;
    failures += transfers_progress_call(pacer, 1, 3, &repeats, NULL) != POLYGLUE_OK || repeats != 0;
    failures += transfers_progress_call(pacer, 2, 3, &stops, NULL) != POLYGLUE_OK || stops != 0;
    failures += polyglue_provider_release(pacer, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

int transfers_check_c_caller_run_without_progress(void) {
    int64_t done = 0;
    const polyglue_token empty = POLYGLUE_TOKEN_INIT;
    return transfers_downloader_run(downloader, 1, empty, &done, NULL) == POLYGLUE_INVALID_ARGUMENT ? 0 : 1;
}

int transfers_check_c_caller_close(void) {
    int failures = 0;
    failures += polyglue_provider_release(progress, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(inspect, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(survey, NULL) != POLYGLUE_OK;
    failures += polyglue_provider_release(downloader, NULL) != POLYGLUE_OK;
    failures += polyglue_attachment_close(callerAttachment, NULL) != POLYGLUE_OK;
    failures += polyglue_attachment_release(callerAttachment, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}
