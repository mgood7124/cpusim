#ifndef CPUSIM_PSP_TEXT_ATLAS_H
#define CPUSIM_PSP_TEXT_ATLAS_H
#include "../../libraries/vector/include/cpusim_vector.h"
/* Fixed 256x256 8-bit SDF atlas (64 KiB), 128 cached glyphs and 1024
   submitted glyphs. Initialise after sceGuInit; call only inside a GU frame. */
int psp_text_atlas_init(void);
void psp_text_atlas_shutdown(void);
void psp_text_atlas_draw_batch(void *user,const CsVectorSdfGlyph *glyphs,uint32_t count);
uint32_t psp_text_atlas_memory_bytes(void);
#endif
