/* standing.c - LL_StandingPictureMV standing pictures for message boxes.
   Keeps the opening's \FF[A18]\MM[yes] style dialogue CG presentation. */
#include "standing.h"
#include "gfx.h"
#include "standing_data.h"

#define ST_SLOTS 4
#define STAND_SCALE fbits(0x3EF00000u)   /* 480/1024: UI-space scale (same as pictures) */

enum {
    SM_NONE = 0, SM_YES, SM_YESYES, SM_NO, SM_NOSLOW, SM_JUMP, SM_JUMPJUMP,
    SM_JUMPLOOP, SM_SHAKE, SM_SHAKELOOP, SM_RUNLEFT, SM_RUNRIGHT,
    SM_NOSLOWLOOP, SM_BREATHING, SM_BREATHING2, SM_HUW
};

typedef struct {
    int show;          /* the script's showSPicture flag */
    int has_image;
    char image[32];
    int base_x, base_y; /* 1024x576-space top-left */
    int opacity;        /* target opacity from sPictures */
    int alpha;          /* current opacity 0..opacity */
    int motion;
    int anim_count;     /* LL animationCount (counts down) */
    int dx, dy;         /* accumulated animation offset, in 1024x576 pixels */
    int used;
} StandingSlot;

static StandingSlot slots[ST_SLOTS];
static int hold_mode = 0;

static const StandingDef *find_def(const char *id) {
    for (int i = 0; i < STANDING_DEF_COUNT; i++)
        if (strcmp(standing_defs[i].id, id) == 0) return &standing_defs[i];
    return NULL;
}

static int motion_from_name(const char *s) {
    if (!s || !s[0]) return SM_NONE;
    if (strcmp(s, "yes") == 0) return SM_YES;
    if (strcmp(s, "yesyes") == 0) return SM_YESYES;
    if (strcmp(s, "no") == 0) return SM_NO;
    if (strcmp(s, "noslow") == 0) return SM_NOSLOW;
    if (strcmp(s, "jump") == 0) return SM_JUMP;
    if (strcmp(s, "jumpjump") == 0) return SM_JUMPJUMP;
    if (strcmp(s, "jumploop") == 0) return SM_JUMPLOOP;
    if (strcmp(s, "shake") == 0) return SM_SHAKE;
    if (strcmp(s, "shakeloop") == 0) return SM_SHAKELOOP;
    if (strcmp(s, "runleft") == 0) return SM_RUNLEFT;
    if (strcmp(s, "runright") == 0) return SM_RUNRIGHT;
    if (strcmp(s, "noslowloop") == 0) return SM_NOSLOWLOOP;
    if (strcmp(s, "breathing") == 0) return SM_BREATHING;
    if (strcmp(s, "breathing2") == 0) return SM_BREATHING2;
    if (strcmp(s, "huwahuwa") == 0) return SM_HUW;
    return SM_NONE;
}

static int motion_len(int m) {
    switch (m) {
    case SM_YES: return 24;
    case SM_YESYES: return 48;
    case SM_NO: return 24;
    case SM_NOSLOW: return 48;
    case SM_JUMP: return 24;
    case SM_JUMPJUMP: return 48;
    case SM_JUMPLOOP: return 48;
    case SM_SHAKE: return 1;
    case SM_SHAKELOOP: return 1;
    case SM_RUNLEFT: case SM_RUNRIGHT: return 1;
    case SM_NOSLOWLOOP: return 96;
    case SM_BREATHING: case SM_BREATHING2: return 96;
    case SM_HUW: return 192;
    default: return 0;
    }
}

void standing_reset(void) {
    memset(slots, 0, sizeof(slots));
    hold_mode = 0;
}

static void set_slot(int n, const char *id) {
    StandingSlot *s = &slots[n];
    const StandingDef *d = find_def(id);
    if (!d) {
        s->show = 0;
        s->has_image = 0;
        return;
    }
    if (s->has_image && strcmp(s->image, id) != 0) {
        char oldlogical[96];
        snprintf(oldlogical, sizeof(oldlogical), "pictures/%s", s->image);
        tex_invalidate(oldlogical);
    }
    s->has_image = 1;
    snprintf(s->image, sizeof(s->image), "%s", id);
    s->opacity = d->opacity > 0 ? d->opacity : 255;
    switch (n) {
    case 0: s->base_x = d->x;  s->base_y = d->y;  break;
    case 1: s->base_x = d->x2; s->base_y = d->y2; break;
    case 2: s->base_x = d->x3; s->base_y = d->y3; break;
    default: s->base_x = d->x4; s->base_y = d->y4; break;
    }
    s->dx = 0; s->dy = 0;
    s->show = 1;
    s->used = 1;
}

/* Find the first occurrence of \[F...F][arg] / \[M...M][arg].  Unlike a
   plain strstr, this rejects longer F/M runs that are a different code. */
static int find_char_code(const char *text, char type, int count, char *arg, int cap) {
    const char *p = text;
    while ((p = strchr(p, '\\')) != NULL) {
        int k = 0;
        while (k < count && p[1 + k] == type) k++;
        if (k == count && p[1 + k] == '[') {
            const char *e = strchr(p + 2 + k, ']');
            if (e) {
                int n = (int)(e - (p + 2 + k));
                if (n > cap - 1) n = cap - 1;
                memcpy(arg, p + 2 + k, n);
                arg[n] = 0;
                return 1;
            }
        }
        p++;
    }
    return 0;
}

