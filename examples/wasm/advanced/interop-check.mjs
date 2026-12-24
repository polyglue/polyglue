function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

async function rejects(expected, action, description) {
    try {
        await action();
    } catch (error) {
        check(expected(error), `${description}: received ${error}`);
        return;
    }

    throw new Error(description);
}

// Lets the event loop run once, so pending promise reactions and readiness signals settle.
function turn() {
    return new Promise((resolve) => setTimeout(resolve, 0));
}

// A C++ Dog reaches JavaScript as Resident and casts down, inherited operations work on every view, and a JavaScript Dog crosses where C++ expects an Animal.
function verifyInheritance(api, keeper) {
    const resident = keeper.adopt();
    check(resident.name() === "Rex", "A Resident view calls the C++ Dog");
    const dog = api.Dog.cast(resident);
    check(dog !== null && dog.bark(2) === "woofwoof" && dog.legs() === 4 && dog.name() === "Rex", "A Resident reference casts down to Dog and calls inherited operations");
    check(api.Animal.cast(resident)?.legs() === 4, "The same reference casts to Animal");
    check(api.Dog.cast(null) === null, "A missing reference casts to null");
    const local = { name: () => "Bo", legs: () => 3, bark: () => "yip" };
    check(api.Dog.cast(local) === local && api.Dog.cast({ name: () => "x" }) === null, "A JavaScript object casts only when it implements every operation");
    check(keeper.describe(local) === "Bo has 3 legs", "A JavaScript Dog crosses as an Animal and C++ calls its inherited operation");
    check(resident instanceof api.Resident && !(resident instanceof api.Animal) && dog instanceof api.Dog && dog instanceof api.Animal && dog instanceof api.Resident, "A reference is an instance of its view's class and of every base class");

    // A JavaScript class may extend the class of an interface it implements, and the interface classes themselves cannot be constructed.
    class Puppy extends api.Dog {
        name() {
            return "Pip";
        }

        legs() {
            return 4;
        }

        bark(times) {
            return "arf".repeat(times);
        }
    }

    const puppy = new Puppy();
    check(puppy instanceof api.Animal && keeper.describe(puppy) === "Pip has 4 legs", "A JavaScript class that extends Dog crosses as an Animal");
    check(throwsTypeError(() => new api.Dog()) && throwsTypeError(() => new api.Keeper()), "An interface class cannot be constructed directly");
}

function throwsTypeError(operation) {
    try {
        operation();
        return false;
    } catch (error) {
        return error instanceof TypeError;
    }
}

// Interfaces with async operations inherit: a derived reference runs the async operations it inherits, and a derived JavaScript object keeps its view when it crosses or is stored as a base.
async function verifyAsyncInheritance(api, keeper) {
    const cppLantern = keeper.stormLantern();
    check((await cppLantern.light(5)) === 10 && (await cppLantern.flash()) === "on" && cppLantern.fuel() === 3, "A C++ storm lantern runs its own and its inherited async operations");
    check(api.StormLantern.cast(cppLantern)?.fuel() === 3, "A C++ storm lantern casts to itself");
    check((await cppLantern.lightDimmed(5, true)) === 5 && (await cppLantern.lightDimmed(5, false)) === 10, "A C++ storm lantern runs the overload of its inherited operation under its JavaScript name");

    const lantern = { light: async (minutes) => minutes * 3, lightDimmed: async (minutes, dimmed) => (dimmed ? minutes : minutes * 3), flash: async () => "lit", fuel: () => 2 };
    check(keeper.isStormLantern(lantern) && !keeper.isStormLantern({ light: async (minutes) => minutes }), "A JavaScript storm lantern passed as a lantern binds as a storm lantern");
    api.ServiceRegistry.set(api.Lantern, lantern);
    const stored = api.ServiceRegistry.get(api.Lantern);
    check((await stored.light(4)) === 12 && (await api.StormLantern.cast(stored)?.flash()) === "lit", "A JavaScript storm lantern stored as a lantern runs its inherited operation through C++ and casts back");
    check((await api.StormLantern.cast(stored)?.lightDimmed(4, true)) === 4, "C++ runs the JavaScript overload of an inherited operation");
    api.ServiceRegistry.clear(api.Lantern);

    const aviary = { name: () => "aviary", sing: async () => "tweet" };
    check(keeper.isAviary(aviary) && !keeper.isAviary({ name: () => "Rex" }), "A JavaScript aviary passed as a resident binds as an aviary");
    api.ServiceRegistry.set(api.Resident, aviary);
    check((await api.Aviary.cast(api.ServiceRegistry.get(api.Resident))?.sing()) === "tweet", "A JavaScript aviary stored as a resident keeps its async operation");
    api.ServiceRegistry.clear(api.Resident);
}

