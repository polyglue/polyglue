# The JVM form of the name of a class the app writes, where the first name with a capital letter is the outer class.
def class_descriptor(name: str) -> str:
    parts = name.split("<")[0].split(".")
    outer = next((index for index, part in enumerate(parts) if part[:1].isupper()), len(parts) - 1)
    return f"L{'/'.join([*parts[:outer], '$'.join(parts[outer:])])};"
