import { BrowserMediaPlayer } from "./browser-media-player.mjs";

function check(condition, message) {
    if (!condition) {
        throw new Error(message);
    }
}

const settle = () => new Promise((resolve) => setTimeout(resolve, 0));

// Half a second of a 440 Hz tone as a WAV data URL, so the browser plays real audio without a media file.
function toneUrl() {
    const sampleRate = 8000;
    const samples = sampleRate / 2;
    const bytes = new Uint8Array(44 + samples * 2);
    const view = new DataView(bytes.buffer);
    const text = (offset, value) => [...value].forEach((character, index) => view.setUint8(offset + index, character.charCodeAt(0)));
    text(0, "RIFF");
    view.setUint32(4, 36 + samples * 2, true);
    text(8, "WAVEfmt ");
    view.setUint32(16, 16, true);
    view.setUint16(20, 1, true);
    view.setUint16(22, 1, true);
    view.setUint32(24, sampleRate, true);
    view.setUint32(28, sampleRate * 2, true);
    view.setUint16(32, 2, true);
    view.setUint16(34, 16, true);
    text(36, "data");
    view.setUint32(40, samples * 2, true);

    for (let index = 0; index < samples; index += 1) {
        view.setInt16(44 + index * 2, Math.round(Math.sin((index * 440 * 2 * Math.PI) / sampleRate) * 8000), true);
    }

    return `data:audio/wav;base64,${btoa(String.fromCharCode(...bytes))}`;
}

function nativePlay(wasm, url) {
    const encoded = new TextEncoder().encode(url);
    const address = wasm._malloc(encoded.length + 1);

    try {
        wasm.HEAPU8.set(encoded, address);
        wasm.HEAPU8[address + encoded.length] = 0;
        return wasm._player_fixture_play(address);
    } finally {
        wasm._free(address);
    }
}

// The C++ core starts with its silent player, and JavaScript controls and watches it. In a browser, JavaScript then sets a real player that C++ also controls.
export async function verifyInterop(createModule, { MediaPlayer, PlayerStatus, loadBindings }) {
    let wasm;
    const { services } = await loadBindings(async (options) => {
        wasm = await createModule(options);
        return wasm;
    });
    check(wasm._player_fixture_start() === 0, "The C++ core starts");

    let signals = 0;
    const observation = services.observe(MediaPlayer, () => {
        signals += 1;
    });
    const player = services.get(MediaPlayer);
    player.load("file:///music/song.mp3");
    player.play();
    player.seek(42);
    const silent = player.status();
    check(silent.playing && silent.position >= 42 && silent.length === 180, "JavaScript controls the C++ silent player");
    await settle();
    check(signals === 3, "Each change of the C++ player signals JavaScript");
    check(wasm._player_fixture_position() >= 42, "C++ reads the position JavaScript set");

    if (typeof Audio === "function") {
        const browserPlayer = new BrowserMediaPlayer(services, MediaPlayer, PlayerStatus);
        services.set(MediaPlayer, browserPlayer);
        const loaded = new Promise((resolve) => browserPlayer.element.addEventListener("loadedmetadata", resolve, { once: true }));
        const url = toneUrl();
        check(nativePlay(wasm, url) === 0, "C++ plays the URL on the browser player");
        await loaded;

        const playing = player.status();
        check(playing.playing && playing.url === url && playing.length > 0.4, "JavaScript reads the state C++ caused");
        check(wasm._player_fixture_position() >= 0, "C++ reads the browser player's position");

        player.setVolume(0.25);
        player.pause();
        const paused = player.status();
        check(!paused.playing && paused.volume === 0.25, "The paused state is visible");
    }

    services.clear(MediaPlayer);
    observation.close();
    player.close();
}