// Lists of interface references cross as arguments and results and inside a record, an optional and a result, to C++ and back and from a JavaScript implementation.
function verifyPacks(api, keeper) {
    const local = { name: () => "Bo", legs: () => 3, bark: () => "yip" };
    const lined = keeper.line([local, api.Dog.cast(keeper.adopt())]);
    check(lined.length === 3 && lined[0].bark(1) === "woof" && lined[1].bark(1) === "yip" && lined[2].name() === "Rex", "A list of dogs keeps JavaScript objects and C++ references in order");

    const regrouped = keeper.regroup(new api.Pack([local, lined[0]], { ok: false, error: api.Refusal.Closed }));
    check(regrouped.dogs.map((dog) => dog.name()).join(",") === "Rex,Bo" && regrouped.spare?.map((dog) => dog.name()).join(",") === "Bo,Rex", "Lists of dogs cross inside a record and an optional");
    check(regrouped.picked.ok && regrouped.picked.value.length === 1 && regrouped.picked.value[0].name() === "Bo", "A list of dogs crosses inside a result and reaches the JavaScript object");

    const emptied = keeper.regroup(new api.Pack([], { ok: true, value: [local] }, { spare: [local] }));
    check(emptied.dogs.length === 0 && emptied.spare === null && !emptied.picked.ok && emptied.picked.error === api.Refusal.Full, "An empty pack is full and keeps no spares");

    const walker = { gather: (pack) => new api.Pack([local, ...pack.dogs], { ok: true, value: pack.dogs.slice().reverse() }, { spare: pack.dogs }) };
    check(keeper.herd(walker) === "Bo,Rex|Rex|Rex", "A JavaScript walker receives C++ dogs inside a record and returns them, even twice, with its own");

    const collars = keeper.collars([new api.Collar(local, "blue"), new api.Collar(lined[0], "red")]);
    check(collars.map((collar) => `${collar.dog.name()}:${collar.tag}`).join(",") === "Rex:red,Bo:blue,Rex:green" && collars[1].dog.bark(1) === "yip", "A list of records with dogs crosses both ways");
    const groomer = { tie: (leash) => new api.Leash([new api.Collar(local, "blue"), ...leash.collars, ...leash.collars]) };
    const runs = keeper.runs(new Map([["west", local], ["north", lined[0]]]));
    check([...runs.keys()].join(",") === "east,north,west" && runs.get("west").name() === "Bo" && runs.get("east").bark(1) === "woof", "A map with JavaScript and C++ dogs crosses both ways");
    const fencer = { fence: (yard) => new api.Yard(new Map([...yard.runs, ["south", local]])) };
    const tagged = keeper.swap(api.Spot.Held(local));
    const held = keeper.swap(api.Spot.Tagged(new api.Collar(lined[0], "red")));
    const made = keeper.swap(api.Spot.Empty());
    check(tagged.tag === "Tagged" && tagged.value.dog.name() === "Bo" && tagged.value.tag === "swapped" && held.tag === "Held" && held.value.name() === "Rex" && made.tag === "Held" && made.value.bark(1) === "woof", "Variant cases with JavaScript and C++ dogs cross both ways");
    const stray = keeper.swap(api.Spot.Litter([local, lined[0]]));
    const litter = keeper.swap(stray);
    const alone = keeper.swap(api.Spot.Stray(null));
    const nobody = keeper.swap(api.Spot.Litter([]));
    check(stray.tag === "Stray" && stray.value.name() === "Rex" && litter.tag === "Litter" && litter.value.length === 2 && litter.value[0].name() === "Rex" && litter.value[1].bark(1) === "woof" && alone.tag === "Litter" && alone.value.length === 1 && nobody.tag === "Stray" && nobody.value === null, "Variant cases with an optional and a list of dogs cross both ways");
    const tiers = keeper.swap(api.Spot.Board(new Map([["front", local]])));
    const board = keeper.swap(api.Spot.Tiers([[local], [lined[0]]]));
    check(tiers.tag === "Tiers" && tiers.value[0][0].name() === "Bo" && board.tag === "Board" && board.value.size === 2 && board.value.get("1").name() === "Rex", "Variant cases with a map and nested lists of references cross both ways");
    const picked = keeper.swap(api.Spot.Pick({ ok: true, value: local }));
    const refused = keeper.swap(api.Spot.Pick({ ok: false, error: "late" }));
    check(picked.tag === "Pick" && picked.value.ok && picked.value.value.name() === "Bo" && refused.tag === "Pick" && !refused.value.ok && refused.value.error === "late in C++", "Variant cases with a result cross both ways");
    const blob = keeper.swap(api.Spot.Blob(api.PolyGlueData.copyOf(new Uint8Array([5, 6]))));
    check(blob.tag === "Blob" && blob.value.toBytes().join(",") === "5,6", "Variant cases with a DataRef cross both ways");
    check(keeper.walkYard(fencer) === "north:Rex,south:Bo", "A JavaScript fencer receives a map of C++ dogs and returns it with its own");
    check(keeper.groom(groomer) === "Bo:blue,Rex:red,Rex:red", "A JavaScript groomer receives records with C++ dogs in a list and returns them, even twice, with its own");
}

