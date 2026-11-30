// Plays audio with the browser's audio element. JavaScript runs on one thread, so no lock is needed, and the element's events announce every change, including progress.
export class BrowserMediaPlayer {
    #audio = new Audio();
    #url = null;
    #PlayerStatus;

    constructor(services, MediaPlayer, PlayerStatus) {
        this.#PlayerStatus = PlayerStatus;
        const changed = () => services.notify(MediaPlayer);

        for (const event of ["loadedmetadata", "play", "pause", "timeupdate", "volumechange", "ended"]) {
            this.#audio.addEventListener(event, changed);
        }
    }

    get element() {
        return this.#audio;
    }

    load(url) {
        this.#url = url;
        this.#audio.src = url;
        this.#audio.load();
    }

    play() {
        // The element reports a rejected start through its pause event.
        this.#audio.play().catch(() => {});
    }

    pause() {
        this.#audio.pause();
    }

    seek(position) {
        this.#audio.currentTime = position;
    }

    setVolume(volume) {
        this.#audio.volume = Math.min(Math.max(volume, 0), 1);
    }

    status() {
        const length = Number.isFinite(this.#audio.duration) ? this.#audio.duration : 0;
        return new this.#PlayerStatus(!this.#audio.paused, this.#audio.currentTime, length, Math.fround(this.#audio.volume), { url: this.#url });
    }
}
