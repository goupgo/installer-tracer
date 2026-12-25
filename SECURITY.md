# Security

The code is experimental. Run it in a disposable Windows VM with synthetic inputs. Keep security features enabled. Do not run unknown installers or open untrusted history databases. The application does not isolate arbitrary code.

Use GitHub private vulnerability reporting on the repository's Security tab if enabled. Otherwise, request a private reporting channel from the maintainer without posting sensitive details. Include the exact revision, a minimal synthetic setup and affected boundary. Omit credentials, original traces and personal files.

The desktop chooses the target and writes history. The elevated component only receives bounded control messages through a local named pipe. It does not accept a command line to execute or a destination path for privileged output. The prototype has not been independently audited. Desktop-to-collector identity verification under alternate administrator credentials, compromised same-user sessions and abrupt termination require further review.