// A specialize alias and the concrete classes of generic records cross in both directions.
function verifyGenerics(api, keeper) {
    const page = keeper.tags(3);
    check(page instanceof api.TagPage && page instanceof api.PageTag && page.total === 3n, "C++ returns a Page<Tag> as the TagPage class");
    check(page.items.map((tag) => `${tag.label}:${tag.weight}`).join(",") === "tag0:0,tag1:10,tag2:20", "The items keep their order and values");
    const counts = keeper.counts(2);
    check(counts instanceof api.PageInt64 && counts.items[0] === -(2n ** 63n) && counts.items[1] === -(2n ** 63n) + 1n, "A Page<int64> keeps exact 64-bit items");
}

// A declared CancellationToken is an AbortSignal: an aborted signal stops the call before C++ runs, and aborting later cancels a pending call.
async function verifyCancellation(api) {
    const hasStatus = (status) => (error) => error instanceof api.PolyGlueError && error.status === status;
    const timer = api.Timer.shared();
    check(timer.probe(5, new AbortController().signal) === 5, "An open signal reaches C++ as an open token");
    await rejects(hasStatus(api.PolyGlueStatus.Cancelled), () => timer.probe(5, AbortSignal.abort()), "An aborted signal stops a synchronous call before C++ runs");
    check((await timer.wait(7, new AbortController().signal)) === 7, "An async call with an open signal completes");
    await rejects(hasStatus(api.PolyGlueStatus.Cancelled), () => timer.wait(7, AbortSignal.abort()), "An aborted signal fails the async call before C++ runs");
    const controller = new AbortController();
    const pending = timer.wait(0, controller.signal);
    await turn();
    controller.abort();
    await rejects(hasStatus(api.PolyGlueStatus.Cancelled), () => pending, "Aborting later cancels the pending async call");
    check((await api.Timer.alarm("tea", 4)) === "tea in 4 minutes", "JavaScript awaits a static async C++ operation");
    await rejects((error) => hasStatus(api.PolyGlueStatus.InvalidArgument)(error) && error.details?.message === "minutes must be positive", () => api.Timer.alarm("tea", 0), "A failed static async operation keeps its status and message");

    // An async operation without a declared token has a cancellable start. Cancelling a pending call settles its promise once as cancelled, and cancelling a settled call does nothing.
    const lingering = timer.startLinger(0);
    await turn();
    lingering.cancel();
    lingering.cancel();
    await rejects(hasStatus(api.PolyGlueStatus.Cancelled), () => lingering.promise, "Cancelling a cancellable start cancels the pending async call");
    const quick = timer.startLinger(3);
    check((await quick.promise) === 3, "A cancellable start that is not cancelled completes");
    quick.cancel();
    const alarm = api.Timer.startAlarm("tea", 2);
    check((await alarm.promise) === "tea in 2 minutes" && Object.isFrozen(alarm), "A static async operation has a cancellable start too");
}

