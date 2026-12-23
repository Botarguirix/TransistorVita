// Relleno de codigo que nadie ejecuta: vita-elf-create se cae (0xC0000374) con ciertos tamanos de programa. Medido con +4, +16 y +32 KB: pasa; con +64 KB vuelve a caer.
// Si el empaquetado vuelve a fallar con ese codigo, cambiar RELLENO en CMakeLists.txt (p. ej. 4096 o 32768).
#define TX(x) #x
#define T(x) TX(x)
__asm__(".section .text.relleno,\"ax\",%progbits\n.global relleno_velf\n.align 4\nrelleno_velf: .space " T(RELLENO) "\n.text\n");
