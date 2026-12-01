import 'package:material_ui/material_ui.dart';
import 'package:polyglue_generated_auth/polyglue_generated_auth.dart';

final class LoginPage extends StatefulWidget {
  const LoginPage({required this.login, super.key});

  final LoginService login;

  @override
  State<LoginPage> createState() => _LoginPageState();
}

final class _LoginPageState extends State<LoginPage> {
  final _email = TextEditingController();
  final _password = TextEditingController();
  bool _busy = false;
  String _status = '';

  @override
  void dispose() {
    _email.dispose();
    _password.dispose();
    super.dispose();
  }

  Future<void> _submit() async {
    if (_busy) {
      return;
    }

    setState(() {
      _busy = true;
      _status = 'Signing in…';
    });

    final String message;
    try {
      final result = await widget.login.login(_email.text, _password.text);
      message = result.isSuccess
          ? 'Signed in as ${result.value.userId}'
          : switch (result.error) {
              LoginError.InvalidCredentials => 'Invalid credentials',
              LoginError.Unavailable => 'Service unavailable',
            };
    } on PolyGlueError {
      _finish('Sign-in request failed');
      return;
    }

    _finish(message);
  }

  void _finish(String message) {
    if (mounted) {
      setState(() {
        _busy = false;
        _status = message;
      });
    }
  }

  @override
  Widget build(BuildContext context) {
    return Scaffold(
      appBar: AppBar(title: const Text('Sign In')),
      body: Center(
        child: SizedBox(
          width: 320,
          child: Column(
            mainAxisSize: MainAxisSize.min,
            children: [
              TextField(
                key: const Key('email'),
                controller: _email,
                decoration: const InputDecoration(labelText: 'Email'),
              ),
              TextField(
                key: const Key('password'),
                controller: _password,
                obscureText: true,
                decoration: const InputDecoration(labelText: 'Password'),
              ),
              const SizedBox(height: 16),
              FilledButton(onPressed: _busy ? null : _submit, child: const Text('Sign in')),
              Text(_status),
            ],
          ),
        ),
      ),
    );
  }
}