// A C++ stream is an AsyncIterable with demand and ordering, an early break cancels it, and a JavaScript AsyncIterable crosses through C++ and back.
async function verifyStreams(api, keeper) {
    const counted = [];

    for await (const value of keeper.count(40n)) {
        counted.push(value);
    }

    check(counted.length === 40 && counted.every((value, index) => value === BigInt(index + 1)), "C++ produces every item in order as JavaScript asks for more");
    const stream = keeper.count(1000n);
    const early = [];

    for await (const value of stream) {
        early.push(value);

        if (early.length === 3) {
            break;
        }
    }

    check(early.join(",") === "1,2,3", "Leaving the loop early stops the C++ producer");
    let threw = false;

    try {
        stream[Symbol.asyncIterator]();
    } catch (error) {
        threw = error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.InvalidState;
    }

    check(threw, "A stream admits one subscription");
    let returned = false;
    let entries = 0;
    const streamed = [api.PolyGlueData.copyOf(new Uint8Array([1, 2])), api.PolyGlueData.copyOf(new Uint8Array([3, 4, 5]))];
    const feed = {
        async *values() {
            try {
                for (let value = 10n; value < 13n; value += 1n) {
                    yield value;
                }
            } finally {
                returned = true;
            }
        },
        async *names() {
            yield* ["rex", "", "\u00e9t\u00e9"];
        },
        async *labels() {
            yield new api.Tag("a", 1);
            yield new api.Tag("b", 2);
        },
        async *pages() {
            yield new api.TagPage([new api.Tag("rex", 1), new api.Tag("\u00e9t\u00e9", 2)], 2n);
            yield new api.TagPage([], 0n);
        },
        async *photos() {
            yield api.PolyGlueData.copyOf(new Uint8Array([7, 8]));
            yield api.PolyGlueData.allocate(3);
        },
        async *proofs() {
            for (const [index, photo] of streamed.entries()) {
                yield new api.Proof(photo, `proof ${index}`);
            }
        },
        async *dogs() {
            for (const name of ["Bo", "Max"]) {
                yield { name: () => name, legs: () => 4, bark: (times) => "yip".repeat(times) };
            }
        },
        aborted: (signal) => {
            entries += 1;
            return signal.aborted;
        },
    };
    const relayed = [];

    for await (const value of keeper.relay(feed)) {
        relayed.push(value);
    }

    check(relayed.join(",") === "10,11,12" && returned, "A JavaScript stream reaches C++ and comes back in order");
    const dry = {
        ...feed,
        async *values() {
            yield 1n;
            throw new Error("The feed ran dry");
        },
    };
    const failure = async (read) => {
        try {
            for await (const value of read()) {
                check(value === 1n, "Only the item before the failure arrives");
            }
        } catch (error) {
            return error;
        }

        return null;
    };
    const dried = await failure(() => keeper.relay(dry));
    check(dried instanceof api.PolyGlueError && dried.status === api.PolyGlueStatus.ProviderFailed && dried.details?.message === "The feed ran dry" && dried.details?.phase === "provider", "A JavaScript stream that throws ends with its message, which comes back through C++");
    let closed = false;
    const wrong = {
        ...feed,
        async *values() {
            try {
                yield 1n;
                yield "two";
            } finally {
                closed = true;
            }
        },
    };
    const refused = await failure(() => keeper.relay(wrong));
    check(refused instanceof api.PolyGlueError && refused.status === api.PolyGlueStatus.ProviderFailed && closed, "An item of the wrong type ends the stream and runs the finally block of its generator");
    const broken = await failure(() => api.Timer.shared().broken());
    check(broken instanceof api.PolyGlueError && broken.status === api.PolyGlueStatus.ProviderFailed && broken.details?.message === "The timer is broken", "A C++ stream that fails reaches JavaScript with its message");
    const names = [];

    for await (const name of keeper.relayNames(feed)) {
        names.push(name);
    }

    check(JSON.stringify(names) === JSON.stringify(["rex", "", "\u00e9t\u00e9"]), `A JavaScript stream of text reaches C++ and comes back, including empty and non-ASCII text, not ${JSON.stringify(names)}`);
    const labels = [];

    for await (const tag of keeper.relayLabels(feed)) {
        labels.push(`${tag.label}:${tag.weight}`);
    }

    check(labels.join(",") === "a:1,b:2", `A JavaScript stream of records with text reaches C++ and comes back, not ${labels.join(",")}`);
    const pages = [];

    for await (const page of keeper.relayPages(feed)) {
        pages.push(`${page.items.map((tag) => `${tag.label}:${tag.weight}`).join("+")}/${page.total}`);
    }

    check(pages.join(",") === "rex:1+\u00e9t\u00e9:2/2,/0", `A JavaScript stream of records holding lists reaches C++ and comes back, not ${pages.join(",")}`);
    const dogs = [];

    for await (const dog of keeper.relayDogs(feed)) {
        dogs.push(dog);
    }

    check(dogs.map((dog) => `${dog.name()}:${dog.bark(2)}`).join(",") === "Bo:yipyip,Max:yipyip", "A JavaScript stream of interface references reaches C++ and comes back, and each dog answers after its item was read");
    const photos = [];

    for await (const photo of keeper.relayPhotos(feed)) {
        photos.push(photo);
    }

    check(photos.map((photo) => photo.toBytes().join("+")).join(",") === "7+8,0+0+0", "A JavaScript stream of shared buffers reaches C++ and comes back, and each buffer stays readable after its item was read");
    const proofs = [];

    for await (const proof of keeper.relayProofs(feed)) {
        proofs.push(proof);
    }

    check(proofs.map((proof) => `${proof.caption}:${proof.photo.toBytes().join("+")}`).join(",") === "proof 0:1+2,proof 1:3+4+5", "A JavaScript stream of DataRef values inside records reaches C++ and comes back");

    // A PolyGlueData is writable only while it is the sole owner of its bytes, so the writes prove the stream released every owner it held for its items.
    proofs.forEach((proof) => proof.photo.release());
    streamed.forEach((photo) => photo.write(new Uint8Array([9, 9])));
    check(streamed.every((photo) => photo.toBytes()[0] === 9), "The glue keeps no owner of a DataRef a JavaScript stream sends inside a record");
    check(keeper.check(feed) === 1 && entries === 1, "A JavaScript feed sees an open token as an open signal, and a cancelled token stops the call before it reaches JavaScript");
}

