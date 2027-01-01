#include <outcomes/fault.h>
#include <outcomes/judge.h>
#include <outcomes/note.h>
#include <outcomes/referee.h>
#include <outcomes/verdict.h>
#include <polyglue/value.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(condition)                                                            \
    do {                                                                            \
        if (!(condition)) {                                                         \
            fprintf(stderr, "Check failed at line %d: %s\n", __LINE__, #condition); \
            abort();                                                                \
        }                                                                           \
    } while (0)

static int32_t failure_of(polyglue_result result) {
    return *(const outcomes_fault*)result.value;
}

static int32_t points_of(polyglue_result result) {
    return *(const int32_t*)result.value;
}

static polyglue_bytes_view text_of(polyglue_result result) {
    return ((const outcomes_note*)result.value)->text;
}

/* The judge adds the points, the note length and 100 for a finished task, and subtracts each failure code. */
static polyglue_status score(void* cookie, polyglue_result points, polyglue_result note, polyglue_result done, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t total = points.failed ? -failure_of(points) : points_of(points);
    total += note.failed ? -failure_of(note) : (int32_t)text_of(note).size;
    total += done.failed ? -failure_of(done) : 100;
    return polyglue_submit(reply, &total, sizeof(total), details);
}

/* The referee doubles successful points and turns a failed note into a Gone failure, keeping a successful note as it is. */
static polyglue_status review(void* cookie, outcomes_verdict verdict, polyglue_reply* reply, polyglue_error_details** details) {
    static const outcomes_fault gone = OUTCOMES_FAULT_GONE;
    (void)cookie;
    const int32_t doubled = verdict.points.failed ? 0 : points_of(verdict.points) * 2;

    if (!verdict.points.failed) {
        verdict.points.value = &doubled;
    }

    if (verdict.note.failed) {
        verdict.note.value = &gone;
    }

    return polyglue_submit(reply, &verdict, sizeof(verdict), details);
}

/* A successful note scores its length, which the caller keeps, and a failure passes through. */
static polyglue_result score_note(polyglue_result note, int32_t* length) {
    if (note.failed) {
        return note;
    }

    *length = (int32_t)text_of(note).size;
    return (polyglue_result){0, length};
}

static polyglue_status pick(void* cookie, const polyglue_result* note, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    int32_t length = 0;
    const polyglue_result scored = note ? score_note(*note, &length) : (polyglue_result){0};
    const polyglue_result* picked = note ? &scored : NULL;
    return polyglue_submit(reply, &picked, sizeof(picked), details);
}

static polyglue_status tally(void* cookie, polyglue_list notes, polyglue_reply* reply, polyglue_error_details** details) {
    (void)cookie;
    const polyglue_result* items = notes.items;
    polyglue_result scores[4];
    int32_t lengths[4];

    if (notes.count > 4) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The referee tallies four notes"), details);
    }

    for (uint64_t index = 0; index < notes.count; index++) {
        scores[index] = score_note(items[index], &lengths[index]);
    }

    const polyglue_list list = {scores, notes.count};
    return polyglue_submit(reply, &list, sizeof(list), details);
}

