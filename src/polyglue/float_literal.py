from polyglue.semantic_error import SemanticError
from polyglue.source_span import SourceSpan


_FORMATS = {32: (23, 127), 64: (52, 1023)}
# Every binary64 rounding midpoint has at most 769 significant decimal digits
# (an integer of at most 54 bits times a power of two >= 2**-1075).
# Beyond 800 digits, a sticky nonzero digit preserves the side of every midpoint.
_SIGNIFICANT_DIGITS = 800


def parse_float_token(token: str, width: int, span: SourceSpan) -> int:
    """Round a grammar-validated finite decimal token directly to IEEE bits."""
    fraction_bits, bias = _FORMATS[width]
    sign = int(token.startswith("-")) << (width - 1)
    coefficient, _, exponent_text = token.lower().lstrip("+-").partition("e")
    whole, _, fraction = coefficient.partition(".")
    digits = (whole + fraction).lstrip("0")
    if not digits:
        return sign

    exponent = _bounded_exponent(exponent_text, len(token) + 400)
    order = len(digits) - len(fraction) + exponent
    if order > 309:
        raise SemanticError("FLOAT_RANGE", f"Finite literal overflows float{width}", span)
    if order < -323:
        return sign

    digits = digits.rstrip("0")
    if len(digits) > _SIGNIFICANT_DIGITS:
        digits = digits[:_SIGNIFICANT_DIGITS] + "1"

    numerator = int(digits)
    denominator = 1
    scale = order - len(digits)
    if scale >= 0:
        numerator *= 10 ** scale
    else:
        denominator = 10 ** -scale

    exponent = numerator.bit_length() - denominator.bit_length()
    if exponent >= 0:
        below_power = numerator < denominator << exponent
    else:
        below_power = numerator << -exponent < denominator
    exponent -= int(below_power)

    # Round to the normal significand grid or the fixed subnormal grid.
    exponent = max(exponent, 1 - bias)
    shift = fraction_bits - exponent
    if shift >= 0:
        numerator <<= shift
    else:
        denominator <<= -shift

    rounded, remainder = divmod(numerator, denominator)
    if remainder * 2 > denominator or (remainder * 2 == denominator and rounded & 1):
        rounded += 1

    if rounded == 1 << (fraction_bits + 1):
        rounded >>= 1
        exponent += 1
    if exponent > bias:
        raise SemanticError("FLOAT_RANGE", f"Finite literal overflows float{width}", span)

    hidden_bit = 1 << fraction_bits
    exponent_field = exponent + bias if rounded >= hidden_bit else 0
    return sign | (exponent_field << fraction_bits) | (rounded & (hidden_bit - 1))


def _bounded_exponent(text: str, bound: int) -> int:
    digits = text.lstrip("+-").lstrip("0") or "0"
    # Saturation cannot change a representable result: the coefficient contains
    # fewer digits than the bound, even when the exponent token is very long.
    magnitude = int(digits) if len(digits) <= len(str(bound)) else bound
    return -magnitude if text.startswith("-") else magnitude
