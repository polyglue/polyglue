from collections.abc import Callable

from polyglue_support.reference import Token

type Bound = tuple[int, Token]


# Finds the most derived interface on each side of a crossing. The derived interfaces may come from any imported module, so the class hierarchy names them instead of a list the base module would have to know.
class Binding:
    # The bind function of the most derived generated interface below an expected one that an implementation implements, or None when it implements none.
    @staticmethod
    def binder(implementation: object, interface: type) -> Callable[[object], Bound] | None:
        for owner in type(implementation).__mro__:
            if "polyglue_bind" in vars(owner) and issubclass(owner, interface):
                return owner.polyglue_bind

        return None

    # The most derived proxy class whose interface a received reference advertises, among the classes below an interface.
    @staticmethod
    def proxy(interface: type, base: type, token: Token) -> type:
        proxy, _ = Binding.deepest(interface, base, 0, token)
        return proxy

    # Each proxy that advertises its interface is one level deeper. One that does not closes its branch, because no deeper interface can be advertised there.
    @staticmethod
    def deepest(interface: type, chosen: type, depth: int, token: Token) -> tuple[type, int]:
        best = (chosen, depth)

        for derived in sorted(interface.__subclasses__(), key=lambda candidate: candidate.__qualname__):
            advertised = "polyglue_supports" in vars(derived)

            if advertised and not derived.polyglue_supports(token):
                continue

            found = Binding.deepest(derived, derived, depth + 1, token) if advertised else Binding.deepest(derived, chosen, depth, token)

            if found[1] > best[1]:
                best = found

        return best
