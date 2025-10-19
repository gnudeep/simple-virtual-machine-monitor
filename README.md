# simple-virtual-machine-monitor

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
1. Assemble the guest you want to execute (skip if you already ran `make guests`):
   ```bash
   nasm -f bin guest.S -o guest.bin
   ```
   *Optional:* run `truncate -s 4096 guest.bin` if you want to keep the image tiny; otherwise the monitor allocates enough memory for the full binary.
2. Launch the monitor with the guest image:
   ```bash
   sudo ./vmm guest.bin   # omit guest.bin to use the default ./guest.bin
   ```
3. Inspect the console output for KVM exit reasons to verify the guest behaviour.

## Clean
```bash
make clean
```