void standing_parse_lines(const char *const *lines, int nlines) {
    int total = 0;
    for (int i = 0; i < nlines; i++) total += (int)strlen(lines[i]) + 1;
    char *text = (char *)xmalloc(total + 2);
    text[0] = 0;
    for (int i = 0; i < nlines; i++) {
        if (i) strcat(text, "\n");
        strcat(text, lines[i]);
    }

    for (int i = 0; i < ST_SLOTS; i++) slots[i].used = 0;
    for (int i = 0; i < ST_SLOTS; i++) {
        char id[32];
        if (find_char_code(text, 'F', i + 1, id, sizeof(id))) set_slot(i, id);
    }
    for (int i = 0; i < ST_SLOTS; i++) {
        if (!slots[i].used) {
            if (!hold_mode) {
                slots[i].show = 0;
                slots[i].motion = SM_NONE;
                slots[i].anim_count = 0;
            }
        }
    }
    for (int i = 0; i < ST_SLOTS; i++) {
        char m[32];
        if (find_char_code(text, 'M', i + 1, m, sizeof(m)) && slots[i].show) {
            int mi = motion_from_name(m);
            slots[i].motion = mi;
            slots[i].anim_count = motion_len(mi);
        }
    }
    free(text);
}

static void animation_step(StandingSlot *s) {
    int c = s->anim_count;
    if (c <= 0) return;
    switch (s->motion) {
    case SM_YES:
        if (c > 12) s->dy += 2; else s->dy -= 2;
        c--; break;
    case SM_YESYES:
        if (c > 36) s->dy += 2; else if (c > 24) s->dy -= 2;
        else if (c > 12) s->dy += 2; else s->dy -= 2;
        c--; break;
    case SM_NO:
        if (c > 18) s->dx += 2; else if (c > 6) s->dx -= 2; else s->dx += 2;
        c--; break;
    case SM_NOSLOW:
        if (c > 36) s->dx += 1; else if (c > 12) s->dx -= 1; else s->dx += 1;
        c--; break;
    case SM_JUMP:
        if (c > 12) s->dy -= 2; else s->dy += 2;
        c--; break;
    case SM_JUMPJUMP:
        if (c > 36) s->dy -= 2; else if (c > 24) s->dy += 2;
        else if (c > 12) s->dy -= 2; else s->dy += 2;
        c--; break;
    case SM_JUMPLOOP:
        if (c > 36) s->dy -= 2; else if (c > 24) s->dy += 2;
        c--; if (c == 0) c = 48; break;
    case SM_NOSLOWLOOP: {
        f32 x = (f32)s->dx;
        if (c > 72) x += fbits(0x3E800000u); else if (c > 24) x -= fbits(0x3E800000u); else x += fbits(0x3E800000u);
        s->dx = (int)x;
        c--; if (c == 0) c = 96; break;
    }
    case SM_BREATHING:
        if (c > 72) s->dy += 1; else if (c > 48) s->dy -= 1;
        c--; if (c == 0) c = 96; break;
    case SM_HUW:
        if (c > 144) s->dy += 1; else if (c > 48) s->dy -= 1; else s->dy += 1;
        c--; if (c == 0) c = 192; break;
    case SM_SHAKELOOP:
        c = 0; break;
    default:
        c = 0; break;
    }
    s->anim_count = c;
}

void standing_update(void) {
    for (int i = 0; i < ST_SLOTS; i++) {
        StandingSlot *s = &slots[i];
        if (!s->has_image) continue;
        int op = s->opacity > 0 ? s->opacity : 255;
        int step = op / 15;
        if (step < 1) step = 1;
        if (s->show) {
            if (s->alpha < op) {
                s->alpha += step;
                if (s->alpha > op) s->alpha = op;
            }
        } else if (s->alpha > 0) {
            s->alpha -= step;
            if (s->alpha < 0) s->alpha = 0;
        }
        if (s->alpha == 0 && !s->show && s->has_image) {
            /* Release the 512x512 RGBA portrait as soon as its fade-out is
               complete; keeping several of these pinned fragmented the PSP
               heap and caused an OOM on the map5 -> map1 return trip. */
            char logical[96];
            snprintf(logical, sizeof(logical), "pictures/%s", s->image);
            tex_invalidate(logical);
            s->has_image = 0;
        }
        /* LL only runs motion while fully shown (not opening/closing). */
        if (s->show && s->alpha >= op && s->anim_count > 0)
            animation_step(s);
    }
}

void standing_message_closed(void) {
    if (hold_mode) return;
    for (int i = 0; i < ST_SLOTS; i++) {
        slots[i].show = 0;
        slots[i].motion = SM_NONE;
        slots[i].anim_count = 0;
    }
}

void standing_draw(void) {
    for (int i = 0; i < ST_SLOTS; i++) {
        StandingSlot *s = &slots[i];
        if (!s->has_image || s->alpha <= 0) continue;
        if (!s->image[0]) continue;
        char logical[96];
        snprintf(logical, sizeof(logical), "pictures/%s", s->image);
        Tex *t = tex_get(logical);
        if (!t) continue;
        ImgEnt *ie = tex_img_ent(logical);
        f32 mw = (ie && ie->mv_w > 0) ? (f32)ie->mv_w : (f32)t->w;
        f32 mh = (ie && ie->mv_h > 0) ? (f32)ie->mv_h : (f32)t->h;
        f32 dw = mw * STAND_SCALE;
        f32 dh = mh * STAND_SCALE;
        f32 sx = (f32)(s->base_x + s->dx) * STAND_SCALE;
        f32 sy = (f32)(s->base_y + s->dy) * STAND_SCALE;
        draw_quad_tex(t, sx, sy, dw, dh, 0, 0, 1, 1, 255, 255, 255, (u8)s->alpha);
    }
}
