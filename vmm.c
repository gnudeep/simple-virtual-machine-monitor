#include <stdio.h>     // Standard I/O functions
#include <stdlib.h>    // For exit, etc.
#include <fcntl.h>     // For open()
#include <sys/ioctl.h> // For ioctl()
#include <sys/mman.h>  // For mmap()
#include <linux/kvm.h> // KVM definitions
#include <string.h>    // For memset()
#include <unistd.h>    // For close()
#include <stdint.h>    // For fixed-width integer types
#include <assert.h>    // For assert()
#include <sys/stat.h>  // For fstat()

#define GUEST_PAGE_SIZE 0x1000  // Smallest allocation granularity for guest memory
#define COUNTER_OFFSET 0x1000   // Example offset (not used directly here)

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
        perror("open /dev/kvm");
        exit(1);
    }

    // Create a virtual machine
    int vm = ioctl(kvm, KVM_CREATE_VM, 0);
    if (vm < 0)
    {
        perror("KVM_CREATE_VM");
        exit(1);
    }

    // Open the guest binary for reading
    FILE *f = fopen(guest_path, "rb");
    if (!f)
    {
        perror("fopen guest binary");
        exit(1);
    }

    struct stat st = {0};
    if (fstat(fileno(f), &st) < 0)
    {
        perror("fstat guest binary");
        exit(1);
    }

    size_t guest_image_size = (size_t)st.st_size;
    size_t guest_mem_size = guest_image_size
                                ? ((guest_image_size + GUEST_PAGE_SIZE - 1) / GUEST_PAGE_SIZE) * GUEST_PAGE_SIZE
                                : GUEST_PAGE_SIZE;

    // Allocate memory for the guest
    void *guest_mem = mmap(NULL, guest_mem_size, PROT_READ | PROT_WRITE,
                           MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (guest_mem == MAP_FAILED)
    {
        perror("mmap");
        exit(1);
    }

    // Set up the userspace memory region for the VM
    struct kvm_userspace_memory_region region = {
        .slot = 0,                     // Memory slot ID
        .guest_phys_addr = 0x0000,     // Guest physical address
        .memory_size = guest_mem_size, // Size of the memory region
        .userspace_addr = (uintptr_t)guest_mem, // Pointer to the memory
    };
    ioctl(vm, KVM_SET_USER_MEMORY_REGION, &region);

    // Create a virtual CPU
    int vcpu = ioctl(vm, KVM_CREATE_VCPU, 0);
    if (vcpu < 0)
    {
        perror("KVM_CREATE_VCPU");
        exit(1);
    }

    // Query the required size for mapping the VCPU state
    size_t vcpu_mmap_size = ioctl(kvm, KVM_GET_VCPU_MMAP_SIZE, 0);

    // Map the shared VCPU state into this process
    struct kvm_run *run = mmap(NULL, vcpu_mmap_size, PROT_READ | PROT_WRITE,
                               MAP_SHARED, vcpu, 0);
    if (run == MAP_FAILED)
    {
        perror("mmap vcpu");
        exit(1);
    }

    // Load the guest binary into the allocated guest memory
    size_t bytes_read = fread(guest_mem, 1, guest_image_size, f);
    if (bytes_read != guest_image_size)
    {
        if (ferror(f))
        {
            perror("fread error");
        }
        else
        {
            fprintf(stderr, "Unexpected EOF while reading %s.\n", guest_path);
        }
        exit(1);
    }
    if (guest_mem_size > guest_image_size)
    {
        memset((uint8_t *)guest_mem + guest_image_size, 0, guest_mem_size - guest_image_size);
    }
    fclose(f);

    // Initialize the guest registers before running
    struct kvm_regs regs = {
        .rip = 0x0,    // Start instruction pointer at 0
        .rax = 2,      // Example register value
        .rbx = 2,      // Example register value
        .rflags = 0x2, // Bit 1 must always be set for the CPU
    };

    // Clear the regs structure for safety
    memset(&regs, 0, sizeof(regs));

    // Apply the register configuration
    ioctl(vcpu, KVM_SET_REGS, &regs);

    // Retrieve the system registers
    struct kvm_sregs sregs;
    ioctl(vcpu, KVM_GET_SREGS, &sregs);

    // Configure a simple code segment so the CPU can execute instructions
    sregs.cs.base = 0;
    sregs.cs.selector = 0;

    // Apply the system register configuration
    ioctl(vcpu, KVM_SET_SREGS, &sregs);

    // Main loop to run the guest
    while (1)
    {
        // Run the guest
        // The KVM_RUN ioctl will block until the guest exits
        // or an error occurs
        if (ioctl(vcpu, KVM_RUN, 0) < 0)
        {
            perror("KVM_RUN");
            break;
        }
        // Handle exits from the guest
        if (run->exit_reason == KVM_EXIT_HLT)
        {
            printf("VM Halted(KVM_EXIT_HLT).\n");
            break;
        }
        else if (run->exit_reason == KVM_EXIT_INTERNAL_ERROR)
        {
            // Handle internal errors
            printf("Internal error(KVM_EXIT_INTERNAL_ERROR): %d\n", run->internal.suberror);
            break;
        }
        else if (run -> exit_reason == KVM_EXIT_EXCEPTION)
        {
            // Handle exceptions
            printf("Exception: %d\n", run->ex.exception);
            break;
        }
        else if (run->exit_reason == KVM_EXIT_MMIO)
        {
            // Handle MMIO exits
            printf("MMIO exit (KVM_EXIT_MMIO) at %llx\n", run->mmio.phys_addr);
            printf("\n");
        }
        else if (run->exit_reason == KVM_EXIT_IO)
        {
             // Handle I/O exits
            printf("VM EXIT IO (KVM_EXIT_IO).\n");
            break;
        }
        else
        {
            // Handle unhandled exit reasons
            printf("rip: 0x%llx\n", regs.rip);
            printf("Unhandled exit: reason=%d\n", run->exit_reason);
            break;
        }
    }

    return 0;
}
