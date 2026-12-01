#import "ObjcMediaPlayer.h"

@implementation ObjcMediaPlayer {
    NSString *storedUrl;
    AVAudioPlayer *storedPlayer;
}

- (BOOL)load:(NSString *)url error:(NSError **)error {
    NSURL *source = [NSURL URLWithString:url];

    if (source == nil) {
        *error = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidArgument userInfo:nil];
        return NO;
    }

    AVAudioPlayer *player = [[AVAudioPlayer alloc] initWithContentsOfURL:source error:error];

    if (player == nil || ![player prepareToPlay]) {
        return NO;
    }

    @synchronized(self) {
        storedUrl = [url copy];
        storedPlayer = player;
    }

    return [PKMediaPlayerService notifyWithError:error];
}

- (BOOL)playWithError:(NSError **)error {
    BOOL started = NO;

    @synchronized(self) {
        started = [storedPlayer play];
    }

    if (!started) {
        *error = [NSError errorWithDomain:PolyGlueObjcErrorDomain code:PolyGlueStatusInvalidState userInfo:nil];
        return NO;
    }

    return [PKMediaPlayerService notifyWithError:error];
}

- (BOOL)pauseWithError:(NSError **)error {
    @synchronized(self) {
        [storedPlayer pause];
    }

    return [PKMediaPlayerService notifyWithError:error];
}

- (BOOL)seek:(double)position error:(NSError **)error {
    @synchronized(self) {
        storedPlayer.currentTime = position;
    }

    return [PKMediaPlayerService notifyWithError:error];
}

- (BOOL)setVolume:(float)volume error:(NSError **)error {
    @synchronized(self) {
        storedPlayer.volume = volume;
    }

    return [PKMediaPlayerService notifyWithError:error];
}

- (PKPlayerStatus *)statusWithError:(NSError **)error {
    (void)error;

    @synchronized(self) {
        return [[PKPlayerStatus alloc] initWithUrl:storedUrl playing:storedPlayer.playing position:storedPlayer.currentTime length:storedPlayer.duration volume:storedPlayer == nil ? 1 : storedPlayer.volume];
    }
}
@end
