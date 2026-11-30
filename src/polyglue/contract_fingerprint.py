from dataclasses import dataclass


@dataclass(frozen=True, slots=True)
class ContractFingerprint:
    identity: tuple[str, ...]
    logical: bytes
    semantic: bytes
    abi: bytes
    public: bytes
