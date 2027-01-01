from polyglue.canonical_encoding import canonical_digest
from polyglue.contract_fingerprint import ContractFingerprint
from polyglue.contract_node import ContractNode

ABI_PROFILE = "polyglue.native.c11.1"


class ContractGraph:
    def __init__(self) -> None:
        self.nodes: dict[tuple[str, ...], ContractNode] = {}

    def add(self, node: ContractNode) -> None:
        self.nodes[node.identity] = node

    # Every digest hashes the root and its sorted reachable closure once, so the result is independent of traversal order, terminates on cycles and separates roots that share one closure.
    def fingerprint(self, identity: tuple[str, ...]) -> ContractFingerprint:
        closure = self.reachable_nodes(identity)
        root = self.nodes[identity]
        logical = canonical_digest("logical", (root.kind, root.identity))
        semantic = canonical_digest("semantic", (identity, tuple((node.identity, node.kind, node.semantic) for node in closure)))
        abi = canonical_digest("abi", (ABI_PROFILE, identity, tuple((node.identity, node.kind, node.semantic, node.abi) for node in closure)))
        public = canonical_digest("public", (identity, tuple((node.identity, node.public) for node in closure)))
        return ContractFingerprint(identity, logical, semantic, abi, public)

    def reachable_nodes(self, identity: tuple[str, ...]) -> list[ContractNode]:
        visited = {identity}
        pending = [identity]

        while pending:
            node = self.nodes[pending.pop()]

            for reference in node.references - visited:
                visited.add(reference)
                pending.append(reference)

        return [self.nodes[name] for name in sorted(visited, key=lambda name: ".".join(name).encode("utf-8"))]