static void check_judge(void) {
    static const outcomes_judge_table table = {score};
    static const uint8_t broken[] = {0xff};
    const int32_t points = 7;
    const outcomes_note note = {polyglue_text("four")};
    const outcomes_note invalid = {{broken, 1}};
    const outcomes_fault busy = OUTCOMES_FAULT_BUSY;
    const outcomes_fault gone = OUTCOMES_FAULT_GONE;
    const outcomes_fault undeclared = 9;
    const polyglue_result scored = {0, &points};
    const polyglue_result written = {0, &note};
    const polyglue_result done = {0, NULL};
    polyglue_token judge = POLYGLUE_TOKEN_INIT;
    int32_t total = 0;
    CHECK(outcomes_judge_implement(&table, NULL, NULL, NULL, &judge, NULL) == POLYGLUE_OK);
    CHECK(outcomes_judge_score(judge, scored, written, done, &total, NULL) == POLYGLUE_OK && total == 111);
    CHECK(outcomes_judge_score(judge, (polyglue_result){1, &gone}, (polyglue_result){1, &busy}, (polyglue_result){1, &gone}, &total, NULL) == POLYGLUE_OK && total == -5);

    /* An undeclared failure code and invalid UTF-8 in a success value are rejected before the judge runs. */
    CHECK(outcomes_judge_score(judge, (polyglue_result){1, &undeclared}, written, done, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(outcomes_judge_score(judge, scored, (polyglue_result){0, &invalid}, done, &total, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_provider_release(judge, NULL) == POLYGLUE_OK);
}

/* Records, optional values and lists hold results, which the caller lends and the owner of the answer keeps. */
static void check_referee(void) {
    static const outcomes_referee_table table = {review, pick, tally};
    const int32_t points = 21;
    const outcomes_note note = {polyglue_text("four")};
    const outcomes_fault busy = OUTCOMES_FAULT_BUSY;
    const outcomes_fault undeclared = 9;
    const polyglue_result written = {0, &note};
    const polyglue_result failure = {1, &busy};
    polyglue_token referee = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(outcomes_referee_implement(&table, NULL, NULL, NULL, &referee, NULL) == POLYGLUE_OK);

    const outcomes_verdict verdict = {{0, &points}, written};
    outcomes_verdict reviewed;
    CHECK(outcomes_referee_review(referee, verdict, &reviewed, &owner, NULL) == POLYGLUE_OK);
    CHECK(!reviewed.points.failed && points_of(reviewed.points) == 42);
    CHECK(!reviewed.note.failed && text_of(reviewed.note).size == 4 && memcmp(text_of(reviewed.note).data, "four", 4) == 0);
    polyglue_value_clear(&owner);

    const outcomes_verdict failed = {failure, failure};
    CHECK(outcomes_referee_review(referee, failed, &reviewed, &owner, NULL) == POLYGLUE_OK);
    CHECK(reviewed.points.failed && failure_of(reviewed.points) == OUTCOMES_FAULT_BUSY);
    CHECK(reviewed.note.failed && failure_of(reviewed.note) == OUTCOMES_FAULT_GONE);
    polyglue_value_clear(&owner);

    /* A result without its value is rejected before the referee runs. */
    const outcomes_verdict incomplete = {{0, &points}, {0, NULL}};
    CHECK(outcomes_referee_review(referee, incomplete, &reviewed, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);

    const polyglue_result* picked = NULL;
    CHECK(outcomes_referee_pick(referee, &written, &picked, &owner, NULL) == POLYGLUE_OK);
    CHECK(picked != NULL && !picked->failed && points_of(*picked) == 4);
    polyglue_value_clear(&owner);
    CHECK(outcomes_referee_pick(referee, NULL, &picked, &owner, NULL) == POLYGLUE_OK && picked == NULL);
    polyglue_value_clear(&owner);

    const polyglue_result notes[] = {written, failure};
    polyglue_list tallied;
    CHECK(outcomes_referee_tally(referee, (polyglue_list){notes, 2}, &tallied, &owner, NULL) == POLYGLUE_OK && tallied.count == 2);
    const polyglue_result* scores = tallied.items;
    CHECK(!scores[0].failed && points_of(scores[0]) == 4);
    CHECK(scores[1].failed && failure_of(scores[1]) == OUTCOMES_FAULT_BUSY);
    polyglue_value_clear(&owner);

    const polyglue_result rejected = {1, &undeclared};
    CHECK(outcomes_referee_tally(referee, (polyglue_list){&rejected, 1}, &tallied, &owner, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_provider_release(referee, NULL) == POLYGLUE_OK);
}

int main(void) {
    check_judge();
    check_referee();
    puts("C result parameters and fields passed");
    return 0;
}
