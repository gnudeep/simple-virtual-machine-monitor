#include <stdio.h>     // Standard I/O functions
#include <stdlib.h>    // For exit, etc.
#include <fcntl.h>     // For open()
#include <sys/ioctl.h> // For ioctl()
#include <sys/mman.h>  // For mmap()
#include <linux/kvm.h> // KVM definitions
#include <string.h>    // For memset()
#include <unistd.h>    // For close()
#include <stdint.h>    // For fixed-width integer types
#include <sys/stat.h>  // For fstat()

#define GUEST_PAGE_SIZE 0x1000  // Smallest allocation granularity for guest memory
#define REAL_MODE_LIMIT 0x10000 // A real-mode segment (and SP) covers 64 KiB
#define MAX_DEVICE_EXITS 16     // Stop after this many I/O + MMIO exits (looping guests)
#define MMIO_READ_VALUE 0x00    // Byte pattern returned to the guest for MMIO reads
#define IO_READ_VALUE 0xff      // Byte pattern returned for IN (like an empty ISA bus)

// Print the failing call and terminate; used for setup steps that cannot recover.
static void die(const char *what)
{
    perror(what);
    exit(1);
}

// Decode a little-endian buffer of 1, 2, 4 or 8 bytes into an integer.
static uint64_t le_value(const uint8_t *data, uint32_t len)
{
    uint64_t value = 0;
    for (uint32_t i = 0; i < len && i < 8; i++)
    {
        value |= (uint64_t)data[i] << (8 * i);
    }
    return value;
}

static void print_rip(int vcpu)
{
    struct kvm_regs regs;
    if (ioctl(vcpu, KVM_GET_REGS, &regs) < 0)
    {
        perror("KVM_GET_REGS");
        return;
    }
    printf("  rip=0x%llx rax=0x%llx rcx=0x%llx rdx=0x%llx\n",
           regs.rip, regs.rax, regs.rcx, regs.rdx);
}

