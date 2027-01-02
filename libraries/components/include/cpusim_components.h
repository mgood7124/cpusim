#ifndef CPUSIM_COMPONENTS_H
#define CPUSIM_COMPONENTS_H
#include <stdint.h>
#include "cpusim_vector.h"
#ifdef __cplusplus
extern "C" {
#endif
typedef struct CsComponentDescriptor {
    int id;
    int gate_type; /* Numeric CsGateType-compatible value; no simulator dependency. */
    const char* name;
    const char* category;
    const char* description;
} CsComponentDescriptor;
typedef struct CsComponentItem { int id; CsRect bounds; } CsComponentItem;
int cs_components_count(void);
const CsComponentDescriptor* cs_components_get(int index);
/* Responsive row-major palette layout. Returns required item count; writes at most capacity items. */
int cs_components_layout(CsRect bounds,float item_height,float gap,CsComponentItem* items,int capacity);
/* Draws the same component catalog using only the portable vector canvas. */
int cs_components_draw(CsVectorCanvas* canvas,CsRect bounds,float item_height,float gap,int selected_id,
                       CsColor panel,CsColor tile,CsColor selected,CsColor text_color);
#ifdef __cplusplus
}
#endif
#endif
