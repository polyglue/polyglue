@import PlayerKit;

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#import "ObjcDeviceName.h"
#import "ObjcMediaPlayer.h"
#include "player-core.h"

static void require(BOOL condition, const char *message) {
    if (!condition) {
        fprintf(stderr, "%s\n", message);
        abort();
    }
}

static void awaitSignal(dispatch_semaphore_t changed) {
    require(dispatch_semaphore_wait(changed, dispatch_time(DISPATCH_TIME_NOW, 5 * (int64_t)NSEC_PER_SEC)) == 0, "An observer must hear the change");
}

static NSURL *writeTone(void) {
    const int sampleRate = 8000;
    const int samples = sampleRate / 2;
    NSMutableData *data = [NSMutableData data];
    const uint32_t riffSize = 36 + samples * 2;
    const uint32_t formatSize = 16;
    const uint16_t format = 1;
    const uint16_t channels = 1;
    const uint32_t rate = sampleRate;
    const uint32_t byteRate = sampleRate * 2;
    const uint16_t blockAlign = 2;
    const uint16_t bits = 16;
    const uint32_t dataSize = samples * 2;
    [data appendBytes:"RIFF" length:4];
    [data appendBytes:&riffSize length:4];
    [data appendBytes:"WAVEfmt " length:8];
    [data appendBytes:&formatSize length:4];
    [data appendBytes:&format length:2];
    [data appendBytes:&channels length:2];
    [data appendBytes:&rate length:4];
    [data appendBytes:&byteRate length:4];
    [data appendBytes:&blockAlign length:2];
    [data appendBytes:&bits length:2];
    [data appendBytes:"data" length:4];
    [data appendBytes:&dataSize length:4];

    for (int index = 0; index < samples; ++index) {
        const int16_t sample = (int16_t)(sin(index * 440.0 * 2 * M_PI / sampleRate) * 8000);
        [data appendBytes:&sample length:2];
    }

    NSURL *file = [NSURL fileURLWithPath:[NSTemporaryDirectory() stringByAppendingPathComponent:@"polyglue-player-objc.wav"]];
    require([data writeToURL:file atomically:YES], "The tone file must be written");
    return file;
}

int main(void) {
    @autoreleasepool {
        NSError *error = nil;
        require(player_core_start() == POLYGLUE_OK, "The C++ core starts");

        id<PKMediaPlayer> player = [PKMediaPlayerService getWithError:&error];
        dispatch_semaphore_t changed = dispatch_semaphore_create(0);
        dispatch_queue_t queue = dispatch_queue_create("polyglue.player.changes", DISPATCH_QUEUE_SERIAL);
        PolyGlueObjcServiceObservation *observation = [PKMediaPlayerService observeOnQueue:queue
                                                                                   handler:^{
                                                                                     dispatch_semaphore_signal(changed);
                                                                                   }
                                                                                     error:&error];
        require(player != nil && observation != nil, "Objective-C gets and observes the service");

        require([player load:@"file:///music/song.mp3" error:&error] && [player playWithError:&error], "The C++ silent player plays");
        PKPlayerStatus *silent = [player statusWithError:&error];
        require(silent.playing && silent.length == 180, "The C++ silent player answers first");
        awaitSignal(changed);

        NSURL *tone = writeTone();
        require([PKMediaPlayerService set:[[ObjcMediaPlayer alloc] init] error:&error], "Objective-C sets its player");
        awaitSignal(changed);
        require(player_core_play(tone.absoluteString.UTF8String) == POLYGLUE_OK, "C++ plays the URL on the Objective-C player");

        PKPlayerStatus *playing = [player statusWithError:&error];
        require(playing.playing && [playing.url isEqualToString:tone.absoluteString] && playing.length > 0.4, "Objective-C reads the state C++ caused");

        double position = -1;
        require(player_core_position(&position) == POLYGLUE_OK && position >= 0, "C++ reads the Objective-C player's position");
        require([player setVolume:0.25f error:&error] && [player pauseWithError:&error], "Objective-C controls its player");
        PKPlayerStatus *paused = [player statusWithError:&error];
        require(!paused.playing && paused.volume == 0.25f, "The paused state is visible");

        require([PKMediaPlayerService clearWithError:&error], "Objective-C clears the service");
        [observation close];

        // C++ asks first, so the class the IDL names is created on that call, once, and Objective-C then reaches the same object.
        require(ObjcDeviceName.created == 0 && player_core_device_name_is("Objective-C device 1") == POLYGLUE_OK, "C++ reaches the device name created on its first call");
        require(player_core_device_name_is("Objective-C device 1") == POLYGLUE_OK && ObjcDeviceName.created == 1, "The device name is created once");
        id<PKDeviceName> device = [PKDeviceNameService getWithError:&error];
        require([[device nameWithError:&error] isEqualToString:@"Objective-C device 1"], "Objective-C reaches the device name C++ created");
        require(player_core_recorder_failure("The Objective-C class ObjcRecorder named for player.Recorder is not in the app") == POLYGLUE_MISSING_SERVICE, "A missing class names itself in the failure");
        puts("Objective-C media player passed");
    }

    return 0;
}
