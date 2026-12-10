# simple-virtual-machine-monitor

A minimal KVM-based virtual machine monitor (`vmm.c`) and a set of tiny guests that each trigger a different kind of VM exit.

## How it works
- `vmm` opens `/dev/kvm`, creates a VM with one vCPU, and maps the guest image at guest physical address 0. Guest RAM is the image size rounded up to 4 KiB; the Makefile pads every guest to 4096 bytes.
- The vCPU is left in **16-bit real mode** (the state a fresh vCPU starts in), with all segment bases set to 0. That is why every guest is assembled with `BITS 16`.
- Execution starts at offset 0 with the stack pointer at the top of guest RAM.
- The monitor loops on `KVM_RUN` and reports each exit: port I/O and MMIO are printed and the guest resumes; HLT, shutdown, entry failures, internal errors and unhandled exits stop the VM and print the guest registers. Runs stop after 16 I/O/MMIO exits so that looping guests end on their own.

## Guests
| Source | What it does | Expected exits |
| --- | --- | --- |
| `guest.S` | Increments a counter in memory | `KVM_EXIT_HLT`, `rax=0x1` |
| `halting_guest.S` | Sums 1..100 | `KVM_EXIT_HLT`, `rax=0x13ba` (5050) |
| `io_guest.S` | Sums 1..100, writes to port `0x1234` | `OUT 0x56`, `OUT 0x13ba`, then `KVM_EXIT_HLT` |
| `mmio_guest.S` | Sums 1..100, writes and reads address `0x2000` (no RAM there) | MMIO write `0x13ba`, MMIO read, then `KVM_EXIT_HLT` |
| `min_guest.S` | Spins forever | none; stop with Ctrl-C |
| `min_io_guest.S` | Writes to port `0x1234` forever | repeated `KVM_EXIT_IO` until the 16-exit limit |

## Prerequisites
- Linux host with `/dev/kvm` available and the current user in the `kvm` group (or `sudo` access).
- `gcc` with support for static linking, `nasm`, `make`, and `truncate`.

## Build
```bash
make            # builds vmm and every guest binary listed in the Makefile
# or
make monitor    # builds only the vmm userspace monitor
make guests     # assembles and pads the sample guest images
```

## Run
```bash
make run                    # builds and runs guest.bin
make run GUEST=io_guest     # builds and runs io_guest.bin
./vmm mmio_guest.bin        # or run an image directly (prefix with sudo if you are not in the kvm group)
```
Inspect the console output for KVM exit reasons and compare against the table above.

## Clean
```bash
make clean
```
