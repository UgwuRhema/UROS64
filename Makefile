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
LINK := ./source/kernel_linker_script.ld

BOOT_SRC := ./bootloader/boot.asm
BOOT := ./bootloader/uboot
S2_SRC := ./bootloader/stage2.asm
S2 := ./bootloader/uboot2
KE_SRC := ./source/uroskrnl/kernel_entry.S
KE_O := ./source/uroskrnl/kernel_entry.o
K := ./source/uroskrnl/uroskrnl.c
K_O := ./source/uroskrnl/uroskrnl.o
KER := ./source/uroskrnl/uroskrnl.elf
KERN := ./source/uroskrnl/uroskrnl
VGA := ./source/VGA_funcs/VGA.c
VGA_O := ./source/VGA_funcs/VGA.o
FUNC := ./source/functions/functions.c
FUNC_O := ./source/functions/functions.o
INT := ./source/interrupts/interrupts.c
INT_O := ./source/interrupts/interrupts.o
HAND := ./source/interrupts/handlers.c
HAND_O := ./source/interrupts/handlers.o
APIC := ./source/interrupts/kernel_apic.c
APIC_O := ./source/interrupts/kernel_apic.o
SHELL_SRC := ./source/shell/shell.c
SHELL_O := ./source/shell/shell.o
MOUSE := ./source/devices/mouse/mouse.c
MOUSE_O := ./source/devices/mouse/mouse.o
PMM := ./source/memory/physical-mm.c
PMM_O := ./source/memory/physical-mm.o
VMM := ./source/memory/virtual-mm.c
VMM_O := ./source/memory/virtual-mm.o
SOUND := ./source/devices/sound/sound.c
SOUND_O := ./source/devices/sound/sound.o
HEAP := ./source/memory/kernel_heap.c
HEAP_O := ./source/memory/kernel_heap.o
ATA := ./source/filesystem/ata_drv.c
ATA_O := ./source/filesystem/ata_drv.o
BDEV := ./source/filesystem/blockdev.c
BDEV_O := ./source/filesystem/blockdev.o
NOTHFS := ./source/filesystem/nothfs.c
NOTHFS_O := ./source/filesystem/nothfs.o
VFS := ./source/filesystem/virtual_fs.c
VFS_O := ./source/filesystem/virtual_fs.o
PROC := ./source/process/process.c
PROC_O := ./source/process/process.o

MKFS := ./source/filesystem/mkfs.c
MKFS_OUT := ./scripts/mkfs.nothfs 

SCRIPT1 := ./scripts/small_script.c
SCRIPT1_OUT := ./scripts/nthfs

IMG := uros.img
IMG2 := dummy.img

.PHONY: bloader
bloader: ./bootloader/boot.asm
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
		-display curses \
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
		-serial stdio \
		2> /dev/null	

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
