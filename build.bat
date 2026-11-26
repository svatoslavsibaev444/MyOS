@echo off
nasm -f bin    boot.asm -o boot.bin
nasm -f elf32  kernel_entry.asm -o kernel_entry.o
i686-elf-gcc -m32 -ffreestanding -fno-pie -fno-stack-protector -O2 -Wall -Wextra -c kernel.c -o kernel.o
i686-elf-gcc -m32 -ffreestanding -fno-pie -fno-stack-protector -O2 -Wall -Wextra -c keyboard.c -o keyboard.o
i686-elf-gcc -T linker.ld -o kernel_full.elf -ffreestanding -m32 -nostdlib kernel_entry.o kernel.o keyboard.o -lgcc
i686-elf-objcopy -O binary -S kernel_full.elf kernel.bin

copy /b boot.bin + kernel.bin myos.img
powershell -NoProfile -Command "$s=[IO.File]::OpenWrite('myos.img'); $s.SetLength(1474560); $s.Close()"

"C:\Program Files\qemu\qemu-system-x86_64.exe" -drive format=raw,file=myos.img
