# Update feed and package delivery

The release workflow publishes `update-manifest.json` alongside platform packages.
Clients should query:

`https://api.github.com/repos/mgood7124/cpusim/releases/latest`

Read the `update-manifest.json` asset URL from the returned release assets, then compare
its `version` and `commit` with the installed build. Do not hard-code package URLs:
use the manifest's `assets` entries.

## Client update policy

- Check at startup and optionally on a user-configurable interval.
- Show the installed and available versions before updating.
- Download to a temporary file, verify the SHA-256 checksum (to be added to the
  manifest by the release pipeline), and only then replace the installed package.
- Keep the previous working version so a failed update can be rolled back.
- Never install an asset for the wrong platform or architecture.

## Platform constraints

The current Android workflow packages Android NDK static libraries for API 24+
(ABI-specific); it does not yet produce a signed APK. Android app self-updates must
respect Android package-installer permissions and signature continuity.

The PSP workflow packages `EBOOT.PBP` for custom firmware. A PSP updater must use
the PSP networking APIs, stage the download on Memory Stick, verify it, and ask
the user to launch/confirm the replacement. Silent self-replacement is not assumed.

This feed establishes release discovery and package URLs. A platform UI/updater
client still needs to be integrated into each app shell.
