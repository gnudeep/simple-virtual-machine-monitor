# Repository Guidelines

## Project Structure & Module Organization
- `vmm.c` implements the userspace VMM entry point and main loop; treat it as the focus for feature work.
- `guest.S`, `halting_guest.S`, `io_guest.S`, `mmio_guest.S`, `min_guest.S`, `min_io_guest.S` are NASM guests; assemble one into `guest.bin` before launching.
- `Makefile` builds the monitor binary `vmm`; extend with new targets instead of ad-hoc scripts.
- `README.md` tracks high-level info; adjust alongside functional changes so quickstarts stay correct.

## Build, Test, and Development Commands
- `make` builds a statically linked `vmm` (gcc, `-O2 -Wall -static`).
- `make guests` assembles every guest (16-bit real-mode code, `BITS 16`/`ORG 0`) into a padded `*.bin`; `make run GUEST=io_guest` builds and launches one.
- `./vmm io_guest.bin` (or `sudo ./vmm …` outside the `kvm` group) launches the VM; omit the argument to load the default `./guest.bin`. The monitor auto-sizes guest memory to the image rounded to 4 KiB.
- `make clean` removes the monitor binary and stale build artifacts.

## Coding Style & Naming Conventions
- Follow the existing C pattern: 4-space indents, braces on new lines, `snake_case` for locals, and ALL_CAPS for macros/constants.
- Document non-obvious ioctl values or register layouts with short comments; prefer proximity over large block comments.
- NASM files use uppercase mnemonics, `_start` entry labels, and semicolon-prefixed inline commentary—mirror that structure when extending guests.

## Testing Guidelines
- No automated harness exists; exercise changes by running `sudo ./vmm` and watching exit reasons.
- When adding new guests, validate by single-stepping with `-d int` in QEMU or logging `run->exit_reason` branches.
- Share manual test steps in PRs, including host kernel version and whether KVM exits match expectations.

## Commit & Pull Request Guidelines
- Base commit messages on the existing imperative style (“Add Makefile”, “Add VMM…”); keep the first line under 72 characters.
- Reference related issues in the footer, and include brief rationale for architectural shifts.
- Pull requests should describe the guest/monitor interplay, link to guest binaries touched, and attach console output or traces demonstrating the change.

## Security & Runtime Notes
- Avoid checking in guest binaries; build them locally to prevent stale machine code.
- Running the monitor manipulates `/dev/kvm`; prefer non-root execution via `kvm` group membership, and call out required capabilities in PR discussions.
