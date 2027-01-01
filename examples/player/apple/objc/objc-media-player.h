#pragma once

#import <AVFAudio/AVFAudio.h>
#import "player-media-player.h"

NS_ASSUME_NONNULL_BEGIN

/// Plays audio with AVAudioPlayer. Other languages call it from their own threads, so every method takes the player's lock.
@interface ObjcMediaPlayer : NSObject <PKMediaPlayer>
@end

NS_ASSUME_NONNULL_END
