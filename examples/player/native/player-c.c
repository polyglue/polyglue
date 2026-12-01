#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "polyglue-native.h"

#define CHECK(condition)                                            \
    do {                                                            \
        if (!(condition)) {                                         \
            fprintf(stderr, "Check failed at line %d\n", __LINE__); \
            abort();                                                \
        }                                                           \
    } while (0)

/* The player state. Other languages call the player from their threads, so the mutex guards every field. */
typedef struct c_player {
    pthread_mutex_t mutex;
    char url[256];
    uint8_t loaded;
    uint8_t playing;
    double position;
    double length;
    float volume;
} c_player;

static void announce_change(void) {
    (void)polyglue_service_notify(polyglue_player_interface_media_player_service_key());
}

static polyglue_status POLYGLUE_CALL player_load(void* cookie, polyglue_bytes_view url, polyglue_error_details** details) {
    (void)details;

    c_player* player = (c_player*)cookie;

    if (url.size >= sizeof(player->url)) {
        return POLYGLUE_INVALID_ARGUMENT;
    }

    pthread_mutex_lock(&player->mutex);
    memcpy(player->url, url.data, (size_t)url.size);
    player->url[url.size] = '\0';
    player->loaded = 1;
    player->playing = 0;
    player->position = 0;
    pthread_mutex_unlock(&player->mutex);
    announce_change();
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL player_play(void* cookie, polyglue_error_details** details) {
    (void)details;

    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    const uint8_t loaded = player->loaded;
    player->playing = loaded;
    pthread_mutex_unlock(&player->mutex);

    if (!loaded) {
        return POLYGLUE_INVALID_STATE;
    }

    announce_change();
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL player_pause(void* cookie, polyglue_error_details** details) {
    (void)details;

    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    player->playing = 0;
    pthread_mutex_unlock(&player->mutex);
    announce_change();
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL player_seek(void* cookie, double position, polyglue_error_details** details) {
    (void)details;

    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    player->position = position < 0 ? 0 : position > player->length ? player->length
                                                                    : position;
    pthread_mutex_unlock(&player->mutex);
    announce_change();
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL player_set_volume(void* cookie, float volume, polyglue_error_details** details) {
    (void)details;

    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    player->volume = volume < 0 ? 0 : volume > 1 ? 1
                                                 : volume;
    pthread_mutex_unlock(&player->mutex);
    announce_change();
    return POLYGLUE_OK;
}

static polyglue_status POLYGLUE_CALL player_status(void* cookie, polyglue_submit_polyglue_player_call_media_player_status submit, void* resultCookie, polyglue_error_details** details) {
    (void)details;

    c_player* player = (c_player*)cookie;
    pthread_mutex_lock(&player->mutex);
    const polyglue_player_value_player_status status = {{player->loaded, {(const uint8_t*)player->url, strlen(player->url)}}, player->playing, player->position, player->length, player->volume};
    const polyglue_status submitted = submit(resultCookie, status);
    pthread_mutex_unlock(&player->mutex);
    return submitted;
}

static void POLYGLUE_CALL player_destroy(void* cookie) {
    c_player* player = (c_player*)cookie;
    pthread_mutex_destroy(&player->mutex);
    free(player);
}

static void POLYGLUE_CALL count_signal(void* data) {
    ++*(int*)data;
}

static void POLYGLUE_CALL keep_counter(void* data) {
    (void)data;
}

static const polyglue_player_interface_media_player_table player_table = {{POLYGLUE_ABI_VERSION, sizeof(polyglue_player_interface_media_player_table)}, player_load, player_play, player_pause, player_seek, player_set_volume, player_status};

int main(void) {
    const polyglue_service_key key = polyglue_player_interface_media_player_service_key();
    static const char url[] = "file:///music/song.mp3";
    polyglue_token context = {{0, 0}, 0, 0};
    polyglue_token owner = {{0, 0}, 0, 0};
    polyglue_token player = {{0, 0}, 0, 0};
    polyglue_token observation = {{0, 0}, 0, 0};
    polyglue_owned_polyglue_player_value_player_status status = {0};
    int signals = 0;
    polyglue_notification notification = {&signals, count_signal, keep_counter};
    c_player* implementation = calloc(1, sizeof(c_player));
    CHECK(implementation != NULL && pthread_mutex_init(&implementation->mutex, NULL) == 0);
    implementation->length = 180;
    implementation->volume = 1;

    /* C implements the player and sets it as the service. */
    CHECK(polyglue_runtime_context(&context) == POLYGLUE_OK);
    CHECK(polyglue_player_interface_media_player_bind(context, &player_table, implementation, player_destroy, &owner) == POLYGLUE_OK);
    CHECK(polyglue_service_set(key, owner) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(owner) == POLYGLUE_OK);

    /* Any C code gets the service, controls it and reads its status. */
    CHECK(polyglue_service_get(key, &player) == POLYGLUE_OK);
    CHECK(polyglue_service_observe(context, key, &notification, &observation) == POLYGLUE_OK);
    CHECK(polyglue_player_call_media_player_load(player, (polyglue_bytes_view){(const uint8_t*)url, sizeof(url) - 1}, NULL) == POLYGLUE_OK);
    CHECK(polyglue_player_call_media_player_play(player, NULL) == POLYGLUE_OK);
    CHECK(polyglue_player_call_media_player_seek(player, 42, NULL) == POLYGLUE_OK);
    CHECK(polyglue_player_call_media_player_status(player, &status, NULL) == POLYGLUE_OK);
    CHECK(status.playing == 1 && status.position == 42 && status.length == 180 && signals == 3);
    polyglue_owned_polyglue_player_value_player_status_clear(&status);

    CHECK(polyglue_service_clear(key) == POLYGLUE_OK && signals == 4);
    CHECK(polyglue_player_call_media_player_play(player, NULL) == POLYGLUE_MISSING_SERVICE);
    CHECK(polyglue_service_observation_close(observation) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(player) == POLYGLUE_OK);
    puts("C media player passed");
    return 0;
}
