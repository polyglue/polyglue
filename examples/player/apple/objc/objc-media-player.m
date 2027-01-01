#import "objc-media-player.h"

#import <polyglue/objc/error.h>
#import "player-player-status.h"

@implementation ObjcMediaPlayer {
    NSString *storedUrl;
    AVAudioPlayer *storedPlayer;
    float storedVolume;
}

- (instancetype)init {
    self = [super init];

    if (self) {
        storedVolume = 1;
    }

    return self;
}

- (BOOL)load:(NSString *)url error:(NSError **)error {
    NSURL *source = [NSURL URLWithString:url];

    if (source == nil) {
        *error = [NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusInvalidArgument userInfo:nil];
        return NO;
    }

    AVAudioPlayer *player = [[AVAudioPlayer alloc] initWithContentsOfURL:source error:error];

    if (player == nil) {
        return NO;
    }

    if (![player prepareToPlay]) {
        *error = [NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusProviderFailed userInfo:nil];
        return NO;
    }

    @synchronized(self) {
        storedUrl = [url copy];
        storedPlayer = player;
        storedPlayer.volume = storedVolume;
    }

    return YES;
}

- (BOOL)playWithError:(NSError **)error {
    BOOL started = NO;

    @synchronized(self) {
        started = [storedPlayer play];
    }

    if (!started) {
        *error = [NSError errorWithDomain:PolyGlueErrorDomain code:PolyGlueStatusInvalidState userInfo:nil];
        return NO;
    }

    return YES;
}

- (BOOL)pauseWithError:(NSError **)error {
    (void)error;

    @synchronized(self) {
        [storedPlayer pause];
    }

    return YES;
}

- (BOOL)seek:(double)position error:(NSError **)error {
    (void)error;

    @synchronized(self) {
        storedPlayer.currentTime = position;
    }

    return YES;
}

- (BOOL)setVolume:(float)volume error:(NSError **)error {
    (void)error;

    @synchronized(self) {
        storedVolume = volume;
        storedPlayer.volume = volume;
    }

    return YES;
}

- (PKPlayerStatus *)statusWithError:(NSError **)error {
    (void)error;

    @synchronized(self) {
        return [[PKPlayerStatus alloc] initWithUrl:storedUrl playing:storedPlayer.playing position:storedPlayer.currentTime length:storedPlayer.duration volume:storedVolume];
    }
}
@end
