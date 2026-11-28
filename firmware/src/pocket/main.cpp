#ifdef CLAWD_POCKET
#include <Arduino.h>
#include <Preferences.h>
#include <lvgl.h>
#include <esp_heap_caps.h>
#include <driver/gpio.h>
#include <stdio.h>
#include <algorithm>
#include <esp_system.h>
#include "pet.h"
#include "hal/board_caps.h"
#include "hal/display_hal.h"
#include "hal/touch_hal.h"
#include "hal/input_hal.h"
#include "hal/power_hal.h"
#include "hal/imu_hal.h"
#include "clawd_anim.h"
#include "icons.h"
extern "C" void board_init(void);
LV_FONT_DECLARE(font_styrene_48);
LV_FONT_DECLARE(font_styrene_20);
LV_FONT_DECLARE(font_styrene_16);
// The display HAL queries this during rotation; pet brightness is independent.
static pocket::Pet pet;
uint8_t brightness_get() { return pet.sleeping ? 45 : 160; }
static Preferences prefs;
static constexpr uint32_t PAPER = 0xf9f2e9;
static constexpr uint32_t INK = 0x332923;
static constexpr uint32_t MUTED = 0x69594f;
static constexpr uint32_t TERRACOTTA = 0xae5037;
static lv_obj_t *subtitle, *mood_label, *bond_label, *speech, *sprite, *floor_shadow, *sleep_text;
static lv_obj_t* meter_labels[3];
static lv_obj_t* meters[3];
static lv_obj_t *stage, *mood_chip, *sprite_touch;
static lv_obj_t* battery_icon;
static lv_image_dsc_t battery_images[6];
static bool sprite_layout_dirty;
static int stage_width, stage_height;
static int chase_offset;
static int gravity_offset;
static constexpr int CARE_BUTTONS = 3;
static const ClawdAnim* anim;
static const ClawdAnim* ambient_anim;
static ClawdPetKind ambient_kind = PET_IDLE;
static int ambient_index = -1;
static uint32_t next_ambient;
static uint8_t host_activity;
static uint32_t host_activity_at;
static uint16_t frame;
static uint32_t next_frame, minute_clock, save_clock, quirk_clock, response_until;
static bool dirty = false;
static uint32_t action_until;
static const char* action_scene = nullptr;
static bool playing=false;
static unsigned catches=0;
static uint32_t game_until;
alignas(uint16_t) static uint8_t pixels[CLAWD_ART_W * CLAWD_ART_H * 3];
static lv_image_dsc_t image;
static const char* stages[] = {"Hatchling", "Little Clawd", "Growing Clawd", "Pocket pal"};
static const char* mood_names[] = {"Asleep", "Hungry", "Tired", "Bored", "Content", "Happy"};
static const char* scenes[] = {"pet asleep", "pet coffee", "pet breathe", "pet waiting", "pet look around", "jumping happy"};
static const char* thoughts[] = {"Zzz... guarding my dreams.", "A snack would be magnificent.", "My legs have become noodles.", "Could we do something silly?", "I like having you around.", "Today feels like a tiny adventure!"};
static const char* work_scenes[][4] = {
    {"pet thinking", "desktop thinking", "desktop reading", "desktop plan progress"},
    {"pet typing", "desktop writing", "mascot writing", "desktop using tool"},
    {"desktop running commands", "desktop testing", "desktop searching code", "desktop committing"}
};
static uint32_t clock_ms() { return millis(); }
static void init_battery_image(lv_image_dsc_t& image, const uint8_t* data) {
    image.header.magic = LV_IMAGE_HEADER_MAGIC;
    image.header.cf = LV_COLOR_FORMAT_RGB565A8;
    image.header.w = ICON_BATTERY_SMALL_W;
    image.header.h = ICON_BATTERY_SMALL_H;
    image.header.stride = ICON_BATTERY_SMALL_W * 2;
    image.data_size = ICON_BATTERY_SMALL_W * ICON_BATTERY_SMALL_H * 3;
    image.data = data;
}
static void refresh_battery() {
    if (!battery_icon) return;
    const int percent = power_hal_battery_pct();
    const bool charging = power_hal_is_charging();
    const bool usb_power = power_hal_is_vbus_in();
    const int index = percent < 0 && usb_power ? 5 : charging ? 4
        : percent < 0 || percent <= 10 ? 0 : percent <= 35 ? 1
        : percent <= 75 ? 2 : 3;
    static int previous = -1;
    if (index != previous) {
        previous = index;
        lv_image_set_src(battery_icon, &battery_images[index]);
    }
}
static void save() {
    bool ok = prefs.putUInt("v", 1) == 4;
    ok &= prefs.putUInt("food", pet.food) == 4;
    ok &= prefs.putUInt("joy", pet.joy) == 4;
    ok &= prefs.putUInt("energy", pet.energy) == 4;
    ok &= prefs.putUInt("minutes", pet.minutes) == 4;
    ok &= prefs.putUInt("bond", pet.bond) == 4;
    ok &= prefs.putUInt("seed", pet.seed) == 4;
    ok &= prefs.putBool("sleep", pet.sleeping) == 1;
    ok &= prefs.putUInt("feed_at", pet.last_feed) == 4;
    ok &= prefs.putUInt("play_at", pet.last_play) == 4;
    ok &= prefs.putUInt("pet_at", pet.last_pet) == 4;
    if (!ok) Serial.println("pet: save failed");
    dirty = !ok;
}
static void say(const char* text) {
    lv_label_set_text(speech, text); response_until = millis() + 7000;
}
static void place_sprite() {
    if (!anim) return;

    // The catalog's poses share a 55x37 coordinate system. Keep the center
    // of Clawd's body and the feet line anchored when props change the crop.
    const int body_center = 27 * anim->grid_scale;
    const int feet = stage_height - 12;
    const int anchor = stage_width / 2 + chase_offset + gravity_offset;
    const int left_cells = std::max(1, body_center - anim->ox);
    const int right_cells = std::max(1, anim->ox + anim->w - body_center);
    const int upper_cells = std::max(1, 37 * anim->grid_scale - anim->oy);
    const int preferred = (playing ? 8 : 12 + pet.stage()) / anim->grid_scale;
    const int scale = std::max(1, std::min({preferred, (anchor - 4) / left_cells,
        (stage_width - anchor - 4) / right_cells, (feet - 4) / upper_cells}));

    const int x = anchor + (anim->ox - body_center) * scale;
    const int y = feet - (37 * anim->grid_scale - anim->oy) * scale;
    lv_image_set_scale(sprite, scale * LV_SCALE_NONE);
    lv_obj_set_pos(sprite, x, y);
    // LVGL limits image hit tests to unscaled widget bounds. Match the tap
    // target to the visible crop so all of Clawd responds to touch.
    lv_obj_set_pos(sprite_touch, x, y);
    lv_obj_set_size(sprite_touch, anim->w * scale, anim->h * scale);
    lv_obj_set_width(floor_shadow, 17 * scale);
    lv_obj_set_pos(floor_shadow, anchor - 17 * scale / 2, feet - 5);
}

