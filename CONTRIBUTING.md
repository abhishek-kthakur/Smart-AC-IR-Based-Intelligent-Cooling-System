# Contributing

1. Create a branch: `feat/short-name` or `fix/short-name`.
2. Keep the checks green before pushing:
   ```bash
   make -C firmware/tests            # and compile the sketch in the Arduino IDE
   (cd app && npm run check)
   python -m unittest discover tools
   ```
3. Commit messages use [Conventional Commits](https://www.conventionalcommits.org/): `feat(firmware): add swing to schedules`, `fix(app): ...`, `docs: ...`.
4. If you change the API, update `docs/API.md`, `docs/openapi.yaml` and `app/src/api/` in the same PR.
5. Add a line to `CHANGELOG.md` under an "Unreleased" heading.

## Code style
- **Firmware:** C++17, 2-space indent, `snake_case.cpp` files, `CamelCase` classes, `camelCase_` members. Logic that doesn't need hardware goes in its own file without `Arduino.h` (like `schedule.cpp`), with tests in `firmware/tests`.
- **App:** TypeScript strict; Prettier decides formatting (`npm run format`).
- **Python:** standard library only, type hints.

## Releasing
1. Bump `FIRMWARE_VERSION` (firmware/SmartAC/config.h) and `version` (app/package.json, app/app.json).
2. Move the "Unreleased" changelog entries under the new version.
3. Tag: `git tag v2.1.0 && git push --tags`. CI attaches the compiled `SmartAC.ino.bin` as a build artifact.
