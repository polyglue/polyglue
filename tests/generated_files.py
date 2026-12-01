# Generated sources open with the PolyGlue header comment, so tests about the rest of a file read it without that header.
def body(text: str) -> str:
    lines = text.split("\n")
    count = 0

    while count < len(lines) and lines[count].startswith(("// ", "# ")) and lines[count].endswith("edit the IDL and generate again."):
        count += 1

    if count == 0:
        return text

    return "\n".join(lines[count + 1 :])
