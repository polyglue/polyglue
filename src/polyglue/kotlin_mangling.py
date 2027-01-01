from base64 import urlsafe_b64encode
from hashlib import md5


# The name Kotlin gives to a JVM method whose parameters or result are value classes, such as UInt, because they cross as their plain numbers. Each argument is the Kotlin name of such a type, with a question mark when it is optional, or nothing for any other type.
def mangled_name(name: str, parameters: tuple[str, ...], result: str) -> str:
    signature = "".join(f"L{parameter};" if parameter else "_" for parameter in parameters) if any(parameters) or result else ""

    if result:
        signature += f":L{result};"

    if not signature:
        return name

    digest = md5(signature.encode("utf-8"), usedforsecurity=False).digest()
    return f"{name}-{urlsafe_b64encode(digest[:5]).decode('ascii').rstrip('=')}"
