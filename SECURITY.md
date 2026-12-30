# Security

Please report a security problem in private, through **Security → Report a vulnerability** on GitHub, and not in an issue.

Ichor is at 0.1, and only the newest version gets fixes.

Capabilities are a check inside one program and do not isolate untrusted code. A way for a window to run a command through `App.invoke`
without the permission is a security problem. Blood code that calls a function directly is not.