static void refresh() {
    char text[48];
    snprintf(text, sizeof(text), "%s  /  Day %lu", stages[pet.stage()],
             (unsigned long)(pet.minutes / 1440 + 1));
    lv_label_set_text(subtitle, text);
    snprintf(text, sizeof(text), "Bond %lu", (unsigned long)pet.bond);
    lv_label_set_text(bond_label, text);

    const auto mood = pet.mood();
    lv_label_set_text(mood_label, playing ? "Playing" : mood_names[static_cast<int>(mood)]);
    lv_obj_set_style_bg_color(mood_chip, lv_color_hex(
        pet.sleeping ? 0xe9e2ef : playing ? 0xf7e0d4 : 0xe4ebdd), 0);
    const int values[] = {pet.food, pet.joy, pet.energy};
    const char* names[] = {"Food", "Joy", "Energy"};
    const uint32_t colors[] = {0xbb6349, 0x617a50, 0x7f6990};
    for (int i = 0; i < 3; ++i) {
        snprintf(text, sizeof(text), "%s  %d", names[i], values[i]);
        lv_label_set_text(meter_labels[i], text);
        lv_bar_set_value(meters[i], values[i], LV_ANIM_OFF);
        lv_obj_set_style_bg_color(meters[i], lv_color_hex(values[i] < 25 ? TERRACOTTA : colors[i]),
                                  LV_PART_INDICATOR);
    }
    lv_label_set_text(sleep_text, pet.sleeping ? "Wake" : "Nap");
    const bool acting = action_scene && (int32_t)(millis()-action_until) < 0 && !pet.sleeping;
    const bool host_active = host_activity && (uint32_t)(millis() - host_activity_at) < 15000;
    const bool use_ambient = ambient_anim && ambient_kind == (pet.sleeping ? PET_SLEEP : host_active ? PET_WORK : PET_IDLE) &&
        (mood == pocket::Mood::Content || mood == pocket::Mood::Delighted || pet.sleeping);
    const ClawdAnim* selected = playing ? clawd_anim("walking") : acting ? clawd_anim(action_scene)
        : use_ambient ? ambient_anim : clawd_anim(scenes[static_cast<int>(mood)]);
    if (!selected) selected = clawd_anim("pet waiting");
    if (selected != anim) {
        anim = selected;
        frame = 0;
        next_frame = millis();
        sprite_layout_dirty = true;
    } else {
        place_sprite();
    }
}
static void action(pocket::Action a) {
    playing = false; chase_offset = 0;
    bool accepted = pet.act(a);
    if (accepted) {
        if (a == pocket::Action::Sleep) next_ambient = 0;
        const char* lines[] = {"Crunch. A five-star crumb!", "Again! I almost invented a sport.", "", "A little kindness. I am keeping it."};
        say(a == pocket::Action::Sleep ? (pet.sleeping ? "Tucking my thoughts in. Zzz..." : "I dreamed I was enormous.") : lines[(int)a]);
        action_scene = a == pocket::Action::Play ? "jumping happy" : a == pocket::Action::Feed ? "pet coffee" : "pet greeting";
        action_until = millis() + 7000;
        dirty = true;
    } else say(pet.sleeping ? "Zzz... let me finish this dream." : "Let's take a little break first.");
    refresh();
}
static void interact(pocket::Action a) {
    if (playing && a == pocket::Action::Pet) {
        if (++catches >= 3) { action(pocket::Action::Play); return; }
        chase_offset = catches % 2 ? stage_width / 5 : -stage_width / 5;
        place_sprite();
        say(catches == 1 ? "One! Catch me again!" : "Two! One more tiny chase!");
        return;
    }
    if (a == pocket::Action::Play) {
        auto check=pet;
        if (!check.act(a)) { say("I need rest, food, or a short break first."); return; }
        if (playing) return;
        playing = true;
        catches = 0;
        game_until = millis() + 15000;
        chase_offset = -stage_width / 5;
        refresh();
        say("Catch me! Tap Clawd three times in 15 seconds.");
        return;
    }
    action(a);
}
static void clicked(lv_event_t* e) { interact((pocket::Action)(uintptr_t)lv_event_get_user_data(e)); }
static lv_obj_t* label(lv_obj_t* parent, const lv_font_t* font, uint32_t color) {
    lv_obj_t* obj = lv_label_create(parent);
    lv_obj_set_style_text_font(obj, font, 0);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    return obj;
}

