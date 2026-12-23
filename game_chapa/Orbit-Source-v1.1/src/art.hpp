#pragma once
#include "net.hpp"
#define SDL_MAIN_HANDLED
#include <SDL.h>
#define STB_TRUETYPE_IMPLEMENTATION
#include "stb_truetype.h"
#include <memory>
#include <tuple>

using Color = unsigned;
constexpr Color ink = 0x120e22, panel = 0x21182f, line = 0x4d3c65, muted = 0xc3b5d6, white = 0xf9f5ff,
                mint = 0x53ead5, pink = 0xff8d96, gold = 0xffce73, violet = 0xb69bff;
constexpr int width = 1200, height = 760;
using Pt = SDL_FPoint;
inline SDL_Color rgb(Color c, int a = 255) { return {Byte(c >> 16), Byte(c >> 8), Byte(c), Byte(a)}; }
inline void popUtf(string &s) {
    if (s.empty())
        return;
    size_t i = s.size() - 1;
    while (i > 0 && (s[i] & 192) == 128)
        --i;
    s.resize(i);
}
inline int decode(const string &s, size_t &i) {
    unsigned char c = s[i++];
    if (c < 128)
        return c;
    int count = c < 224 ? 1 : c < 240 ? 2 : 3;
    int v = c & ((1 << (6 - count)) - 1);
    while (count-- && i < s.size())
        v = (v << 6) | (s[i++] & 63);
    return (v >= 1024 && v <= 1151) || v == 0x2013 || v == 0x2022 || v == 0x00b7 || v == 0x00d7 ? v : '?';
}
struct Draw {
    SDL_Window *win = nullptr;
    SDL_Renderer *g = nullptr;
    SDL_Texture *sky = nullptr;
    SDL_AudioDeviceID sound = 0;
    bool audible = true;
    struct Glyph {
        SDL_Texture *tx;
        int w, h, x, y, advance;
    };
    std::map<std::pair<int, int>, Glyph> glyphs;
    vector<Byte> bytes;
    stbtt_fontinfo font{};
    int mx = 0, my = 0;
    bool click = false;
    float time = 0;
    Draw() {
        SDL_SetMainReady();
        if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_TIMER))
            throw std::runtime_error(SDL_GetError());
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
        SDL_DisplayMode dm{};
        SDL_GetCurrentDisplayMode(0, &dm);
        float scale = std::min({1.f, (dm.w - 60) / 1200.f, (dm.h - 90) / 760.f});
        scale = std::max(.55f, scale);
        win = SDL_CreateWindow("ORBIT   /   Метеоритный дождь", SDL_WINDOWPOS_CENTERED,
                               SDL_WINDOWPOS_CENTERED, int(width * scale), int(height * scale),
                               SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
        if (!win)
            throw std::runtime_error(SDL_GetError());
        g = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
        if (!g)
            g = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
        if (!g)
            throw std::runtime_error(SDL_GetError());
        SDL_RenderSetLogicalSize(g, width, height);
        SDL_SetRenderDrawBlendMode(g, SDL_BLENDMODE_BLEND);
        char *path = SDL_GetBasePath();
        string base = path ? path : "";
        SDL_free(path);
        std::ifstream f(base + "assets/font.ttf", std::ios::binary);
        if (!f)
            f.open("assets/font.ttf", std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(f), {});
        if (bytes.empty() || !stbtt_InitFont(&font, bytes.data(), 0))
            throw std::runtime_error("Missing assets/font.ttf");
        if (!SDL_InitSubSystem(SDL_INIT_AUDIO)) {
            SDL_AudioSpec spec{};
            spec.freq = 44100;
            spec.format = AUDIO_F32SYS;
            spec.channels = 1;
            spec.samples = 1024;
            sound = SDL_OpenAudioDevice(nullptr, 0, &spec, nullptr, 0);
            if (sound)
                SDL_PauseAudioDevice(sound, 0);
        }
        SDL_StartTextInput();
        background();
    }
    ~Draw() {
        for (auto &it : glyphs)
            if (it.second.tx)
                SDL_DestroyTexture(it.second.tx);
        if (sound)
            SDL_CloseAudioDevice(sound);
        SDL_DestroyTexture(sky);
        SDL_DestroyRenderer(g);
        SDL_DestroyWindow(win);
        SDL_Quit();
    }
    void tone(int hz, float duration = .1f) {
        if (!sound || !audible || SDL_GetQueuedAudioSize(sound) > 30000)
            return;
        vector<float> sample(int(duration * 44100));
        for (size_t i = 0; i < sample.size(); ++i) {
            float t = float(i) / sample.size();
            sample[i] = .085f * std::sin(6.283185f * hz * i / 44100.f) * (1 - t) * std::min(t * 25, 1.f);
        }
        SDL_QueueAudio(sound, sample.data(), int(sample.size() * sizeof(float)));
    }
    Glyph &glyph(int cp, int size) {
        auto key = std::make_pair(cp, size);
        auto it = glyphs.find(key);
        if (it != glyphs.end())
            return it->second;
        float scale = stbtt_ScaleForPixelHeight(&font, float(size) * 1.23f);
        int adv, bear;
        stbtt_GetCodepointHMetrics(&font, cp, &adv, &bear);
        Glyph l{};
        l.advance = int(std::round(scale * adv));
        Byte *bitmap = stbtt_GetCodepointBitmap(&font, scale, scale, cp, &l.w, &l.h, &l.x, &l.y);
        if (bitmap) {
            vector<Uint32> pixels(l.w * l.h);
            for (size_t i = 0; i < pixels.size(); i++)
                pixels[i] = (Uint32(bitmap[i]) << 24) | 0xFFFFFF;
            l.tx = SDL_CreateTexture(g, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, l.w, l.h);
            SDL_UpdateTexture(l.tx, nullptr, pixels.data(), l.w * 4);
            SDL_SetTextureBlendMode(l.tx, SDL_BLENDMODE_BLEND);
            stbtt_FreeBitmap(bitmap, nullptr);
        }
        return glyphs.emplace(key, l).first->second;
    }
    int measure(const string &s, int size) {
        int w = 0;
        for (size_t i = 0; i < s.size();)
            w += glyph(decode(s, i), size).advance;
        return w;
    }
    void txt(string s, int x, int y, int size = 16, Color c = white, int align = 0, int limit = 0) {
        if (limit && measure(s, size) > limit) {
            while (!s.empty() && measure(s + "...", size) > limit)
                popUtf(s);
            s += "...";
        }
        if (align)
            x -= measure(s, size) / align;
        for (size_t i = 0; i < s.size();) {
            auto &l = glyph(decode(s, i), size);
            if (l.tx) {
                SDL_Rect d{x + l.x, y + int(.84f * size) + l.y, l.w, l.h};
                SDL_SetTextureColorMod(l.tx, Byte(c >> 16), Byte(c >> 8), Byte(c));
                SDL_RenderCopy(g, l.tx, nullptr, &d);
            }
            x += l.advance;
        }
    }
    void color(Color c, int a = 255) {
        auto t = rgb(c, a);
        SDL_SetRenderDrawColor(g, t.r, t.g, t.b, t.a);
    }
    void box(int x, int y, int w, int h, Color c, int a = 255) {
        SDL_Rect r{x, y, w, h};
        color(c, a);
        SDL_RenderFillRect(g, &r);
    }
    void frame(int x, int y, int w, int h, Color c = line) {
        SDL_Rect r{x, y, w, h};
        color(c);
        SDL_RenderDrawRect(g, &r);
    }
    void stroke(int x, int y, int x2, int y2, Color c, int a = 255) {
        color(c, a);
        SDL_RenderDrawLine(g, x, y, x2, y2);
    }
    void tri(Pt a, Pt b, Pt c, Color k, int alpha = 255) {
        auto clr = rgb(k, alpha);
        SDL_Vertex v[] = {{a, clr, {}}, {b, clr, {}}, {c, clr, {}}};
        SDL_RenderGeometry(g, nullptr, v, 3, nullptr, 0);
    }
    void circle(int x, int y, int r, Color c, int a = 255, bool filled = true) {
        if (filled) {
            color(c, a);
            for (int dy = -r; dy <= r; ++dy) {
                int dx = int(std::sqrt(r * r - dy * dy));
                SDL_RenderDrawLine(g, x - dx, y + dy, x + dx, y + dy);
            }
        } else {
            int ox = x + r, oy = y;
            for (int i = 1; i <= 64; ++i) {
                int xx = x + int(std::round(r * std::cos(i * .09817477))),
                    yy = y + int(std::round(r * std::sin(i * .09817477)));
                stroke(ox, oy, xx, yy, c, a);
                ox = xx;
                oy = yy;
            }
        }
    }
    void background() {
        vector<Uint32> data(width * height);
        for (int y = 0; y < height; y++)
            for (int x = 0; x < width; x++) {
                double d = std::hypot(x - 90., y - 1000.), glow = std::exp(-std::abs(d - 620) / 58),
                       halo = std::exp(-std::abs(d - 620) / 6);
                double cloud = std::exp(-std::hypot(x - 500., y - 250.) / 360);
                double band = std::sin(y * .19 + std::sin(x * .01) * 4 + std::sin((x + y) * .043)) * .5 + .5;
                double depth = d < 620 ? (.18 + .82 * std::pow(d / 620, 19)) * (.76 + band * .24) : 1;
                int r = int(16 + depth * (56 * cloud + 45 * glow + 22 * halo)),
                    g0 = int(8 + depth * (15 * cloud + 46 * glow + 121 * halo)),
                    b = int(27 + depth * (68 * cloud + 94 * glow + 48 * halo));
                data[y * width + x] = 0xff000000 | (r << 16) | (g0 << 8) | b;
            }
        sky = SDL_CreateTexture(g, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, width, height);
        SDL_UpdateTexture(sky, nullptr, data.data(), width * 4);
    }
    void stars(int x, int y, int w, int h, int seed = 0, float speed = 0) {
        for (int i = 1; i <= w * h / 3100; i++) {
            int xx = x + int(i * 179313u + seed * 3u + i * i * 357u) % w,
                yy = y + int(i * 30135u + i * i * 135u + int(time * speed) * (1 + i % 3)) % h;
            int v = (i % 9 == 0 ? 2 : 1);
            box(xx, yy, v, v + (speed > 0 ? i % 3 : 0), white,
                60 + int(48 * std::sin(time * 2 + i)) + i % 120);
        }
    }
    void start() {
        time = SDL_GetTicks() / 1000.f;
        color(ink);
        SDL_RenderClear(g);
        SDL_RenderCopy(g, sky, nullptr, nullptr);
        stars(0, 0, width, height);
    }
    void ship(float x, float y, float s, Color c) {
        auto f = [&](float a, float b) { return Pt{x + a * s, y + b * s}; };
        const float pulse = 0.5f + 0.5f * std::sin(time * 12);
        // Keep the hull silhouette sharp: all bloom is painted behind it.
        circle(int(x), int(y + 3 * s), int(20 * s), c, 12);
        circle(int(x), int(y + 3 * s), int(16 * s), c, 20);
        for (int d : {-1, 1})
            tri(f(d * 8 - 3, 8), f(d * 8 + 3, 8), f(d * 8, 17 + 3 * pulse), c, 120);
        tri(f(-7, 8), f(7, 8), f(0, 27 + 4 * pulse), c, 65);
        tri(f(-5, 8), f(5, 8), f(0, 23 + 4 * pulse), c, 175);
        tri(f(-3, 8), f(3, 8), f(0, 19), white);
        for (int d : {-1, 1}) {
            tri(f(0, -16), f(d * 15, 12), f(0, 7), c);
            tri(f(d * 4, 2), f(d * 15, 12), f(d * 12, 0), d > 0 ? white : c);
            tri(f(0, -16), f(d * 6, 10), f(0, 7), d > 0 ? 0xc2deff : white);
        }
        tri(f(0, -8), f(-3, 3), f(3, 3), ink);
        tri(f(0, -6), f(0, 2), f(2, 2), c);
    }
    void meteor(float x, float y, float r, float spin, bool streak = false) {
        float a = spin + time * .9f;
        float dx = streak ? 3 * r : 0, dy = streak ? -4 * r : -1.85f * r;
        tri({x - r * .8f, y - r * .4f}, {x + r * .75f, y + r * .25f}, {x + dx, y + dy}, 0xff683c, 100);
        circle(int(x), int(y), int(1.13 * r), pink, 25);
        Pt v[9];
        for (int i = 0; i < 9; i++) {
            float q = a + 6.2832f * i / 9;
            float size = r * (i % 3 == 0 ? .79f : 1.f);
            v[i] = {x + std::cos(q) * size, y + std::sin(q) * size};
        }
        for (int i = 0; i < 9; i++) {
            auto u = v[i], z = v[(i + 1) % 9];
            tri({x - r * .28f, y + r * .14f}, u, z, i % 3 == 0 ? 0xae5147 : i % 3 == 1 ? 0x713947 : 0x87404b);
            stroke(int(u.x), int(u.y), int(z.x), int(z.y), u.y < y ? gold : pink);
        }
        circle(int(x - r * .2), int(y + r * .13), int(r * .28), 0x4c2841);
        circle(int(x + r * .31), int(y - r * .26), int(r * .14), 0x5e3040);
    }
    bool hot(int x, int y, int w, int h) { return mx >= x && mx < x + w && my >= y && my < y + h; }
    bool button(string label, int x, int y, int w, int h, Color c = 0, int size = 16) {
        bool over = hot(x, y, w, h);
        box(x + 2, y + 3, w, h, ink, 180);
        box(x, y, w, h, c ? c : panel);
        if (over)
            box(x, y, w, h, c ? white : violet, c ? 55 : 60);
        frame(x, y, w, h, over ? (c ? white : mint) : (c ? c : line));
        if (over) {
            stroke(x + 1, y + h - 3, x + w - 2, y + h - 3, c ? ink : mint, 160);
            stroke(x + 3, y + 3, x + 3, y + h - 4, c ? ink : mint, 110);
        }
        txt(label, x + w / 2, y + (h - size) / 2 - 1, size, c ? ink : white, 2, w - 10);
        if (over && click) {
            click = false;
            tone(660, .05f);
            return true;
        }
        return false;
    }
};
