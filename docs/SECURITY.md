# Security

- Chromium's sandbox is on. AETHER refuses to run as root, where it would not work.
- Certificates are checked by Chromium. An error stops the page; going on needs a click and is possible
  only where Chromium allows it. Nothing intercepts TLS.
- Filter lists come over HTTPS and must look like a filter list. They can block, hide and exempt.
  Built-in lists can also call small functions that are part of AETHER (`scriptlets.js`), uBlock Origin's lists
  all of them, others none. No list can bring code of its own. HTTPS does not protect against a list whose author turns malicious; own rules win over lists.
- Pages cannot open `aether:` addresses, and links to other programs ask first.
- Downloads of programs and scripts, and files from unencrypted connections, keep another name until you
  confirm them. This judges the kind of file; it is not a virus scan. Nothing is made executable or opened by itself.
- Dangerous sites are recognised with a downloaded list. Addresses are not sent anywhere. New ones are missing from any list.
- Passwords are filled only when you ask, only on the exact site they were saved for. Pages cannot see AETHER's part in it.
- Updates are signed with Ed25519. Older or expired descriptions and changed files are refused; nothing is installed by itself.
- Form details fill only fields that can be seen, and only when you ask.
- Extensions can read and change every page. AETHER does not check them.
- The socket that receives addresses from a second start is open to your user only.

The engine is the largest risk in any browser. AETHER uses the installed `qt6-webengine`; security fixes
arrive with it, usually some time after Chrome's. For high-risk use, prefer a browser with its own fast updates.

This code has had no independent security review. Until there is a public address for reports, tell the
person you got AETHER from directly instead of posting details publicly.
