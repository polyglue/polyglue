#include <player/media-player.h>
#include <player/player-status.h>
#include <polyglue/service.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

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

static polyglue_status player_load(void* cookie, polyglue_bytes_view url, polyglue_error_details** details) {
    c_player* player = cookie;

    if (url.size >= sizeof(player->url)) {
        return polyglue_fail(POLYGLUE_INVALID_ARGUMENT, polyglue_text("The player keeps shorter addresses"), details);
    }

    pthread_mutex_lock(&player->mutex);
    memcpy(player->url, url.data, (size_t)url.size);
    player->url[url.size] = '\0';
    player->loaded = 1;
    player->playing = 0;
    player->position = 0;
    pthread_mutex_unlock(&player->mutex);
    return POLYGLUE_OK;
}

static polyglue_status player_play(void* cookie, polyglue_error_details** details) {
    c_player* player = cookie;
    pthread_mutex_lock(&player->mutex);
    const uint8_t loaded = player->loaded;
    player->playing = loaded;
    pthread_mutex_unlock(&player->mutex);

    return loaded ? POLYGLUE_OK : polyglue_fail(POLYGLUE_INVALID_STATE, polyglue_text("Load a file before you play it"), details);
}

static polyglue_status player_pause(void* cookie, polyglue_error_details** details) {
    (void)details;
    c_player* player = cookie;
    pthread_mutex_lock(&player->mutex);
    player->playing = 0;
    pthread_mutex_unlock(&player->mutex);
    return POLYGLUE_OK;
}

static polyglue_status player_seek(void* cookie, double position, polyglue_error_details** details) {
    (void)details;
    c_player* player = cookie;
    pthread_mutex_lock(&player->mutex);
    player->position = position < 0 ? 0 : position > player->length ? player->length
                                                                    : position;
    pthread_mutex_unlock(&player->mutex);
    return POLYGLUE_OK;
}

static polyglue_status player_set_volume(void* cookie, float volume, polyglue_error_details** details) {
    (void)details;
    c_player* player = cookie;
    pthread_mutex_lock(&player->mutex);
    player->volume = volume < 0 ? 0 : volume > 1 ? 1
                                                 : volume;
    pthread_mutex_unlock(&player->mutex);
    return POLYGLUE_OK;
}

static polyglue_status player_status(void* cookie, polyglue_reply* reply, polyglue_error_details** details) {
    c_player* player = cookie;
    pthread_mutex_lock(&player->mutex);
    const polyglue_bytes_view url = polyglue_text(player->url);
    const player_player_status status = {player->loaded ? &url : NULL, player->playing, player->position, player->length, player->volume};
    const polyglue_status submitted = polyglue_submit(reply, &status, sizeof(status), details);
    pthread_mutex_unlock(&player->mutex);
    return submitted;
}

static void player_destroy(void* cookie) {
    c_player* player = cookie;
    pthread_mutex_destroy(&player->mutex);
    free(player);
}

static const player_media_player_table player_table = {player_load, player_play, player_pause, player_seek, player_set_volume, player_status};

int main(void) {
    static const char url[] = "file:///music/song.mp3";
    const polyglue_service_key key = polyglue_service("player.MediaPlayer");
    polyglue_token self = POLYGLUE_TOKEN_INIT;
    polyglue_token player = POLYGLUE_TOKEN_INIT;
    polyglue_token owner = POLYGLUE_TOKEN_INIT;
    player_player_status status;
    c_player* implementation = calloc(1, sizeof(c_player));
    CHECK(implementation != NULL && pthread_mutex_init(&implementation->mutex, NULL) == 0);
    implementation->length = 180;
    implementation->volume = 1;

    /* C implements the player and sets it as the service. */
    CHECK(player_media_player_implement(&player_table, implementation, player_destroy, NULL, &self, NULL) == POLYGLUE_OK);
    CHECK(polyglue_service_set(key, self, NULL) == POLYGLUE_OK);
    CHECK(polyglue_provider_release(self, NULL) == POLYGLUE_OK);

    /* Any C code gets the service, controls it and reads its status. */
    CHECK(polyglue_service_get(key, &player, NULL) == POLYGLUE_OK);
    CHECK(player_media_player_play(player, NULL) == POLYGLUE_INVALID_STATE);
    CHECK(player_media_player_load(player, polyglue_text(url), NULL) == POLYGLUE_OK);
    CHECK(player_media_player_play(player, NULL) == POLYGLUE_OK);
    CHECK(player_media_player_seek(player, 42, NULL) == POLYGLUE_OK);
    CHECK(player_media_player_status(player, &status, &owner, NULL) == POLYGLUE_OK);
    CHECK(status.playing == 1 && status.position == 42 && status.length == 180);
    CHECK(status.url != NULL && status.url->size == strlen(url) && memcmp(status.url->data, url, strlen(url)) == 0);
    polyglue_value_clear(&owner);

    CHECK(polyglue_service_clear(key, NULL) == POLYGLUE_OK);
    CHECK(player_media_player_play(player, NULL) == POLYGLUE_MISSING_SERVICE);
    CHECK(polyglue_provider_release(player, NULL) == POLYGLUE_OK);
    puts("C media player passed");
    return 0;
}