// A PolyGlueData lends its bytes to C++ without a copy. C++ keeps its own reference, and a released reference fails as a stale handle.
async function verifyBuffers(api) {
    const darkroom = api.Darkroom.create();
    const photo = api.PolyGlueData.copyOf(new Uint8Array([1, 2, 3, 250]));
    const before = api.PolyGlueData.copyCount();
    check(photo.size === 4 && darkroom.checksum(photo) === 256, "C++ reads the bytes a PolyGlueData lends");
    darkroom.invert(photo);
    check(photo.toBytes().join(",") === "254,253,252,5", "C++ writes the lent bytes in place");
    check(api.PolyGlueData.copyCount().copies === before.copies, "Lending a buffer to C++ copies nothing");
    darkroom.keep(photo.slice(1, 2));
    photo.release();
    photo.release();
    let stale = false;

    try {
        void photo.size;
    } catch (error) {
        stale = error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle;
    }

    check(stale, "A released PolyGlueData fails as a stale handle, and a second release does nothing");
    check(darkroom.kept().toBytes().join(",") === "253,252", "C++ keeps a slice, which outlives the released photo and returns as a reference to the same storage");
    const blank = darkroom.blank(3);
    check(blank.size === 3 && blank.toBytes().every((byte) => byte === 0), "C++ returns new zero-filled storage");

    // Growing linear memory detaches every earlier JavaScript view of it, so each read and lend reaches the bytes through the memory that is current at that moment.
    const survivor = api.PolyGlueData.copyOf(new Uint8Array([7, 8, 9]));
    const large = api.PolyGlueData.allocate(64 * 1024 * 1024);
    check(large.size === 64 * 1024 * 1024 && survivor.toBytes().join(",") === "7,8,9" && darkroom.checksum(survivor) === 24, "A buffer stays readable and lendable after linear memory grows");
    large.release();
    let rejected = false;

    try {
        darkroom.checksum(new Uint8Array(2));
    } catch (error) {
        rejected = error instanceof TypeError;
    }

    check(rejected, "A view parameter takes only a PolyGlueData");

    const views = [];
    const kept = [];
    let pinned = null;
    let noticed = null;
    const retoucher = {
        measure: (view) => {
            views.push(view);
            return view.toBytes().reduce((sum, byte) => sum + byte, 0);
        },
        brighten: (view) => view.write(view.toBytes().map((byte) => byte + 10)),
        pin: (shared) => {
            pinned = shared;
        },
        print: (size) => {
            const printed = api.PolyGlueData.allocate(size);
            printed.write(new Uint8Array(size).map((_, index) => 7 + index));
            return printed;
        },
        frame: (proof) => {
            kept.push(proof.photo);
            return new api.Proof(api.PolyGlueData.copyOf(proof.photo.toBytes().map((byte) => byte + 1)), `${proof.caption} framed`);
        },
        gather: (photos, extra) => {
            kept.push(...photos);
            return extra === null ? [...photos].reverse() : [extra, ...[...photos].reverse()];
        },
        choose: (photo) => {
            kept.push(photo);
            return { ok: true, value: api.PolyGlueData.copyOf(photo.toBytes().map((byte) => byte * 2)) };
        },
        shelve: (album) => {
            kept.push(album.get("dusk"));
            return new Map([["dawn", album.get("dawn")], ["noon", api.PolyGlueData.copyOf(new Uint8Array([7]))]]);
        },
        notice: (darkroom) => {
            noticed = darkroom;
            return darkroom;
        },
        pickSighted: (sighting) => sighting.backup ?? sighting.target,
        redirect: (darkroom, sighting) => new api.Sighting(`${sighting.name} redirected`, darkroom, { backup: sighting.target }),
        line: (darkrooms) => [...darkrooms].reverse(),
        rooms: (rooms) => new Map([...rooms].filter(([name]) => "aeiou".includes(name[0]))),
        first: (darkrooms) => (darkrooms.length > 0 ? { ok: true, value: darkrooms[0] } : { ok: false, error: "nobody" }),
        regroup: (crowd) => new api.Crowd([...crowd.members].reverse(), crowd.rooms, crowd.lead),
        regroupLater: async (lead, crowd) => new api.Crowd([...crowd.members].reverse(), crowd.rooms, { ok: true, value: lead }),
        async *members(crowd) {
            yield* crowd.members;
        },
        async *crowds(crowd) {
            yield new api.Crowd([...crowd.members].reverse(), crowd.rooms, crowd.lead);
        },
    };
    check(api.Darkroom.retouch(retoucher) === "6:111213:78", "A JavaScript implementation reads and writes lent views and hands C++ a DataRef");
    check(pinned !== null && pinned.toBytes().join(",") === "11,12,13", "A JavaScript implementation keeps a DataRef after its call");
    check(api.Darkroom.frame(retoucher) === "dawn framed:67|321|6|dawn:5|noon:7", "A JavaScript implementation receives and returns a DataRef inside a record, a list, an optional, a result and a map");
    check(kept.map((photo) => photo.toBytes().join(",")).join("|") === "5,6|1|2|3|6", "A JavaScript implementation keeps a DataRef from other values after the call");
    const bundled = darkroom.bundle(new api.Proof(api.PolyGlueData.copyOf(new Uint8Array([8])), "dusk"), api.PolyGlueData.copyOf(new Uint8Array([9])));
    check(bundled.map((photo) => photo.toBytes().join(",")).join("|") === "8|9", "A JavaScript caller passes and receives a DataRef inside a record, an optional and a list");
    const album = darkroom.albumOf(api.PolyGlueData.copyOf(new Uint8Array([3])));
    check(album.size === 1 && album.get("photo").toBytes().join(",") === "3", "A JavaScript caller receives a DataRef inside a map");
    const picked = darkroom.pick(api.PolyGlueData.copyOf(new Uint8Array([4])));
    const missing = darkroom.pick(null);
    check(picked.ok && picked.value.toBytes().join(",") === "4" && !missing.ok && missing.error === "missing", "A JavaScript caller receives a DataRef inside a result");
    let ended = false;

    try {
        views[0].toBytes();
    } catch (error) {
        ended = error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.StaleHandle;
    }

    check(ended, "A view lent to a JavaScript implementation ends with its call");

    let negative = null;
    const tinted = api.Darkroom.tint((photo, shade) => {
        const offset = shade.toBytes()[0];
        photo.write(photo.toBytes().map((byte) => byte + offset));
        negative = shade;
        return api.PolyGlueData.copyOf(new Uint8Array([4, 2]));
    });
    check(tinted === "101112:42", "A JavaScript function writes a lent view and hands C++ a DataRef");
    check(negative !== null && negative.toBytes().join(",") === "9", "A JavaScript function keeps a DataRef after its call");
    await verifyWeakReferences(api, retoucher, () => noticed);
}

