from lark import Token


# A token that breaks a rule the grammar does not express, such as the nesting limit.
class IdlTokenError(ValueError):
    def __init__(self, message: str, token: Token) -> None:
        super().__init__(message)
        self.token = token
