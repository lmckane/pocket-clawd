#pragma once
#include <stdint.h>
#include <algorithm>
namespace pocket {
enum class Action { Feed, Play, Sleep, Pet };
enum class Mood { Sleeping, Hungry, Tired, Bored, Content, Delighted };
// Explicit fields are persisted separately: no ABI-dependent struct blobs.
struct Pet {
    int food = 75, joy = 70, energy = 80;
    uint32_t minutes = 0, bond = 0, seed = 1;
    bool sleeping = false;
    uint32_t last_feed = UINT32_MAX, last_play = UINT32_MAX, last_pet = UINT32_MAX;
    static int clamp(int n) { return std::max(0, std::min(100, n)); }
    void tick() {
        ++minutes;
        if (minutes % 6 == 0) food = clamp(food - 1);
        if (minutes % 10 == 0) joy = clamp(joy - 1);
        if (sleeping) energy = clamp(energy + 1);
        else if (minutes % 4 == 0) energy = clamp(energy - 1);
        if (energy == 0) sleeping = true;
        if (sleeping && energy == 100) sleeping = false;
    }
    bool act(Action a) {
        if (a == Action::Sleep) { sleeping = !sleeping; return true; }
        if (sleeping) return false;
        if (a == Action::Feed) {
            if (food > 85 || (last_feed != UINT32_MAX && minutes - last_feed < 5)) return false;
            food = clamp(food + 20); joy = clamp(joy + 3); last_feed = minutes;
        } else if (a == Action::Play) {
            if (energy < 15 || food < 10 || (last_play != UINT32_MAX && minutes - last_play < 2)) return false;
            joy = clamp(joy + 18); energy = clamp(energy - 8); food = clamp(food - 3); last_play = minutes;
        } else {
            if (last_pet != UINT32_MAX && minutes - last_pet < 1) return false;
            joy = clamp(joy + 4); last_pet = minutes;
        }
        ++bond; return true;
    }
    Mood mood() const {
        if (sleeping) return Mood::Sleeping;
        if (food < 25) return Mood::Hungry;
        if (energy < 25) return Mood::Tired;
        if (joy < 30) return Mood::Bored;
        return joy >= 80 ? Mood::Delighted : Mood::Content;
    }
    int stage() const {
        if (minutes >= 7 * 1440 && bond >= 50) return 3;
        if (minutes >= 3 * 1440 && bond >= 20) return 2;
        if (minutes >= 1440 && bond >= 5) return 1;
        return 0;
    }
    const char* trait() const {
        const char* traits[] = {"Sock collector", "Tiny astronomer", "Snack philosopher", "Dramatic napper"};
        return traits[seed % 4];
    }
};
}