int main(int argc, char **argv)
{
    const char *guest_path = "guest.bin";

    if (argc > 2)
    {
        fprintf(stderr, "Usage: %s [guest_image.bin]\n", argv[0]);
        exit(1);
    }
    if (argc == 2)
    {
        guest_path = argv[1];
    }

    // Open the KVM device for virtualization
    int kvm = open("/dev/kvm", O_RDWR | O_CLOEXEC);
    if (kvm < 0)
    {
        die("open /dev/kvm");
    }

    // The KVM API version has been 12 since Linux 2.6.22; anything else is unsupported
    int api_version = ioctl(kvm, KVM_GET_API_VERSION, 0);
    if (api_version != KVM_API_VERSION)
    {
        fprintf(stderr, "KVM API version %d, expected %d\n", api_version, KVM_API_VERSION);
        exit(1);
    }

    // Create a virtual machine
    int vm = ioctl(kvm, KVM_CREATE_VM, 0);
    if (vm < 0)
    {
        die("KVM_CREATE_VM");
    }

    // Open the guest binary for reading
    FILE *f = fopen(guest_path, "rb");
    if (!f)
    {
        die("fopen guest binary");
    }

    struct stat st = {0};
    if (fstat(fileno(f), &st) < 0)
    {
        die("fstat guest binary");
    }

    size_t guest_image_size = (size_t)st.st_size;
    size_t guest_mem_size = guest_image_size
                                ? ((guest_image_size + GUEST_PAGE_SIZE - 1) / GUEST_PAGE_SIZE) * GUEST_PAGE_SIZE
                                : GUEST_PAGE_SIZE;

    // Allocate memory for the guest (anonymous mappings are already zero-filled)
    void *guest_mem = mmap(NULL, guest_mem_size, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (guest_mem == MAP_FAILED)
    {
        die("mmap guest memory");
    }

    // Load the guest binary into the allocated guest memory
    size_t bytes_read = fread(guest_mem, 1, guest_image_size, f);
    if (bytes_read != guest_image_size)
    {
        if (ferror(f))
        {
            perror("fread guest binary");
        }
        else
        {
            fprintf(stderr, "Unexpected EOF while reading %s.\n", guest_path);
        }
        exit(1);
    }
    fclose(f);

    // Back guest physical addresses [0, guest_mem_size) with our buffer.
    // Accesses above that range have no RAM behind them and exit as KVM_EXIT_MMIO.
    struct kvm_userspace_memory_region region = {
        .slot = 0,                              // Memory slot ID
        .guest_phys_addr = 0x0000,              // Guest physical address
        .memory_size = guest_mem_size,          // Size of the memory region
        .userspace_addr = (uintptr_t)guest_mem, // Pointer to the memory
    };
    if (ioctl(vm, KVM_SET_USER_MEMORY_REGION, &region) < 0)
    {
        die("KVM_SET_USER_MEMORY_REGION");
    }

    // Create a virtual CPU
    int vcpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    if (vcpu < 0)
    {
        die("KVM_CREATE_VCPU");
    }

    // Query the required size for mapping the VCPU state
    int vcpu_mmap_size = ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0);
    if (vcpu_mmap_size < (int)sizeof(struct kvm_run))
    {
        die("KVM_GET_VCPU_MMAP_SIZE");
    }

    // Map the shared VCPU state (struct kvm_run) into this process
    struct kvm_run *run = mmap(NULL, (size_t)vcpu_mmap_size, PROT_READ | PROT_WRITE,
                               MAP_SHARED, vcpu, 0);
    if (run == MAP_FAILED)
    {
        die("mmap vcpu");
    }

    // A fresh vCPU starts in 16-bit real mode (CR0.PE = 0), so guests are
    // assembled with BITS 16. Point every segment at physical address 0 so
    // that guest offsets equal guest physical addresses.
    struct kvm_sregs sregs;
    if (ioctl(vcpu, KVM_GET_SREGS, &sregs) < 0)
    {
        die("KVM_GET_SREGS");
    }
    struct kvm_segment *segs[] = {&sregs.cs, &sregs.ds, &sregs.es,
                                  &sregs.fs, &sregs.gs, &sregs.ss};
    for (size_t i = 0; i < sizeof(segs) / sizeof(segs[0]); i++)
    {
        segs[i]->base = 0;
        segs[i]->selector = 0;
    }
    if (ioctl(vcpu, KVM_SET_SREGS, &sregs) < 0)
    {
        die("KVM_SET_SREGS");
    }

    // Initialize the guest registers before running
    struct kvm_regs regs;
    memset(&regs, 0, sizeof(regs));
    regs.rip = 0x0;    // Start executing at the first byte of the image
    regs.rflags = 0x2; // Bit 1 is reserved and must always be set
    // Stack grows down from the top of guest RAM (capped to the 64 KiB a real-mode SP can reach)
    regs.rsp = guest_mem_size < REAL_MODE_LIMIT ? guest_mem_size : REAL_MODE_LIMIT - 2;
    if (ioctl(vcpu, KVM_SET_REGS, &regs) < 0)
    {
        die("KVM_SET_REGS");
    }

    printf("Loaded %s (%zu bytes) into %zu bytes of guest RAM.\n",
           guest_path, guest_image_size, guest_mem_size);

    // Main loop to run the guest
    int device_exits = 0;
    int running = 1;
    while (running)
    {
        // KVM_RUN blocks until the guest exits or an error occurs
        if (ioctl(vcpu, KVM_RUN, 0) < 0)
        {
            perror("KVM_RUN");
            break;
        }

        switch (run->exit_reason)
        {
        case KVM_EXIT_HLT:
            printf("VM halted (KVM_EXIT_HLT).\n");
            print_rip(vcpu);
            running = 0;
            break;

        case KVM_EXIT_IO:
        {
            // The data for port I/O lives inside the kvm_run mapping at data_offset
            uint8_t *data = (uint8_t *)run + run->io.data_offset;
            uint32_t bytes = (uint32_t)run->io.size * run->io.count;
            if (run->io.direction == KVM_EXIT_IO_OUT)
            {
                printf("I/O exit (KVM_EXIT_IO): OUT port=0x%x size=%u value=0x%llx\n",
                       run->io.port, run->io.size,
                       (unsigned long long)le_value(data, run->io.size));
            }
            else
            {
                // Satisfy the IN; KVM copies this into the guest register on the next KVM_RUN
                memset(data, IO_READ_VALUE, bytes);
                printf("I/O exit (KVM_EXIT_IO): IN  port=0x%x size=%u -> 0x%llx\n",
                       run->io.port, run->io.size,
                       (unsigned long long)le_value(data, run->io.size));
            }
            break;
        }

        case KVM_EXIT_MMIO:
            if (run->mmio.is_write)
            {
                printf("MMIO exit (KVM_EXIT_MMIO): write addr=0x%llx len=%u value=0x%llx\n",
                       run->mmio.phys_addr, run->mmio.len,
                       (unsigned long long)le_value(run->mmio.data, run->mmio.len));
            }
            else
            {
                // Satisfy the read; KVM completes the guest instruction on the next KVM_RUN
                memset(run->mmio.data, MMIO_READ_VALUE, sizeof(run->mmio.data));
                printf("MMIO exit (KVM_EXIT_MMIO): read  addr=0x%llx len=%u -> 0x%llx\n",
                       run->mmio.phys_addr, run->mmio.len,
                       (unsigned long long)le_value(run->mmio.data, run->mmio.len));
            }
            break;

        case KVM_EXIT_SHUTDOWN:
            // Usually a triple fault, e.g. the guest ran off the end of its code
            printf("VM shutdown (KVM_EXIT_SHUTDOWN).\n");
            print_rip(vcpu);
            running = 0;
            break;

        case KVM_EXIT_FAIL_ENTRY:
            printf("VM entry failed (KVM_EXIT_FAIL_ENTRY): hardware reason=0x%llx\n",
                   (unsigned long long)run->fail_entry.hardware_entry_failure_reason);
            running = 0;
            break;

        case KVM_EXIT_INTERNAL_ERROR:
            printf("Internal error (KVM_EXIT_INTERNAL_ERROR): suberror=%u\n",
                   run->internal.suberror);
            print_rip(vcpu);
            running = 0;
            break;

        case KVM_EXIT_EXCEPTION:
            printf("Exception (KVM_EXIT_EXCEPTION): vector=%u error_code=%u\n",
                   run->ex.exception, run->ex.error_code);
            print_rip(vcpu);
            running = 0;
            break;

        default:
            printf("Unhandled exit: reason=%u\n", run->exit_reason);
            print_rip(vcpu);
            running = 0;
            break;
        }

        // Guests such as min_io_guest exit forever; stop after a fixed number of device exits
        if (running && (run->exit_reason == KVM_EXIT_IO || run->exit_reason == KVM_EXIT_MMIO) &&
            ++device_exits >= MAX_DEVICE_EXITS)
        {
            printf("Stopping after %d I/O/MMIO exits.\n", MAX_DEVICE_EXITS);
            running = 0;
        }
    }

    munmap(run, (size_t)vcpu_mmap_size);
    munmap(guest_mem, guest_mem_size);
    close(vcpu);
    close(vm);
    close(kvm);
    return 0;
}