// Locks a weak darkroom and releases the strong reference at once, so the check never keeps the darkroom alive.
function live(weak) {
    const locked = weak.lock();
    locked?.release();
    return locked !== null;
}

// Locks a weak darkroom and reads the first byte of the photo it keeps, which tells the darkrooms apart.
function keptBy(weak) {
    const locked = weak.lock();

    if (locked === null) {
        return -1;
    }

    const first = locked.kept().toBytes()[0];
    locked.release();
    return first;
}

// A weak reference never keeps its darkroom alive. C++ keeps one, a JavaScript implementation receives and returns one, directly and inside a record and an optional, and every copy locks to null once the last owner is released.
async function verifyWeakReferences(api, retoucher, noticed) {
    const room = api.Darkroom.create();
    const keeper = api.Darkroom.create();
    const other = api.Darkroom.create();
    room.keep(api.PolyGlueData.copyOf(new Uint8Array([1])));
    other.keep(api.PolyGlueData.copyOf(new Uint8Array([2])));
    const weak = api.Darkroom.weaken(room);
    check(!weak.isEmpty && live(weak), "JavaScript weakens a darkroom that C++ implements");
    keeper.remember(weak);
    check(live(keeper.recall()), "C++ keeps a weak reference JavaScript passed and returns a copy");
    check(keeper.recognize(retoucher, weak) === "live", "A JavaScript implementation receives and returns a weak reference");

    const backup = api.Darkroom.weaken(other);
    const sighted = keeper.resight(new api.Sighting("door", weak, { backup }));
    check(sighted.name === "door!" && keptBy(sighted.target) === 1 && sighted.backup !== null && keptBy(sighted.backup) === 2, "A weak reference crosses inside a record and an optional");
    check(keeper.resight(new api.Sighting("gate", weak)).backup === null, "An absent optional weak reference crosses as null");
    const relayed = keeper.relaySighting(retoucher, new api.Sighting("hall", weak, { backup }));
    check(relayed.name === "hall redirected" && keptBy(relayed.target) === 2 && relayed.backup !== null && keptBy(relayed.backup) === 1, "A JavaScript implementation receives and returns weak references inside values");

    // A list, a map and a result of weak references cross into C++ and into the JavaScript retoucher, and every copy stays weak.
    const roster = keeper.roster(retoucher, [weak, backup], new Map([["attic", weak], ["barn", backup], ["oak", backup]]));
    check(roster.map(keptBy).join(" ") === "1 2 1 1 2", "Lists, maps and results of weak references cross both ways");
    const occupant = keeper.occupant(new Map([["attic", weak]]), "attic");
    check(occupant.ok && keptBy(occupant.value) === 1, "A result holds a weak reference");
    const missing = keeper.occupant(new Map([["attic", weak]]), "cellar");
    check(!missing.ok && missing.error === "cellar is empty", "A result fails without a weak reference");
    // A record carries weak references in a list, a map and a result, into C++ and into the JavaScript retoucher.
    const crowd = new api.Crowd([weak, backup], new Map([["attic", weak]]), { ok: true, value: backup });
    const crowds = [keeper.regroup(crowd), keeper.relayCrowd(retoucher, crowd)];
    check(crowds.every((regrouped) => regrouped.members.map(keptBy).join(" ") === "2 1" && keptBy(regrouped.rooms.get("attic")) === 1 && regrouped.lead.ok && keptBy(regrouped.lead.value) === 2), "A record holds weak references in a list, a map and a result");
    // Weak references cross async operations directly and inside records, into C++ and into the async operation of the JavaScript retoucher.
    const timer = api.Timer.shared();
    const noticedLater = await timer.noticeLater(weak);
    const later = [await timer.regroupLater(weak, crowd), await timer.relayLater(retoucher, weak, crowd)];
    // Weak references cross streams directly and inside records, from C++ and from the async generators of the JavaScript retoucher through C++.
    const streamed = [];
    const streamedCrowds = [];

    for (const stream of [timer.members(crowd), timer.relayMembers(retoucher, crowd)]) {
        for await (const member of stream) {
            streamed.push(member);
        }
    }

    for (const stream of [timer.crowds(crowd), timer.relayCrowds(retoucher, crowd)]) {
        for await (const item of stream) {
            streamedCrowds.push(item);
        }
    }

    check(streamed.map(keptBy).join(" ") === "1 2 1 2" && streamedCrowds.map((item) => item.members.map(keptBy).join(",")).join(" ") === "1,2 1,2 2,1", "Weak references cross streams both ways");
    check(keptBy(noticedLater) === 1 && later.every((regrouped) => regrouped.members.map(keptBy).join(" ") === "2 1" && keptBy(regrouped.rooms.get("attic")) === 1 && regrouped.lead.ok && keptBy(regrouped.lead.value) === 1), "Weak references cross async operations both ways");

    other.release();
    check(keeper.roster(retoucher, [weak, backup], new Map()).map(keptBy).join(" ") === "1 1", "A released darkroom drops out of the roster");
    room.release();
    check(!roster.some(live) && !live(occupant.value), "Weak references in lists and results lock to null once the last owner is released");
    check([...crowds, ...later, ...streamedCrowds].every((regrouped) => !regrouped.members.some(live) && ![...regrouped.rooms.values()].some(live)) && !live(noticedLater) && !streamed.some(live), "Weak references a record holds lock to null once the last owner is released");
    check(!live(weak) && !live(keeper.recall()) && !live(sighted.target) && !live(relayed.target), "Every weak copy locks to null once the last owner is released");
    check(noticed() !== null && !live(noticed()) && keeper.recognize(retoucher, weak) === "gone", "A weak reference a JavaScript implementation kept locks to null too");
    let rejected = false;

    try {
        api.Darkroom.weaken({});
    } catch (error) {
        rejected = error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.InvalidArgument;
    }

    check(rejected, "A JavaScript object has no native owner to weaken");
}

