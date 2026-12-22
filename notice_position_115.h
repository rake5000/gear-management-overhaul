#ifndef GT_NOTICE_POSITION_115_H
#define GT_NOTICE_POSITION_115_H

#include <stdbool.h>
#include <stdint.h>
#include <string.h>
#include <math.h>

typedef struct {float x,y;} NoticeVec;
_Static_assert(sizeof(NoticeVec)==8,"Native ImVec2 layout");

/* DK2 116 only, on the ImGui rendering thread. Verified in
   dk2-symbol-checks 12e647ae35650a7ff33eaa32adcce86838d3b17d.
   The caller must immediately call Begin on success, then End. */
static inline bool notice_position_115(void *context, const NoticeVec *cursor) {
    unsigned char *g=context;
    if(!g || !g[0x3db4])return false; /* WithinFrameScope */
    unsigned char *n=g+0x3f30; /* NextWindowData */
    int32_t flags,count;
    memcpy(&flags,n,sizeof flags);
    memcpy(&count,g+0x4028,sizeof count);
    if(flags!=0 || count<1)return false;
    void **views;
    memcpy(&views,g+0x4030,sizeof views);
    if(!views || !views[0])return false;
    const unsigned char *view=views[0];
    NoticeVec pos,size;
    memcpy(&pos,view+4,sizeof pos);
    memcpy(&size,view+12,sizeof size);
    NoticeVec anchor={pos.x+size.x*0.5f,pos.y+size.y*0.5f};
    NoticeVec pivot={0.5f,0.5f};
    if (!(size.x > 0 && size.y > 0) || !isfinite(anchor.x) || !isfinite(anchor.y)) return false;
    if (cursor && cursor->x >= pos.x && cursor->x < pos.x + size.x &&
        cursor->y >= pos.y && cursor->y < pos.y + size.y) {
        // Put the notice on the side of the cursor with more space.
        pivot.x = cursor->x > anchor.x ? 1.0f : 0.0f;
        pivot.y = cursor->y > anchor.y ? 1.0f : 0.0f;
        anchor.x = cursor->x + (pivot.x ? -12.0f : 12.0f);
        anchor.y = cursor->y + (pivot.y ? -8.0f : 8.0f);
    }
    const int32_t always=1,has_pos=1;
    memcpy(n+4,&always,sizeof always);
    memcpy(n+16,&anchor,sizeof anchor);
    memcpy(n+24,&pivot,sizeof pivot);
    memcpy(n,&has_pos,sizeof has_pos); /* Publish HasPos last. */
    return true;
}
#endif
