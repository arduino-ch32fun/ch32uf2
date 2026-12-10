/* Relocatable LTO stage only. Do not apply picolibc's default executable
 * memory layout here. boot.ld enforces the chip-specific boot region on the final
 * native-code link, including the fixed installation marker and RAM limits.
 * Keep input sections distinct for final --gc-sections and RAM placement.
 */
SECTIONS {}
