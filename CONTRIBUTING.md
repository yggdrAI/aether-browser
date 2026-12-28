# Contributing

1. Build and test as in [docs/BUILD.md](docs/BUILD.md). All tests must pass.
2. Logic belongs in `core` with a unit test; what a user can do belongs in `tests/integration`.
   The integration test fails on any QML warning.
3. Colours, sizes and durations come from `ui/themes/Theme.qml`, controls from `ui/components`.
4. No control without a function, no number that was not measured.
5. Nothing may turn off the sandbox or certificate checks, or contact a server unasked.
6. New files start with the two SPDX lines the others have. New dependencies need an approved licence
   (`scripts/compliance.py`) and a reason. Copy nothing from GPL projects, uBlock Origin included.
7. Your contribution is under the Apache License 2.0 (section 5 of it). Sign off commits with `git commit -s`
   ([Developer Certificate of Origin](https://developercertificate.org)).
8. Name user-visible changes in `CHANGELOG.md` and new limits in the README.
