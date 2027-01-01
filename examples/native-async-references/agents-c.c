#include <agents/agent.h>
#include <agents/broker.h>
#include <agents/crew.h>
#include <agents/gap.h>
#include <agents/lead.h>
#include <agents/team.h>
#include <polyglue/async.h>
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

static const polyglue_token empty = POLYGLUE_TOKEN_INIT;

static int agentsDestroyed = 0;

/* The name of an agent is its cookie. */
static polyglue_status agent_name(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    const polyglue_bytes_view name = polyglue_text(cookie);
    return polyglue_submit(reply, &name, sizeof(name), details);
}

static void destroy_agent(void* cookie) {
    (void)cookie;
    ++agentsDestroyed;
}

static polyglue_token create_agent(char* name) {
    static const agents_agent_table table = {agent_name};
    polyglue_token agent = POLYGLUE_TOKEN_INIT;
    CHECK(agents_agent_implement(&table, name, destroy_agent, NULL, &agent, NULL) == POLYGLUE_OK);
    return agent;
}

static int is_named(polyglue_token agent, const char* expected) {
    polyglue_bytes_view name = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(agents_agent_name(agent, &name, &owner, NULL) == POLYGLUE_OK);
    const int matches = name.size == strlen(expected) && memcmp(name.data, expected, (size_t)name.size) == 0;
    polyglue_value_clear(&owner);
    return matches;
}

/* Answers a call at once. The runtime copies the result and keeps the agents inside it. */
static polyglue_status answer(polyglue_completion completion, const void* result, uint64_t size, polyglue_error_details** details) {
    CHECK(polyglue_async_complete(completion, result, size, NULL) == POLYGLUE_OK);
    return polyglue_async_end(completion, details);
}

/* The broker always finds the same agent, whose token is its cookie. */
static polyglue_status hire(void* cookie, polyglue_bytes_view name, polyglue_completion completion, polyglue_error_details** details) {
    (void)name;
    return answer(completion, cookie, sizeof(polyglue_token), details);
}

static polyglue_status introduce(void* cookie, polyglue_token agent, polyglue_bytes_view greeting, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    CHECK(is_named(agent, "Ada"));
    return answer(completion, &greeting, sizeof(greeting), details);
}

/* The crew answers later, so the call must keep the agents it was given after the caller released them. */
typedef struct Gathering {
    polyglue_completion completion;
    polyglue_list agents;
} Gathering;

static polyglue_status gather(void* cookie, polyglue_list agents, polyglue_completion completion, polyglue_error_details** details) {
    (void)details;
    Gathering* gathering = cookie;
    gathering->completion = completion;
    gathering->agents = agents;
    return POLYGLUE_OK;
}

static void finish_gathering(const Gathering* gathering) {
    const polyglue_token* agents = gathering->agents.items;
    CHECK(gathering->agents.count == 1 && is_named(agents[0], "Bo"));
    CHECK(answer(gathering->completion, &gathering->agents, sizeof(gathering->agents), NULL) == POLYGLUE_OK);
}

static polyglue_status form(void* cookie, agents_team team, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    return answer(completion, &team, sizeof(team), details);
}

static polyglue_status pick(void* cookie, const polyglue_token* agent, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    return answer(completion, &agent, sizeof(agent), details);
}

static polyglue_status roster(void* cookie, polyglue_map agents, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    return answer(completion, &agents, sizeof(agents), details);
}

static polyglue_status settle(void* cookie, polyglue_result team, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    return answer(completion, &team, sizeof(team), details);
}

static polyglue_status assign(void* cookie, agents_lead lead, polyglue_completion completion, polyglue_error_details** details) {
    (void)cookie;
    return answer(completion, &lead, sizeof(lead), details);
}

/* Takes the result of a finished operation and releases the operation, so only the owner keeps the result. */
static void take(polyglue_token* operation, void* result, uint64_t size, polyglue_token* owner) {
    CHECK(polyglue_async_take(*operation, result, size, owner, NULL) == POLYGLUE_OK);
    CHECK(polyglue_async_operation_release(*operation, NULL) == POLYGLUE_OK);
    *operation = empty;
}

static void check_broker(void) {
    static const agents_broker_table table = {hire, introduce};
    polyglue_token ada = create_agent("Ada");
    polyglue_token broker = POLYGLUE_TOKEN_INIT;
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(agents_broker_implement(&table, &ada, NULL, NULL, &broker, NULL) == POLYGLUE_OK);

    polyglue_token hired = POLYGLUE_TOKEN_INIT;
    CHECK(agents_broker_hire(broker, polyglue_text("Ada"), &operation, NULL) == POLYGLUE_OK);
    take(&operation, &hired, sizeof(hired), NULL);
    CHECK(is_named(hired, "Ada"));
    polyglue_provider_clear(&hired);

    polyglue_bytes_view greeting = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    CHECK(agents_broker_introduce(broker, ada, polyglue_text("Hello"), &operation, NULL) == POLYGLUE_OK);
    take(&operation, &greeting, sizeof(greeting), &owner);
    CHECK(greeting.size == 5 && memcmp(greeting.data, "Hello", 5) == 0);
    polyglue_value_clear(&owner);

    CHECK(agents_broker_introduce(broker, empty, polyglue_text("Hello"), &operation, NULL) == POLYGLUE_INVALID_ARGUMENT);
    CHECK(polyglue_provider_is_empty(operation));

    CHECK(polyglue_provider_release(broker, NULL) == POLYGLUE_OK && agentsDestroyed == 0);
    CHECK(polyglue_provider_release(ada, NULL) == POLYGLUE_OK && agentsDestroyed == 1);
}