static lv_obj_t* surface(lv_obj_t* parent, uint32_t color, int radius) {
    lv_obj_t* obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
    return obj;
}

static void make_ui(int width, int height) {
    auto* screen = lv_screen_active();
    lv_obj_set_style_bg_color(screen, lv_color_hex(PAPER), 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    constexpr int margin = 24;

    auto* title = label(screen, &font_styrene_48, INK);
    lv_label_set_text(title, "Clawd");
    lv_obj_set_pos(title, margin, height - 73);
    subtitle = label(screen, &font_styrene_16, MUTED);
    lv_obj_set_pos(subtitle, margin + 2, height - 21);

    mood_chip = surface(screen, 0xe4ebdd, LV_RADIUS_CIRCLE);
    lv_obj_set_size(mood_chip, 126, 34);
    lv_obj_align(mood_chip, LV_ALIGN_TOP_RIGHT, -margin, height - 66);
    mood_label = label(mood_chip, &font_styrene_16, INK);
    lv_obj_center(mood_label);
    if (board_caps().has_battery) {
        const uint8_t* data[] = {icon_battery_small_data, icon_battery_low_small_data,
            icon_battery_medium_small_data, icon_battery_full_small_data,
            icon_battery_charging_small_data, icon_plug_zap_small_data};
        for (int i = 0; i < 6; ++i) init_battery_image(battery_images[i], data[i]);
        battery_icon = lv_image_create(screen);
        lv_obj_set_pos(battery_icon, width - margin - 126 - 8 - ICON_BATTERY_SMALL_W, height - 61);
        lv_obj_set_style_image_recolor(battery_icon, lv_color_hex(INK), 0);
        lv_obj_set_style_image_recolor_opa(battery_icon, LV_OPA_COVER, 0);
        refresh_battery();
    }
    bond_label = label(screen, &font_styrene_16, MUTED);
    lv_obj_set_width(bond_label, 126);
    lv_obj_set_style_text_align(bond_label, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(bond_label, LV_ALIGN_TOP_RIGHT, -margin, height - 23);

    stage_width = width - 2 * margin;
    constexpr int stage_top = 102;
    stage_height = height - stage_top - 120;
    stage = surface(screen, PAPER, 0);
    lv_obj_set_size(stage, stage_width, stage_height);
    lv_obj_set_pos(stage, margin, stage_top);
    floor_shadow = surface(stage, 0xe9dfd2, LV_RADIUS_CIRCLE);
    lv_obj_set_height(floor_shadow, 10);
    sprite = lv_image_create(stage);
    lv_image_set_pivot(sprite, 0, 0);
    lv_image_set_antialias(sprite, false);
    sprite_touch = surface(stage, PAPER, 0);
    lv_obj_set_style_bg_opa(sprite_touch, LV_OPA_TRANSP, 0);
    lv_obj_add_flag(sprite_touch, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(sprite_touch, clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)pocket::Action::Pet);

    speech = label(screen, &font_styrene_16, INK);
    lv_obj_set_width(speech, stage_width);
    lv_obj_set_height(speech, 42);
    lv_label_set_long_mode(speech, LV_LABEL_LONG_WRAP);
    lv_obj_set_style_text_align(speech, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_set_pos(speech, margin, height - 117);

    constexpr int gap = 10;
    const int column_width = (stage_width - 2 * gap) / CARE_BUTTONS;
    const char* names[] = {"Feed", "Play", "Nap"};
    const uint32_t fills[] = {0xf2ddcf, 0xe4ebdd, 0xe9e2ef};
    const uint32_t pressed[] = {0xe9c4b0, 0xd0ddc5, 0xdad0e6};
    for (int i = 0; i < CARE_BUTTONS; ++i) {
        const int x = margin + i * (column_width + gap);
        meter_labels[i] = label(screen, &font_styrene_16, MUTED);
        lv_obj_set_width(meter_labels[i], column_width);
        lv_obj_set_style_text_align(meter_labels[i], LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_pos(meter_labels[i], x, 58);
        meters[i] = lv_bar_create(screen);
        lv_obj_remove_style_all(meters[i]);
        lv_obj_set_size(meters[i], column_width - 28, 4);
        lv_obj_set_pos(meters[i], x + 14, 83);
        lv_obj_set_style_bg_color(meters[i], lv_color_hex(0xebe0d5), 0);
        lv_obj_set_style_bg_opa(meters[i], LV_OPA_COVER, 0);
        lv_obj_set_style_bg_opa(meters[i], LV_OPA_COVER, LV_PART_INDICATOR);
        lv_obj_set_style_radius(meters[i], LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_radius(meters[i], LV_RADIUS_CIRCLE, LV_PART_INDICATOR);

        auto* button = lv_button_create(screen);
        lv_obj_remove_style_all(button);
        lv_obj_set_size(button, column_width, 44);
        lv_obj_set_pos(button, x, 8);
        lv_obj_set_style_radius(button, 15, 0);
        lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(fills[i]), 0);
        lv_obj_set_style_bg_color(button, lv_color_hex(pressed[i]), LV_STATE_PRESSED);
        auto* caption = label(button, &font_styrene_20, INK);
        lv_label_set_text(caption, names[i]);
        lv_obj_center(caption);
        if (i == 2) sleep_text = caption;
        lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, (void*)(uintptr_t)i);
    }
}
static void flush(lv_display_t* d, const lv_area_t* a, uint8_t* p) {
    display_hal_draw_bitmap(a->x1, a->y1, a->x2-a->x1+1, a->y2-a->y1+1, (uint16_t*)p);
    lv_display_flush_ready(d);
}
static void round_area(lv_event_t* e) {
    auto* a = (lv_area_t*)lv_event_get_param(e);
    display_hal_round_area(&a->x1, &a->y1, &a->x2, &a->y2);
}
static void touch(lv_indev_t*, lv_indev_data_t* d) {
    uint16_t x = 0, y = 0; bool pressed;
    touch_hal_read(&x, &y, &pressed); d->point.x=x; d->point.y=y;
    d->state = pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}
static void draw_pet() {
    if (!anim || (int32_t)(millis()-next_frame) < 0) return;
    const unsigned cells = anim->w * anim->h;
    const auto* src = clawd_frame(anim, frame);
    for (unsigned i = 0; i < cells; ++i) {
        const uint8_t index = src[i];
        const uint16_t color = anim->palette[index];
        pixels[i * 2] = color & 255;
        pixels[i * 2 + 1] = color >> 8;
        pixels[cells * 2 + i] = index ? 255 : 0;
    }

    // The descriptor points at a small native-resolution pixel buffer.
    if (sprite_layout_dirty) {
        image.header.magic = LV_IMAGE_HEADER_MAGIC;
        image.header.cf = LV_COLOR_FORMAT_RGB565A8;
        image.header.w = anim->w;
        image.header.h = anim->h;
        image.header.stride = anim->w * 2;
        image.data_size = cells * 3;
        image.data = pixels;
        lv_image_set_src(sprite, &image);
        sprite_layout_dirty = false;
        place_sprite();
    }
    lv_obj_invalidate(sprite);
    next_frame = millis() + clawd_hold(anim, frame, 100);
    if (++frame >= anim->frame_count) frame=anim->loop_start;
}
void setup() {
    gpio_install_isr_service(ARDUINO_ISR_FLAG);
    Serial.begin(115200); delay(300); board_init();
    display_hal_init(); display_hal_begin(); power_hal_init(); imu_hal_init();
    touch_hal_init(); input_hal_init();
    bool storage = prefs.begin("clawd-pocket", false);
    if (!storage) Serial.println("pet: NVS unavailable");
    if (prefs.getUInt("v", 0) == 1) {
        pet.food=pet.clamp(prefs.getUInt("food",75)); pet.joy=pet.clamp(prefs.getUInt("joy",70));
        pet.energy=pet.clamp(prefs.getUInt("energy",80)); pet.minutes=prefs.getUInt("minutes",0);
        pet.bond=prefs.getUInt("bond",0); pet.seed=prefs.getUInt("seed",1);
        pet.sleeping=prefs.getBool("sleep",false);
        pet.last_feed=prefs.getUInt("feed_at",UINT32_MAX); pet.last_play=prefs.getUInt("play_at",UINT32_MAX);
        pet.last_pet=prefs.getUInt("pet_at",UINT32_MAX);
    } else { pet.seed=esp_random(); save(); }
    lv_init(); lv_tick_set_cb(clock_ms);
    int w=board_caps().width, h=board_caps().height;
    auto* d=lv_display_create(w,h); lv_display_set_color_format(d,LV_COLOR_FORMAT_RGB565);
    void* buffer=heap_caps_malloc(w*20*2, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (!buffer) { Serial.println("pet: display allocation failed"); while(true) delay(1000); }
    lv_display_set_buffers(d,buffer,nullptr,w*20*2,LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(d,flush); lv_display_add_event_cb(d,round_area,LV_EVENT_INVALIDATE_AREA,nullptr);
    auto* input=lv_indev_create(); lv_indev_set_type(input,LV_INDEV_TYPE_POINTER); lv_indev_set_read_cb(input,touch);
    make_ui(w, h);
    refresh();
    say(pet.sleeping ? thoughts[0] : "Hello. Tap me to say hi.");
    minute_clock=save_clock=quirk_clock=millis();
    next_ambient = 0;
    Serial.println("Clawd Pocket ready; BOOT=Feed, PWR=Play, KEY=Nap; touch Clawd to pet.");
}
void loop() {
    const uint32_t now=millis();
    // Bounded, read-only diagnostics for post-flash verification.
    static char command[32]; static unsigned used=0; static bool overflow=false;
    while(Serial.available()) {
        const char c=(char)Serial.read();
        if(c=='\r' || c=='\n') {
            command[used]=0;
            if(!overflow && strcmp(command,"info")==0) {
                Serial.printf("{\"firmware\":\"clawd-pocket\",\"board\":\"%s\",\"food\":%d,\"joy\":%d,\"energy\":%d,\"minutes\":%lu,\"bond\":%lu,\"sleeping\":%s,\"host_activity\":%u}\n",
                    board_caps().name,pet.food,pet.joy,pet.energy,(unsigned long)pet.minutes,
                    (unsigned long)pet.bond,pet.sleeping ? "true" : "false",
                    (uint32_t)(now-host_activity_at)<15000 ? host_activity : 0);
            } else if(!overflow && strncmp(command,"activity ",9)==0 &&
                      command[9]>='0' && command[9]<='3' && command[10]==0) {
                const uint8_t level=command[9]-'0';
                const bool changed=level!=host_activity ||
                    (uint32_t)(now-host_activity_at)>=15000;
                host_activity=level; host_activity_at=now;
                if(changed) { next_ambient=0; refresh(); }
            }
            used=0; overflow=false;
        } else if(used<sizeof(command)-1) command[used++]=c;
        else overflow=true;
    }
    power_hal_tick(); refresh_battery(); imu_hal_tick(); display_hal_tick();
    const auto mood = pet.mood();
    if (!playing && (pet.sleeping || mood == pocket::Mood::Content || mood == pocket::Mood::Delighted)
        && (int32_t)(now - next_ambient) >= 0) {
        const ClawdPetKind wanted = pet.sleeping ? PET_SLEEP :
            host_activity && (uint32_t)(now-host_activity_at)<15000 ? PET_WORK : PET_IDLE;
        if (wanted == PET_WORK) {
            ambient_index = (ambient_index + 1 + esp_random() % 3) % 4;
            ambient_anim = clawd_anim(work_scenes[host_activity-1][ambient_index]);
            ambient_kind = PET_WORK;
        } else {
            const int count = clawd_pet_anim_count();
            int matches=0;
            for (int i=0;i<count;++i) if(clawd_pet_anim_kind(i)==wanted) ++matches;
            int pick=matches ? esp_random()%matches : 0;
            for (int i = 0; i < count; ++i) {
                if (clawd_pet_anim_kind(i) == wanted && pick-- == 0) {
                    ambient_index=i;
                    ambient_anim = clawd_pet_anim_at(i);
                    ambient_kind = wanted;
                    break;
                }
            }
        }
        next_ambient = now + 12000;
        refresh();
    }
    while(now-minute_clock>=60000) {
        minute_clock+=60000; int previous_stage=pet.stage(); pet.tick(); dirty=true; refresh();
        if(pet.stage()!=previous_stage) say("I grew a little. Thanks for growing with me.");
    }
    if(now-save_clock>=60000) { save_clock=now; if(dirty) save(); }
    if(action_scene && (int32_t)(now-action_until)>=0) { action_scene=nullptr; refresh(); }
    static bool was=false, held=false; static uint32_t down=0;
    bool pressed=input_hal_is_held(INPUT_BTN_PRIMARY);
    if(pressed && !was) { down=now; held=false; }
    if(pressed && !held && now-down>=700) { held=true; say("Voice needs a microphone + speech bridge.\nNo audio is being recorded."); }
    if(!pressed && was && !held && now-down>=30) interact(pocket::Action::Feed);
    if(power_hal_pwr_pressed()) interact(pocket::Action::Play);
    static bool key_was=false; static uint32_t key_down=0;
    const bool key=input_hal_is_held(INPUT_BTN_SECONDARY);
    if(key && !key_was) key_down=now;
    if(!key && key_was && now-key_down>=30) interact(pocket::Action::Sleep);
    key_was=key;
    const uint8_t tilt=imu_hal_rotation_quadrant();
    const int target_gravity=tilt == 0 ? -stage_width / 8 : tilt == 2 ? stage_width / 8 : 0;
    if (target_gravity != gravity_offset && !playing) {
        gravity_offset=target_gravity;
        place_sprite();
    }
    static uint32_t last_shake=0;
    if(imu_hal_take_shake() && now-last_shake>2500 && !pet.sleeping && !playing) {
        last_shake=now;
        action_scene="pet greeting"; action_until=now+1800;
        say("Whoa! The whole world wobbled!"); refresh();
    }
    if(playing && (int32_t)(now-game_until)>=0) {
        playing = false; chase_offset = 0; refresh(); say("I got away! Try another chase?\nPress Play when you are ready.");
    }
    was=pressed;
    if(now-quirk_clock>=30000 && (int32_t)(now-response_until)>=0) {
        quirk_clock=now;
        static unsigned quirk=0;
        const char* quirks[4][3]={
            {"I found a sock. It lives here now.", "My sock collection needs a museum.", "Do you have any pocket-sized socks?"},
            {"Do you think stars get lonely?", "I counted three imaginary moons.", "My next adventure is orbiting a crumb."},
            {"A crumb is just a very small feast.", "Is a pocket a sandwich for a Clawd?", "I am thinking important snack thoughts."},
            {"I have scheduled an unscheduled nap.", "That yawn was a full-body performance.", "Five more minutes is a philosophy."}
        };
        const auto mood=pet.mood();
        lv_label_set_text(speech,(mood==pocket::Mood::Content || mood==pocket::Mood::Delighted)
            ? quirks[pet.seed%4][quirk++%3] : thoughts[(int)mood]);
    }
    static int brightness=-1;
    int wanted=pet.sleeping ? 45 : 160;
    if(wanted!=brightness) { brightness=wanted; display_hal_set_brightness(wanted); }
    draw_pet(); lv_timer_handler(); delay(5);
}
#endif