// Closing JavaScript ends every reference it holds, so none of them reaches C++ again. The next use attaches JavaScript again, and a C++ service stays in its slot.
async function verifyClosedCallers(api) {
    const closedAttachment = (error) => error instanceof api.PolyGlueError && error.status === api.PolyGlueStatus.ClosedAttachment;
    const keeper = api.Keeper.create();
    api.ServiceRegistry.set(api.StormLantern, keeper.stormLantern());
    const lantern = api.ServiceRegistry.get(api.StormLantern);
    const room = api.Darkroom.create();
    const weak = api.Darkroom.weaken(room);
    const crowd = new api.Crowd([weak], new Map(), { ok: true, value: weak });
    const timer = api.Timer.shared();
    const unread = timer.members(crowd);
    const reading = timer.members(crowd)[Symbol.asyncIterator]();
    const idle = async function* () {};
    const slow = async function* () {
        yield 1n;
        await new Promise(() => {});
    };
    const waiting = keeper.relay({ values: slow, names: idle, labels: idle, pages: idle, photos: idle, proofs: idle, dogs: idle, aborted: () => false })[Symbol.asyncIterator]();
    check((await waiting.next()).value === 1n, "The slow feed sends one value");
    const pending = waiting.next().then(() => null, (error) => error);
    await new Promise((resolve) => setTimeout(resolve, 20));
    const fuel = lantern.fuel();
    check(room.blank(4).size === 4 && weak.lock() !== null && (await timer.noticeLater(weak)).lock() !== null, "Every reference works while JavaScript is attached");
    api.PolyGlue.close();
    const ended = await Promise.race([pending, new Promise((resolve) => setTimeout(resolve, 5000, "nothing"))]);
    check(closedAttachment(ended), `A step that waits while JavaScript closes ends with ClosedAttachment: ${ended}`);

    const calls = {
        "A proxy": () => room.blank(4),
        "A service": () => lantern.fuel(),
        "A cast": () => api.Dog.cast(keeper.adopt()),
        "A weak reference": () => weak.lock(),
        "A new weak reference": () => api.Darkroom.weaken(room),
        "A lent reference": () => api.Timer.shared().members(crowd),
        "An async call": () => timer.noticeLater(weak),
        "An unread stream": () => unread[Symbol.asyncIterator]().next(),
        "An open subscription": () => reading.next(),
    };

    for (const [what, call] of Object.entries(calls)) {
        await rejects(closedAttachment, call, `${what} of a closed JavaScript fails with ClosedAttachment`);
    }

    room.release();
    api.PolyGlue.close();
    check(api.Darkroom.create().blank(4).size === 4, "The next use attaches JavaScript again");
    check(api.ServiceRegistry.get(api.StormLantern).fuel() === fuel, "The C++ service stays in its slot");
    await rejects(closedAttachment, () => timer.noticeLater(weak), "Attaching again never revives a closed reference");
}

export async function verifyInterop(api) {
    await verifyClosedCallers(api);
    const keeper = api.Keeper.create();
    verifyInheritance(api, keeper);
    await verifyAsyncInheritance(api, keeper);
    verifyPacks(api, keeper);
    verifyGenerics(api, keeper);
    await verifyCancellation(api);
    await verifyBuffers(api);
    await verifyStreams(api, keeper);
}
