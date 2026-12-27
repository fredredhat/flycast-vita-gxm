/*
 * GXM41_SCE_GAP01
 * Reserve une marge entre les segments ELF
 * pour les informations ajoutees par vita-elf-create.
 */
SECTIONS
{
    . = (ALIGN(0x10000) - . < 0x4000)
        ? ALIGN(0x10000) + 0x10
        : .;
}
INSERT AFTER .eh_frame;
