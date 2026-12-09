OUTPUT_FORMAT(elf32-i386)
OUTPUT_ARCH(i386)
BASE_ADDRESS = 0x8000;

ENTRY(mb2_entry16)
SECTIONS
{
    . = BASE_ADDRESS;
    .text : {
        *(.text .text.*)
    }

    /* Keep ELF metadata out of the flat boot image. */
    .note.gnu.build-id 0 (INFO) : { *(.note.gnu.build-id) }
    .note.gnu.property 0 (INFO) : { *(.note.gnu.property) }

    /DISCARD/ : {
        *(.eh_frame) *(.eh_frame_hdr)
    }
}
