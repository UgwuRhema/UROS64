# unrestricted means it yours
# figure out the building yourself
AS := /usr/bin/nasm
ASF := -f bin
#at least
#one commit
ASF2 := -f elf64
CC := /usr/bin/cc
CFLAGS := -ffreestanding -c -fno-pie -fno-stack-protector -mgeneral-regs-only -nostdlib -fno-builtin -Wall -Wextra -O2 -march=x86-64 -mno-red-zone -g
LD := /usr/bin/ld
LDFLAGS := -nostdlib -static
LINK := ./src/linker.ld

BOOT_SRC := ./boot/boot.asm
BOOT := ./boot/uboot
S2_SRC := ./boot/stage2.asm
S2 := ./boot/uboot2
KE_SRC := ./src/kernel/entry.asm
KE_O := ./src/kernel/entry.o
K := ./src/kernel/uroskrnl.c
K_O := ./src/kernel/uroskrnl.o
KER := ./src/kernel/uroskrnl.elf
KERN := ./src/kernel/uroskrnl
VGA := ./src/vga/vga.c
VGA_O := ./src/vga/vga.o
FUNC := ./src/func/func.c
FUNC_O := ./src/func/func.o
INT := ./src/interrupts/interrupts.c
INT_O := ./src/interrupts/interrupts.o
HAND := ./src/interrupts/handlers.c
HAND_O := ./src/interrupts/handlers.o
APIC := ./src/interrupts/apic.c
APIC_O := ./src/interrupts/apic.o
SHELL_SRC := ./src/shell/shell.c
SHELL_O := ./src/shell/shell.o
MOUSE := ./src/devices/mouse/mouse.c
MOUSE_O := ./src/devices/mouse/mouse.o
PMM := ./src/memory/pmm.c
PMM_O := ./src/memory/pmm.o
VMM := ./src/memory/vmm.c
VMM_O := ./src/memory/vmm.o
SOUND := ./src/devices/sound/sound.c
SOUND_O := ./src/devices/sound/sound.o
HEAP := ./src/memory/heap.c
HEAP_O := ./src/memory/heap.o
ATA := ./src/filesystem/ata.c
ATA_O := ./src/filesystem/ata.o
BDEV := ./src/filesystem/blockdev.c
BDEV_O := ./src/filesystem/blockdev.o
NOTHFS := ./src/filesystem/nothfs.c
NOTHFS_O := ./src/filesystem/nothfs.o
VFS := ./src/filesystem/vfs.c
VFS_O := ./src/filesystem/vfs.o
PROC := ./src/process/process.c
PROC_O := ./src/process/process.o

MKFS := ./src/filesystem/mkfs.c
MKFS_OUT := ./scripts/mkfs.nothfs 

SCRIPT1 := ./scripts/small_script.c
SCRIPT1_OUT := ./scripts/nthfs

IMG := uros.img
IMG2 := dummy.img

.PHONY: bloader
bloader: ./boot/boot.asm
	$(AS) $(ASF) -o $(BOOT) $(BOOT_SRC)
	chmod +x $(BOOT)
	$(AS) $(ASF) -o $(S2) $(S2_SRC)
	truncate -s 1024 $(S2)
	chmod +x $(S2)

#successful compile

nothfs:
	$(CC) -Wall -Wextra -g -O0 -march=native -o $(MKFS_OUT) $(MKFS)

script01:
	$(CC) -Wall -Wextra -g -O0 -march=native -o $(SCRIPT1_OUT) $(SCRIPT1)

kernel:
	$(MAKE) -C .
	$(AS) $(ASF2) -o $(KE_O) $(KE_SRC)
	$(CC) $(CFLAGS)	-o $(K_O) $(K)
	$(CC) $(CFLAGS) -o $(VGA_O) $(VGA)
	$(CC) $(CFLAGS) -o $(FUNC_O) $(FUNC)
	$(CC) $(CFLAGS) -o $(HAND_O) $(HAND)
	$(CC) $(CFLAGS) -o $(INT_O) $(INT)
	$(CC) $(CFLAGS) -o $(APIC_O) $(APIC)
	$(CC) $(CFLAGS) -o $(SHELL_O) $(SHELL_SRC)
	$(CC) $(CFLAGS) -o $(MOUSE_O) $(MOUSE)
	$(CC) $(CFLAGS) -o $(PMM_O) $(PMM)
	$(CC) $(CFLAGS) -o $(SOUND_O) $(SOUND)
	$(CC) $(CFLAGS) -o $(VMM_O) $(VMM)
	$(CC) $(CFLAGS) -o $(HEAP_O) $(HEAP)
	$(CC) $(CFLAGS) -o $(ATA_O) $(ATA)
	$(CC) $(CFLAGS) -o $(BDEV_O) $(BDEV)
	$(CC) $(CFLAGS) -o $(NOTHFS_O) $(NOTHFS)
	$(CC) $(CFLAGS) -o $(VFS_O) $(VFS)
	$(CC) $(CFLAGS) -o $(PROC_O) $(PROC)
	$(LD) $(LDFLAGS) -T $(LINK) -o $(KER) $(KE_O) $(K_O) $(VGA_O) $(FUNC_O) $(INT_O) $(HAND_O) \
	$(APIC_O) $(SHELL_O) $(MOUSE_O) $(PMM_O) $(SOUND_O) $(VMM_O) $(HEAP_O) $(ATA_O) $(BDEV_O) \
	$(NOTHFS_O) $(VFS_O) $(PROC_O)
	objcopy -O binary $(KER) $(KERN)
	cp $(KER) ./debug
	rm -rf $(KER)
