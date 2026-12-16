#pragma once
#include "net.hpp"
#include <random>

// All positions are in one 360 x 480 lane. Both pilots face the same immutable field.
struct Pilot {
    float x = 180, y = 396;
    int hp = 3, inv = 0, shield = 0, cool = 0, stars = 0;
    int score(int tick) const { return std::max(0, tick) / 6 + stars * 75 + hp * 50; }
};
struct Rock {
    float x, y, r, v;
    int type, taken = 0;
};
struct Game {
    static constexpr int limit = 60 * 60;
    std::mt19937 rng{randombytes_random()};
    Pilot p[2];
    int tick = -180, ai = 0;
    vector<Rock> field;
    int think() {
        auto &b = p[1];
        float best = -1e9f, target = b.x;
        bool danger = false;
        for (int x = 22; x < 350; x += 16) {
            float value = -std::abs(b.x - x) * 0.20f;
            for (auto &r : field) {
                float t = (b.y - r.y) / r.v;
                if (t < -.08f || t > 1.0f)
                    continue;
                float d = std::abs(x - r.x);
                if (!r.type) {
                    if (d < r.r + 24)
                        value -= (r.r + 24 - d) * 4;
                    if (t < .18f && std::abs(b.x - r.x) < r.r + 12)
                        danger = true;
                } else if (!(r.taken & 2) && d < 40)
                    value += 40 - d;
            }
            if (value > best) {
                best = value;
                target = float(x);
            }
        }
        return (target < b.x - 9 ? 1 : target > b.x + 9 ? 2 : 0) | (danger ? 16 : 0);
    }
    bool step(int a, int b, bool bot = false) {
        if (++tick <= 0)
            return false;
        if (bot) {
            if (tick % 12 == 1)
                ai = think();
            b = ai;
        }
        if (tick % (31 - (tick / 600) * 3) == 1) {
            float r = 14 + rng() % 17;
            field.push_back({float(rng() % 300 + 30), -r, r, 150.f + tick / 24.f + rng() % 80, 0});
        }
        if (tick % 124 == 30)
            field.push_back({float(rng() % 304 + 28), -10, 10, 180, 1});
        for (auto &r : field)
            r.y += r.v / 60;
        for (int i = 0; i < 2; ++i) {
            auto &u = p[i];
            int m = i ? b : a;
            int dx = !!(m & 2) - !!(m & 1), dy = !!(m & 8) - !!(m & 4);
            float speed = (dx && dy) ? 3.1f : 4.4f;
            u.x = std::clamp(u.x + speed * dx, 14.f, 346.f);
            u.y = std::clamp(u.y + speed * dy, 16.f, 462.f);
            if (u.inv)
                --u.inv;
            if (u.shield)
                --u.shield;
            if (u.cool)
                --u.cool;
            if ((m & 16) && !u.cool) {
                u.shield = 60;
                u.cool = 420;
            }
            for (auto &r : field) {
                float x = r.x - u.x, y = r.y - u.y;
                if (x * x + y * y > (r.r + 10) * (r.r + 10))
                    continue;
                if (r.type) {
                    if (!(r.taken & (1 << i))) {
                        r.taken |= 1 << i;
                        ++u.stars;
                    }
                } else if (!u.inv && !u.shield) {
                    --u.hp;
                    u.inv = 90;
                }
            }
        }
        field.erase(std::remove_if(field.begin(), field.end(), [](auto &r) { return r.y > 520; }),
                    field.end());
        return !p[0].hp || !p[1].hp || tick >= limit;
    }
    int winner() const {
        if (bool(p[0].hp) != bool(p[1].hp))
            return p[0].hp ? 0 : 1;
        int diff = p[0].score(tick) - p[1].score(tick);
        return diff > 0 ? 0 : diff < 0 ? 1 : 2;
    }
    string state(int id) const {
        std::ostringstream o;
        o << "STATE " << id << " " << tick;
        for (auto &u : p)
            o << " " << int(u.x) << " " << int(u.y) << " " << u.hp << " " << u.inv << " " << u.shield << " "
              << u.cool << " " << u.stars;
        for (auto &r : field)
            o << " " << int(r.x) << " " << int(r.y) << " " << int(r.r) << " " << (r.type ? 1 + r.taken : 0);
        return o.str();
    }
};