/* The arguments and then the result keep the agent after the caller released it, until the caller releases the result. */
static void check_gathering(polyglue_token crew, const Gathering* gathering) {
    polyglue_token bo = create_agent("Bo");
    const polyglue_list agents = {&bo, 1};
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    CHECK(agents_crew_gather(crew, agents, &operation, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(bo, NULL) == POLYGLUE_OK && agentsDestroyed == 1);
    finish_gathering(gathering);

    polyglue_list gathered = {NULL, 0};
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    take(&operation, &gathered, sizeof(gathered), &owner);
    CHECK(gathered.count == 1 && is_named(*(const polyglue_token*)gathered.items, "Bo") && agentsDestroyed == 1);
    polyglue_value_clear(&owner);
    CHECK(agentsDestroyed == 2);
}

/* Records, optional values, maps, results and variants carry an agent through an async call. */
static void check_values(polyglue_token crew) {
    polyglue_token cy = create_agent("Cy");
    polyglue_token operation = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;

    const agents_team night = {cy, polyglue_text("night")};
    agents_team team = {POLYGLUE_TOKEN_INIT, {NULL, 0}};
    CHECK(agents_crew_form(crew, night, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &team, sizeof(team), &owner);
    CHECK(is_named(team.lead, "Cy") && team.name.size == 5 && memcmp(team.name.data, "night", 5) == 0);
    polyglue_value_clear(&owner);

    const polyglue_token* picked = NULL;
    CHECK(agents_crew_pick(crew, &cy, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &picked, sizeof(picked), &owner);
    CHECK(picked != NULL && is_named(*picked, "Cy"));
    polyglue_value_clear(&owner);
    CHECK(agents_crew_pick(crew, NULL, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &picked, sizeof(picked), &owner);
    CHECK(picked == NULL);
    polyglue_value_clear(&owner);

    const polyglue_bytes_view desk = polyglue_text("desk");
    const polyglue_map desks = {&desk, &cy, 1};
    polyglue_map board = {NULL, NULL, 0};
    CHECK(agents_crew_roster(crew, desks, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &board, sizeof(board), &owner);
    CHECK(board.count == 1 && is_named(*(const polyglue_token*)board.values, "Cy"));
    polyglue_value_clear(&owner);

    const agents_gap missing = AGENTS_GAP_MISSING;
    const polyglue_result success = {0, &night};
    const polyglue_result failure = {1, &missing};
    polyglue_result settled = {0, NULL};
    CHECK(agents_crew_settle(crew, success, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &settled, sizeof(settled), &owner);
    CHECK(settled.failed == 0 && is_named(((const agents_team*)settled.value)->lead, "Cy"));
    polyglue_value_clear(&owner);
    CHECK(agents_crew_settle(crew, failure, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &settled, sizeof(settled), &owner);
    CHECK(settled.failed == 1 && *(const agents_gap*)settled.value == AGENTS_GAP_MISSING);
    polyglue_value_clear(&owner);

    const agents_lead solo = {AGENTS_LEAD_SOLO, &cy};
    agents_lead lead = {AGENTS_LEAD_VACANT, NULL};
    CHECK(agents_crew_assign(crew, solo, &operation, NULL) == POLYGLUE_OK);
    take(&operation, &lead, sizeof(lead), &owner);
    CHECK(lead.tag == AGENTS_LEAD_SOLO && is_named(*(const polyglue_token*)lead.value, "Cy"));
    polyglue_value_clear(&owner);

    CHECK(polyglue_provider_release(cy, NULL) == POLYGLUE_OK && agentsDestroyed == 3);
}

int main(void) {
    static const agents_crew_table table = {gather, form, pick, roster, settle, assign};
    Gathering gathering = {0};
    polyglue_token crew = POLYGLUE_TOKEN_INIT;
    check_broker();
    CHECK(agents_crew_implement(&table, &gathering, NULL, NULL, &crew, NULL) == POLYGLUE_OK);
    check_gathering(crew, &gathering);
    check_values(crew);
    CHECK(polyglue_provider_release(crew, NULL) == POLYGLUE_OK);
    puts("C async references passed");
    return 0;
}
