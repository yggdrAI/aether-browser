# Privacy

AETHER sends no telemetry, has no account and no server.

**What it contacts by itself:**
- the servers of enabled filter lists, at the first start and then every four days. They see your IP address and that a list was fetched. Turn it off under Settings › AETHER Shield.
- the DNS provider, Cloudflare by default. It learns the names of the sites you visit, instead of your network's DNS server, and is asked for `example.com` now and then to see whether it answers. If it does not, your system's DNS is used. Choose another provider, or none, under Settings › Privacy.
- the address of new releases, only in builds that have one and only if you switch the daily check on or press “Check now”.

Everything else is requested by pages you open.

**Search:** what you type is sent to the search engine, Google by default, only when you press Enter.
Suggestions come from your own history and bookmarks.

**Only when you use them:** *Translate* opens the page through Google, which then sees its address and
content; AETHER asks before the first time. The *assistant* sends your question, and the text of the page
if you add it, to the service you set up. Nothing is sent before.

**Stored on this computer** in `~/.local/share/aether` and `~/.cache/aether`: settings, history, bookmarks,
open tabs, site rules and permissions, download list, statistics, and per profile the cookies and site data.
These files are not encrypted; whoever can read your account's files can read them. Passwords and the
assistant's key are not among them: they go to the secret store of your desktop (KWallet, GNOME Keyring).

**Private windows** keep cookies and cache in memory and share them with each other until the last one
closes. They write no history, session or log. What the Shield blocks there raises the totals, without naming a site. Files you download and bookmarks you make remain.
Websites, your network and your provider still see your visits.

**Deleting data:** cookies, cache and history go at once. Data stored by sites (IndexedDB, local storage)
goes at the next start, because Qt WebEngine cannot remove it while running.
