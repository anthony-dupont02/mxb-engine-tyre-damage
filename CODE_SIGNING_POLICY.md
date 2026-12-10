# Code signing policy

Free code signing provided by [SignPath.io](https://about.signpath.io), certificate by
[SignPath Foundation](https://signpath.org) — once the application is accepted. Until then the
release files are not code-signed; they carry a GitHub build provenance attestation instead.

## What is signed

Only the two plugins built by GitHub Actions from a tag of this repository:
`mxb_engine_damage.dlo` and `mxb_engine_damage.dli`. Nothing built on a personal computer is signed.

## Team roles

| Role | Member |
|---|---|
| Author, committer and reviewer | [cross6200](https://github.com/anthony-dupont02) |
| Approver of each signing request | [cross6200](https://github.com/anthony-dupont02) |

There is no other committer. Every change goes through this repository's history.

## Privacy

This program does not send any information to any networked system. It has no network
function, no updater and no telemetry (see `paquet/SECURITE_SECURITY.txt`).

## Licence

GNU GPL v3 (`LICENSE`). Third-party parts: `THIRD_PARTY.md`.
