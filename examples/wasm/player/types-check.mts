import { MediaPlayer, PlayerStatus } from "./bundle/polyglue-wasm.mjs";
import type { Bindings } from "./bundle/polyglue-wasm.mjs";

export function checkTypes(bindings: Bindings) {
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
    bindings.services.set(MediaPlayer, implementation);
    const player = bindings.services.get(MediaPlayer);
    const position: number = player.status().position;
    const observation = bindings.services.observe(MediaPlayer, () => {});
    // @ts-expect-error The status is a record, not a number.
    const wrong: number = player.status();
    observation.close();
    player.close();
    return position + wrong;
}
