# Contributing

Reports in English or Chinese are welcome. A useful bug report can be as short as three synthetic samples and an expected decision.

- Include sensor scale, approximate scan rate, whether a second contact was tracked, and what should happen.
- For a device profile, list the units and distinguish an on-device result from a simulation. Keep vendor assumptions out of the core.
- Provide the smallest before/after test for a behavior change. Run the CMake and CTest commands from the README. No hardware is required.
- Never attach real touch traces, passwords, screenshots of private content, firmware or device identifiers.
- Keep the core C++17, allocation-free and integer-only. Contributions use the license in [LICENSE](LICENSE).

If reporting an unwanted tap, specify whether the host sent a down, cancel or normal lift. The library itself never injects events.
