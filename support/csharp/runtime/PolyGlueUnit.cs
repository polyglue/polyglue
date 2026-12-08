namespace PolyGlue;

// The one value of a success that carries nothing, as in Result<void, E>.
public readonly record struct PolyGlueUnit
{
    public static PolyGlueUnit Value => default;
}
