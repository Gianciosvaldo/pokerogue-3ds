#include "football_render.h"
#include "football_playbook.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "pr_data.h"

bool football_render_init(FootballRenderer *r)
{
    if (!r || r->text) return false;
    r->text=C2D_TextBufNew(512);
    return r->text!=NULL;
}
void football_render_clear_sprites(FootballRenderer *r)
{
    if (!r) return;
    for (unsigned i=0;i<FB_RENDER_ACTOR_CAP;++i) { menu_sprite_free(&r->sprites[i]);rr_tex_free(r->compact[i]);r->compact[i]=NULL; }
    memset(r->sprite_bytes,0,sizeof r->sprite_bytes);r->total_sprite_bytes=0;
}
void football_render_free(FootballRenderer *r)
{
    if (!r) return;
    football_render_clear_sprites(r);
    if (r->text) C2D_TextBufDelete(r->text);
    memset(r,0,sizeof *r);
}
bool football_render_load_front(FootballRenderer *r, unsigned slot, const menu_mon *mon)
{
    if (!r || !r->text || !mon || slot>=FB_RENDER_ACTOR_CAP) return false;
    /* Unload before loading to keep transition memory bounded. A failed load
     * leaves this slot empty; render a marker until a suitable asset is chosen. */
    menu_sprite_free(&r->sprites[slot]);rr_tex_free(r->compact[slot]);r->compact[slot]=NULL;
    r->total_sprite_bytes-=r->sprite_bytes[slot]; r->sprite_bytes[slot]=0;
    if (!menu_sprite_load(&r->sprites[slot],mon,false)) return false; /* FRONT only */
    size_t bytes=0;
    rr_atlas *atlas=r->sprites[slot].atlas;
    for (int p=0;p<rr_atlas_pages(atlas);++p) bytes+=rr_tex_bytes(rr_atlas_page(atlas,p));
    if (bytes>FB_RENDER_TEXTURE_BUDGET-r->total_sprite_bytes) {
        menu_sprite_free(&r->sprites[slot]); return false;
    }
    r->sprite_bytes[slot]=bytes; r->total_sprite_bytes+=bytes;
    return true;
}
bool football_render_load_compact(FootballRenderer *r,unsigned slot,const menu_mon *mon)
{
    if(!r || !r->text || !mon || slot>=FB_RENDER_ACTOR_CAP)return false;
    menu_sprite_free(&r->sprites[slot]);rr_tex_free(r->compact[slot]);r->compact[slot]=NULL;
    r->total_sprite_bytes-=r->sprite_bytes[slot];r->sprite_bytes[slot]=0;
    menu_sprite original={0};if(!menu_sprite_load(&original,mon,false))return false;
    const rr_frame *frame=menu_sprite_frame(&original,0);rr_tex *thumbnail=rr_tex_thumbnail(frame,64);
    menu_sprite_free(&original);if(!thumbnail)return false;
    size_t bytes=rr_tex_bytes(thumbnail);
    if(bytes>FB_RENDER_TEXTURE_BUDGET-r->total_sprite_bytes){rr_tex_free(thumbnail);return false;}
    r->compact[slot]=thumbnail;r->compact_frame[slot]=rr_tex_frame(thumbnail);
    r->sprite_bytes[slot]=bytes;r->total_sprite_bytes+=bytes;return true;
}
const rr_frame *football_render_front_frame(const FootballRenderer *r,
                                            unsigned slot, uint32_t animation_ms)
{
    if(!r || slot>=FB_RENDER_ACTOR_CAP)return NULL;
    return r->compact[slot]?&r->compact_frame[slot]:menu_sprite_frame(&r->sprites[slot],animation_ms);
}
bool football_render_draw_sprite_pose(const rr_frame *front, float x, float y,
                                      float scale, bool faces_left,
                                      float stretch_x, float stretch_y, float angle)
{
    if (!front || !isfinite(x) || !isfinite(y) || !isfinite(scale) || scale<=0 ||
        !isfinite(stretch_x) || !isfinite(stretch_y) || stretch_x<=0 || stretch_y<=0 || !isfinite(angle)) return false;
    Tex3DS_SubTexture sub;
    C2D_Image image;
    if (!rr_frame_c2d_image(front,&image,&sub)) return false;
    float scale_x=(faces_left ? -scale : scale)*stretch_x, scale_y=scale*stretch_y;
    C2D_DrawParams params={
        {x+(front->off_x-front->src_w*.5f)*scale_x,
         y+(front->off_y-front->src_h*.5f)*scale_y,
         front->w*scale_x,front->h*scale_y}, {0,0}, .2f, 0
    };
    /* The PICA200 culls negative-width quads. Preserve the requested -1 X
     * transform in the wrapper, then submit equivalent UVs and positive width. */
    if (params.pos.w<0) {
        params.pos.x+=params.pos.w;
        params.pos.w=-params.pos.w;
        float left=sub.left; sub.left=sub.right; sub.right=left;
    }
    if (angle!=0) {
        /* citro2d puts pos at the pivot and takes the pivot as an offset into the quad: turn about (x, y). */
        params.center.x=x-params.pos.x;
        params.center.y=y-params.pos.y;
        params.pos.x=x;
        params.pos.y=y;
        params.angle=angle;
    }
    return C2D_DrawImage(image,&params,NULL);
}
bool football_render_draw_sprite(const rr_frame *front, float x, float y,
                                 float scale, bool faces_left)
{
    return football_render_draw_sprite_pose(front,x,y,scale,faces_left,1,1,0);
}
