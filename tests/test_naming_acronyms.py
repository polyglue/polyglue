import pytest
from native_headers import read_api

from polyglue.compiler import Compiler
from polyglue.semantic_error import SemanticError

SOURCE = "public const maxIPv6Routes: int32 = 4;\npublic const routeTable: list<int32> = [1, 2];\nrecord OAuthToken { userOAuthKey: string; }\nvariant Login { OAuthLogin: OAuthToken; Guest; }\ninterface Session { refreshOAuthToken(oldOAuthToken: OAuthToken): void; }\n"
OAUTH = "naming:\n  acronyms: [IPv6, OAuth]\n"


def generated(path, target, settings):
    path.mkdir(parents=True)
    (path / "auth.idl").write_text(SOURCE, encoding="utf-8")
    (path / "module.yaml").write_text(f"module: {{name: auth}}\nsources: [auth.idl]\n{settings}", encoding="utf-8")
    Compiler.from_file(path / "module.yaml").generate(target, path / "out")
    return "\n".join(file.read_text(encoding="utf-8") for file in sorted((path / "out").rglob("*")) if file.is_file() and file.suffix != ".json")


# The declaration each target gives refreshOAuthToken and one more name derived from it, with the default acronyms and with OAuth as one word.
@pytest.mark.parametrize(
    ("target", "default", "configured"),
    [
        ("cpp", ("struct OAuthLogin {", "std::string userOAuthKey;"), ("struct OauthLogin {", "std::string userOauthKey;")),
        ("swift", ("func refreshOAuthToken(oldOAuthToken: OAuthToken) throws", "case oAuthLogin(OAuthToken)"), ("func refreshOauthToken(oldOauthToken: OauthToken) throws", "case oauthLogin(OauthToken)")),
        ("objc", ("AuthOAuthToken *storedOAuthLogin;",), ("AuthOauthToken *storedOauthLogin;",)),
        ("kotlin", ("fun refreshOAuthToken(oldOAuthToken: OAuthToken)",), ("fun refreshOauthToken(oldOauthToken: OauthToken)",)),
        ("java", ("void refreshOAuthToken(OAuthToken oldOAuthToken)",), ("void refreshOauthToken(OauthToken oldOauthToken)",)),
        ("dart", ("const LoginOAuthLogin(this.value);",), ("const LoginOauthLogin(this.value);",)),
        ("wasm", ("refreshOAuthToken(oldOAuthToken: OAuthToken): void;",), ("refreshOauthToken(oldOauthToken: OauthToken): void;",)),
        ("python", ("def refresh_o_auth_token(self, old_o_auth_token:", "class LoginOAuthLogin(Login):"), ("def refresh_oauth_token(self, old_oauth_token:", "class LoginOauthLogin(Login):")),
        ("csharp", ("void RefreshOAuthToken(", "string UserOAuthKey", "record OAuthLogin("), ("void RefreshOauthToken(", "string UserOauthKey", "record OauthLogin(")),
    ],
)
def test_module_acronyms_shape_the_public_names_of_every_target(tmp_path, target, default, configured):
    before = generated(tmp_path / "default", target, "")
    after = generated(tmp_path / "configured", target, OAUTH)

    for name in default:
        assert name in before
        assert name not in after

    for name in configured:
        assert name in after


def test_a_target_replaces_the_acronyms_of_the_module(tmp_path):
    settings = OAUTH + "targets:\n  python:\n    naming:\n      acronyms: []\n"

    assert "refresh_o_auth_token" in generated(tmp_path / "python", "python", settings)
    assert "refreshOauthToken" in generated(tmp_path / "swift", "swift", settings)


def test_acronyms_never_change_the_c_names(tmp_path):
    generated(tmp_path / "configured", "c", OAUTH)
    generated(tmp_path / "default", "c", "")

    assert read_api(tmp_path / "configured/out", "auth") == read_api(tmp_path / "default/out", "auth")


@pytest.mark.parametrize(
    ("acronyms", "message"), [("OAuth", "naming.acronyms must be a list of words"), ("[3]", "naming.acronyms must be a list of words"), ("[A]", "naming.acronyms must be a list of words"), ("['O-Auth']", "naming.acronyms must be a list of words"), ("[OAuth, OAUTH]", "naming.acronyms must name each acronym once")]
)
def test_invalid_acronyms_fail_with_the_setting_they_come_from(tmp_path, acronyms, message):
    with pytest.raises(SemanticError, match=message) as raised:
        generated(tmp_path / "demo", "cpp", f"naming:\n  acronyms: {acronyms}\n")

    assert raised.value.code == "CONFIG_VALUE"
