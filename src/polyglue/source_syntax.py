import re
from dataclasses import dataclass
from pathlib import PurePosixPath

PREPROCESSOR = r"#(?:\\\n|/\*(?:(?!\*/).)*\*/|[^\n])*"
QUOTES = r"(?P<quote>\"\"\"|\"|')"


# The lexical rules of one language, which are all a layout pass needs to leave literals, comments and directives alone.
@dataclass(frozen=True, slots=True)
class SourceSyntax:
    # A text literal opens with an optional prefix, optional hashes and its quote.
    literal: re.Pattern[str]
    line_comment: str = r"//[^\n]*"
    block_comments: bool = True
    nested_comments: bool = False
    # A line that a preprocessor reads, which starts with a hash.
    directive: re.Pattern[str] | None = None
    # The text that opens code inside a literal.
    interpolation: str = ""
    # Prefixes whose literal has no escapes, and whether a literal with three quotes has none.
    raw: frozenset[str] = frozenset()
    raw_triple: bool = False
    regular_expressions: bool = False
    # Single and double quotes write the same text.
    either_quote: bool = False
    # A call whose arguments the compiler reads as text, so not even a space may change inside its parentheses.
    text_call: re.Pattern[str] | None = None
    # The words that continue the statement a closing brace ends.
    continuations: frozenset[str] = frozenset({"else", "catch", "finally"})
    # The complete one-line import statements whose order carries no meaning.
    imports: re.Pattern[str] | None = None
    # A line break may follow a comma or an opening parenthesis only inside brackets.
    significant_lines: bool = False

    @staticmethod
    def of(name: str) -> "SourceSyntax | None":
        return SYNTAXES.get(PurePosixPath(name).suffix)


NATIVE = SourceSyntax(
    re.compile(r"(?P<prefix>(?:u8|[uUL])?R(?=\")|(?:u8|[uUL])(?=[\"'])|)(?P<hashes>)(?P<quote>\"|')"), line_comment=r"//(?:\\\n|[^\n])*", directive=re.compile(PREPROCESSOR, re.DOTALL), raw=frozenset({"R", "u8R", "uR", "UR", "LR"}), text_call=re.compile(r"NS_SWIFT(?:_ASYNC)?_NAME\((?:[^()]|\([^()]*\))*\)")
)
SCRIPT = SourceSyntax(re.compile(r"(?P<prefix>)(?P<hashes>)(?P<quote>[\"'`])"), interpolation="${", regular_expressions=True, either_quote=True, imports=re.compile(r"import\s+[^\"';]+\s+from\s+(?P<mark>[\"'])(?P<path>[^\"']+)(?P=mark);"))
SYNTAXES = {
    ".h": NATIVE,
    ".hpp": NATIVE,
    ".c": NATIVE,
    ".cpp": NATIVE,
    ".mm": NATIVE,
    ".swift": SourceSyntax(
        re.compile(r"(?P<prefix>)(?P<hashes>#*)(?P<quote>\"\"\"|\")"),
        nested_comments=True,
        directive=re.compile(r"#(?:if|elseif|else|endif|sourceLocation)\b[^\n]*"),
        interpolation="\\(",
        imports=re.compile(r"(?:@\w+(?:\(\w+\))?\s+)*(?:(?:public|package|internal|fileprivate|private)\s+)?import\s+(?:(?:struct|class|enum|protocol|typealias|func|var|let)\s+)?(?P<path>[\w.]+)"),
    ),
    ".java": SourceSyntax(re.compile(rf"(?P<prefix>)(?P<hashes>){QUOTES}")),
    ".kt": SourceSyntax(re.compile(r"(?P<prefix>)(?P<hashes>)(?P<quote>\"\"\"|[\"'`])"), nested_comments=True, interpolation="${", raw_triple=True),
    ".dart": SourceSyntax(
        re.compile(r"(?P<prefix>r?)(?P<hashes>)(?P<quote>\"\"\"|'''|\"|')"), nested_comments=True, interpolation="${", raw=frozenset({"r"}), either_quote=True, continuations=frozenset({"else", "catch", "finally", "on"}), imports=re.compile(r"(?:import|export)\s+(?P<mark>[\"'])(?P<path>[^\"']+)(?P=mark)[^;]*;")
    ),
    ".cs": SourceSyntax(re.compile(r"(?P<prefix>(?P<verbatim>\$?@\$?)|\$*)(?P<hashes>)(?P<quote>(?(verbatim)\"|(?:\"{3,}|\"|')))"), directive=re.compile(r"#[^\n]*"), interpolation="{", raw_triple=True, imports=re.compile(r"using\s+(?P<path>[\w.]+)\s*;")),
    ".mjs": SCRIPT,
    ".mts": SCRIPT,
    ".py": SourceSyntax(re.compile(r"(?P<prefix>[rRbBuUfFtT]{0,2})(?P<hashes>)(?P<quote>\"\"\"|'''|\"|')"), line_comment=r"#[^\n]*", block_comments=False, either_quote=True, interpolation="{", significant_lines=True),
}
