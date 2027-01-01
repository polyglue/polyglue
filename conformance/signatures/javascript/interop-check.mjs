function check(result, description) {
    if (!result) {
        throw new Error(description);
    }
}

// Each call passes two arguments of one type with distinct values, so a swapped order changes the result.
export async function verifyInterop(api) {
    const { Place, Survey, Terrain } = api;
    const survey = Survey.create("north");
    check(survey.locate(3, 7) === 3007, "locate keeps the row before the column");
    check(survey.name("<", ">") === "<<north>>", "name keeps the prefix before the suffix");

    const harbor = new Place("harbor", 2, 5, Terrain.Water);
    const ridge = new Place("ridge", 4, 1, Terrain.Land);
    check(survey.add(harbor, "deep") === 200504n, "add keeps the place fields and the note in order");
    check(survey.add(ridge, null) === 400099n, "add reads an absent note");

    const water = survey.places(Terrain.Water, 5);
    check(water.length === 1 && water[0].equals(harbor), "places filters by terrain and keeps the limit");

    const rows = [];
    check(survey.visit((place) => rows.push(place.row) > 0, 1) === 1 && rows.join() === "2", "visit keeps the visitor before the limit");

    const distance = await survey.distance(harbor, ridge);
    check(Math.abs(distance - Math.atan2(2, -4)) < 1e-12, "distance keeps the start before the end");
    check(survey.tally(1, 2, 3) === 123, "tally keeps parameters named like generated locals");
    check((await Survey.mark(4, true, "ab")) === 2041, "mark keeps parameters named like generated locals");
    api.PolyGlue.release(survey);
}
