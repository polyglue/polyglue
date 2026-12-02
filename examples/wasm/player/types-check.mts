import { MediaPlayer, PlayerStatus, ServiceRegistry } from "./bundle/player.mjs";

export function checkTypes() {
    const implementation: MediaPlayer = {
        load() {},
        play() {},
        pause() {},
        seek() {},
        setVolume() {},
        status() {
            return new PlayerStatus(false, 0, 0, 1, { url: null });
        },
    };
    ServiceRegistry.set(MediaPlayer, implementation);
    const player = ServiceRegistry.get(MediaPlayer);
    const position: number = player.status().position;
    const observation = ServiceRegistry.observe(MediaPlayer, () => {});
    // @ts-expect-error The status is a record, not a number.
    const wrong: number = player.status();
    observation.close();
    return position + wrong;
}
