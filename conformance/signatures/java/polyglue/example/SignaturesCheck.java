package polyglue.example;

import polyglue.support.PolyGlue;
import java.util.ArrayList;
import java.util.List;
import sample.atlas.Place;
import sample.atlas.Survey;
import sample.atlas.Terrain;

// Each call passes two arguments of one type with distinct values, so a swapped order changes the result.
public final class SignaturesCheck {
    private SignaturesCheck() {}

    public static void main(String[] arguments) throws Exception {
        System.loadLibrary("atlas");
        Survey survey = Survey.create("north");
        require(survey.locate(3, 7) == 3007, "locate keeps the row before the column");
        require(survey.name("<", ">").equals("<<north>>"), "name keeps the prefix before the suffix");

        Place harbor = new Place("harbor", 2, 5, Terrain.WATER);
        Place ridge = new Place("ridge", 4, 1, Terrain.LAND);
        require(survey.add(harbor, "deep") == 200504L, "add keeps the place fields and the note in order");
        require(survey.add(ridge, null) == 400099L, "add reads an absent note");
        require(survey.places(Terrain.WATER, 5).equals(List.of(harbor)), "places filters by terrain and keeps the limit");

        List<Integer> rows = new ArrayList<>();
        int visited = survey.visit(place -> rows.add(place.row()), 1);
        require(visited == 1 && rows.equals(List.of(2)), "visit keeps the visitor before the limit");

        double distance = survey.distance(harbor, ridge).get();
        require(Math.abs(distance - Math.atan2(2.0, -4.0)) < 1e-12, "distance keeps the start before the end");
        require(survey.tally(1, 2, 3) == 123, "tally keeps parameters named like generated locals");
        require(Survey.mark(4, true, "ab").get() == 2041, "mark keeps parameters named like generated locals");
        PolyGlue.release(survey);
        System.out.println("Java signatures passed");
    }

    private static void require(boolean condition, String message) {
        if (!condition) {
            throw new AssertionError(message);
        }
    }
}
