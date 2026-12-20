# Security and privacy

## Code signing policy

From 0.4.0 the Windows files (`mc3.exe`, `mc3runtime.dll`, the installer and its uninstaller) are code signed with a
Certum Open Source Code Signing certificate issued to the author: Windows shows the publisher
**Open Source Developer Gabriel Sartori**. Every file is built from this repository and
[xport](https://github.com/SickSartori/xport) by GitHub Actions ([release workflow](.github/workflows/release.yml));
the author then signs those same files on their own PC (`tools/package.ps1 -From <the workflow's zip> -Sign`: the
key cannot leave Certum's service, so the workflow cannot sign) and uploads them to the release, which lists their
SHA-256 in `SHA256SUMS`. Earlier releases are not signed.

## Checking a download

The files are built by GitHub from this repository, and each release lists their SHA-256 in `SHA256SUMS`. Some
antivirus engines flag new programs that load code at runtime, and from 0.4.0 the files are
[code signed](#code-signing-policy); Microsoft reviewed `mc3runtime.dll` 0.3.4
and confirmed it is not malware. Check your download against `SHA256SUMS`, and report a flag in
[#9](https://github.com/SickSartori/mc3port/issues/9).

## Privacy

mc3port collects no personal data and has no telemetry. The only connection it makes on its own is the update check:
when the launcher opens, it asks `api.github.com` for this project's latest release. You can turn it off in the
installer, or at any time with `check_updates = 0` in `Documents\mc3port\mc3port.ini`; started from RecompLauncher, it
is always off. If you accept an update, an installed copy downloads the new installer and `SHA256SUMS` from this
project's GitHub releases, keeps the installer only if its SHA-256 is listed there and it is signed by the same
publisher as the copy you are running, and starts it when you press Install; if that cannot be done, your browser
downloads it. mc3port installs nothing without that press. **Report a problem** only opens GitHub's bug form in your browser, filled in for you to read and send
yourself. The game's online play is not available.
