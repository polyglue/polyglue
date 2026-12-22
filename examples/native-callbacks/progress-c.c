#include "progress-c.h"

#include <polyglue/executor.h>
#include <stdint.h>

#include "transfers.h"

static _Thread_local int ownerThread = 0;
static int cProgressCalls = 0;
static polyglue_token callerAttachment = {0};
static polyglue_token downloader = {0};
static polyglue_token progress = {0};
static polyglue_token inspect = {0};
static polyglue_token survey = {0};

static uint8_t POLYGLUE_CALL transfers_check_is_current(void* cookie) {
    (void)cookie;
    return ownerThread ? 1 : 0;
}

static polyglue_status POLYGLUE_CALL transfers_check_reject(void* cookie, polyglue_task task) {
    (void)cookie;
    (void)task;
    return POLYGLUE_SCHEDULER_REJECTED;
}

static polyglue_status POLYGLUE_CALL transfers_check_progress(void* cookie, int64_t done, int64_t total, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    (void)done;
    (void)total;
    (void)details;
    ++cProgressCalls;
    *result = 1;
    return POLYGLUE_OK;
}

// Reads the total of the receipt the downloader lends for this call.
static polyglue_status POLYGLUE_CALL transfers_check_inspect(void* cookie, polyglue_token receipt, uint8_t* result, polyglue_error_details** details) {
    (void)cookie;
    int64_t total = 0;
    const polyglue_status status = transfers_receipt_total(receipt, &total, details);
    *result = status == POLYGLUE_OK && total == 4 ? 1 : 0;
    return status;
}

// Counts the steps the progress callback the downloader lends for this call accepts.
static polyglue_status POLYGLUE_CALL transfers_check_survey(void* cookie, int64_t size, polyglue_token lentProgress, int64_t* result, polyglue_error_details** details) {
    (void)cookie;
    int64_t done = 0;
    uint8_t goesOn = 1;

    while (done < size && goesOn) {
        const polyglue_status status = transfers_progress_invoke(lentProgress, done + 1, size, &goesOn, details);

        if (status != POLYGLUE_OK) {
            return status;
        }

        done += goesOn ? 1 : 0;
    }

    *result = done;
    return POLYGLUE_OK;
}

static void POLYGLUE_CALL transfers_check_destroy(void* cookie) {
    (void)cookie;
}

int transfers_check_c_caller_open(void) {
    static const polyglue_executor caller = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_executor)}, NULL, transfers_check_is_current, transfers_check_reject, NULL};
    static const transfers_progress_table table = {{POLYGLUE_ABI_VERSION, sizeof(transfers_progress_table)}, transfers_check_progress};
    static const transfers_inspect_table inspectTable = {{POLYGLUE_ABI_VERSION, sizeof(transfers_inspect_table)}, transfers_check_inspect};
    static const transfers_survey_table surveyTable = {{POLYGLUE_ABI_VERSION, sizeof(transfers_survey_table)}, transfers_check_survey};
    polyglue_token context = {0};
    ownerThread = 1;
    int failures = 0;
    failures += polyglue_runtime_context(&context, NULL) != POLYGLUE_OK;
    failures += polyglue_context_attach(context, &caller, POLYGLUE_ENTRY_OWNER_THREAD, &callerAttachment, NULL) != POLYGLUE_OK;
    failures += polyglue_service_get(transfers_downloader_service_key(), &downloader, NULL) != POLYGLUE_OK;
    failures += transfers_progress_bind(callerAttachment, &table, NULL, transfers_check_destroy, &progress) != POLYGLUE_OK;
    failures += transfers_inspect_bind(callerAttachment, &inspectTable, NULL, transfers_check_destroy, &inspect) != POLYGLUE_OK;
    failures += transfers_survey_bind(callerAttachment, &surveyTable, NULL, transfers_check_destroy, &survey) != POLYGLUE_OK;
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
    failures += transfers_downloader_maybe(downloader, 2, transfers_optional_progress_none(), &maybe, NULL) != POLYGLUE_OK || maybe != -1;
    failures += transfers_downloader_maybe(downloader, 2, transfers_optional_progress_some(progress), &maybe, NULL) != POLYGLUE_OK || maybe != 2;
    int64_t surveyed = 0;
    failures += transfers_downloader_survey(downloader, 4, survey, &surveyed, NULL) != POLYGLUE_OK || surveyed != 3;
    const transfers_task task = {{(const uint8_t*)"fetch", 5}, progress, transfers_optional_progress_none()};
    int64_t started = 0;
    failures += transfers_downloader_start(downloader, task, &started, NULL) != POLYGLUE_OK || started != 1;
    transfers_plan plan = {0};
    plan.tag = TRANSFERS_PLAN_PACED;
    plan.payload.paced = progress;
    int64_t charted = 0;
    failures += transfers_downloader_chart(downloader, plan, &charted, NULL) != POLYGLUE_OK || charted != 1;
    transfers_map_6_string_progress_entry entries[1] = {{{(const uint8_t*)"fetch", 5}, progress}};
    const transfers_map_6_string_progress board = {entries, 1};
    int64_t boarded = 0;
    failures += transfers_downloader_board(downloader, board, &boarded, NULL) != POLYGLUE_OK || boarded != 1;
    // The downloader keeps the task, the plan, the board and their C progress callback, so it forgets them before the C attachment closes.
    failures += transfers_downloader_forget(downloader, NULL) != POLYGLUE_OK;
    polyglue_token pacer = {0};
    uint8_t goesOn = 0;
    uint8_t stops = 1;
    failures += transfers_downloader_pacer(downloader, 2, &pacer, NULL) != POLYGLUE_OK;
    failures += transfers_progress_invoke(pacer, 1, 3, &goesOn, NULL) != POLYGLUE_OK || goesOn != 1;
    failures += transfers_progress_invoke(pacer, 2, 3, &stops, NULL) != POLYGLUE_OK || stops != 0;
    failures += polyglue_provider_release(pacer, NULL) != POLYGLUE_OK;
    return failures == 0 ? 0 : 1;
}

int transfers_check_c_caller_run_without_progress(void) {
    int64_t done = 0;
    const polyglue_token empty = {0};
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
