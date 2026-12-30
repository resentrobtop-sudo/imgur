# Momentum AI — ESP32-S3 source scaffold

This project is an ESP-IDF C scaffold with:
- ESP32-S3 memory diagnostics;
- a short rolling conversation history;
- a prompt-construction boundary for a local model;
- a GitHub Actions workflow for building an ESP32-S3 project.

## Important limitation

This is **not yet a working generative neural network**. The uploaded `.fap`
is a compiled Xtensa ELF object and does not contain recoverable source code
or enough information to recreate its original build system. This scaffold's
`model_generate()` intentionally reports that no model runtime is linked.

To obtain real generated answers, a compatible inference runtime and model
weights must be added. The exact choice depends on the M5StickS3 board's
available PSRAM/flash and the Momentum firmware's app ABI. This project builds
an ESP-IDF firmware artifact (`.bin`/`.elf`), not a Momentum `.fap` package.
The supplied `.fam` is project metadata only; it is not an official ESP-IDF
manifest and does not define a Momentum app packaging format.

## Build

Push this repository to GitHub and run **Actions → Build Momentum AI (ESP32-S3)**.
The workflow uploads `.bin` and `.elf` artifacts.