img:
	qemu-img create -f raw $(IMG) 10M
#get in!

dummy:
	qemu-img create -f raw $(IMG2) 5M

iso:
	mkdir -p ./iso_root
	cp $(IMG) ./iso_root
	xorriso -as mkisofs \
		-no-emul-boot \
		-b uros.img \
		-boot-load-size 10 \
		-o uros.ISO \
		./iso_root
	rm -rf iso_root

# i added this line cause i wanted to commit hehe

load:
	dd if=$(BOOT) of=$(IMG) bs=512 count=1 conv=notrunc
	dd if=$(S2) of=$(IMG) bs=512 seek=1 conv=notrunc
	dd if=$(KERN) of=$(IMG) bs=512 seek=3 conv=notrunc

k:
	$(MAKE) -C . kernel
	$(MAKE) -C . load

max:
	$(MAKE) kernel
	$(MAKE) load
	$(MAKE) q

q:
	qemu-system-x86_64 \
		-boot order=c,menu=on \
		-drive format=raw,file=$(IMG),if=ide \
		-m 1.5G \
		-smp 4 \
		-cpu Skylake-Server-v5 \
		-machine pc,pcspk-audiodev=snd0 \
		-audiodev alsa,id=snd0 \
		-display gtk \
		-vga std \
		-serial stdio \
		2> /dev/null

#this is like a temporary build
#for every new addition that i wanted to test but not make default
#i would modify this rule to meet those needs
qtmp:
	qemu-system-x86_64 \
		-boot order=a \
		-drive format=raw,file=$(IMG),index=0,if=ide \
		-drive format=raw,file=$(IMG2),index=1,if=ide \
		-m 512M \
		-smp 3 \
		-cpu EPYC \
		-machine pc,pcspk-audiodev=snd0 \
		-audiodev alsa,id=snd0 \
		-display gtk \
		-vga std \
		-serial stdio	

q2:
	qemu-system-x86_64 \
		-boot order=a \
		-drive format=raw,file=$(IMG),if=ide \
		-m 512M \
		-smp 2 \
		-cpu Opteron_G2 \
		-machine pc,pcspk-audiodev=snd0 \
		-audiodev alsa,id=snd0 \
		-display gtk,gl=on \
		-vga std \
		-monitor stdio

qng:
	qemu-system-x86_64 \
		-boot order=a \
		-drive format=raw,file=$(IMG),if=ide \
		-m 512M \
		-smp 2 \
		-cpu Opteron_G2 \
		-machine pc,pcspk-audiodev=snd0 \
		-audiodev alsa,id=snd0 \
		-nographic \
		-vga none \


qemu-f:
	qemu-system-x86_64 \
		-boot order=a \
		-drive format=raw,file=$(IMG),if=ide \
		-m 512M \
		-smp 2 \
		-cpu Opteron_G2 \
		-machine pc,pcspk-audiodev=snd0 \
		-audiodev alsa,id=snd0 \
		-display gtk,full-screen=on \
		-vga std \
		-serial stdio \

gdb:
	qemu-system-x86_64 \
		-s \
		-S \
		-hda $(IMG) \
		-m 512 \
		-d int,cpu_reset,guest_errors -D log/qemu.log \
		-no-reboot -no-shutdown \
		-display gtk \
		-monitor stdio

clean:
	rm -rf $(IMG) $(IMG2)

nuke:
	rm -rf $(IMG) $(BOOT) $(S2) $(KERN)
	rm -f $(KE_O) $(K_O) $(VGA_O) $(FUNC_O) $(INT_O) $(HAND_O) $(APIC_O) $(SHELL_O) $(MOUSE_O) $(PMM_O)
