// The only translation unit that includes the generated animation data.
#include "clawd_anim.h"
#include "splash_animations.h"
#include "pet_animations.h"
#define TOTAL_ANIMS (SPLASH_ANIM_COUNT + PET_ANIM_COUNT)
#include <string.h>

static ClawdAnim table[TOTAL_ANIMS > 0 ? TOTAL_ANIMS : 1];
static bool built = false;

static const splash_anim_def_t* source_at(int i) {
    if (i < 0 || i >= TOTAL_ANIMS) return NULL;
    if (i < SPLASH_ANIM_COUNT) return &splash_anims[i];
    return &pet_anims[i - SPLASH_ANIM_COUNT];
}

static void build(void) {
    if (built) return;
    for (int i = 0; i < TOTAL_ANIMS; i++) {
        const splash_anim_def_t& s = *source_at(i);
        ClawdAnim& a = table[i];
        a.name = s.name;
        a.w = s.w;  a.h = s.h;
        a.ox = s.ox; a.oy = s.oy;
        a.grid_scale = i < SPLASH_ANIM_COUNT ? 1 : 2;
        a.frame_count = s.frame_count;
        a.loop_start = s.loop_start;
        a.loop_end = s.loop_end;
        a.palette = s.palette;
        a.frames = s.frames;
        a.holds = s.holds;
    }
    built = true;
}

void clawd_anim_recolor(void) {}

int clawd_anim_count(void) { return TOTAL_ANIMS; }
int clawd_pet_anim_count(void) { return PET_ANIM_COUNT; }
const ClawdAnim* clawd_pet_anim_at(int index) {
    return index >= 0 && index < PET_ANIM_COUNT
        ? clawd_anim_at(SPLASH_ANIM_COUNT + index) : NULL;
}
ClawdPetKind clawd_pet_anim_kind(int index) {
    return index >= 0 && index < PET_ANIM_COUNT
        ? static_cast<ClawdPetKind>(pet_anim_kind[index]) : PET_IDLE;
}

const ClawdAnim* clawd_anim_at(int index) {
    if (index < 0 || index >= TOTAL_ANIMS) return NULL;
    build();
    return &table[index];
}

int clawd_anim_index(const char* name) {
    if (!name) return -1;
    for (int i = 0; i < TOTAL_ANIMS; i++)
        if (strcmp(source_at(i)->name, name) == 0) return i;
    return -1;
}

const ClawdAnim* clawd_anim(const char* name) {
    return clawd_anim_at(clawd_anim_index(name));
}
