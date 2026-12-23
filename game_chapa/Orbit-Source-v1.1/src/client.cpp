#include "art.hpp"
#include "session.hpp"

class App : public Draw {
    std::unique_ptr<Session> link;
    string fields[4] = {"127.0.0.1", "", "", ""};
    int focus = 1, tab = 0, page = 0, port = 42042;
    bool registering = true, fullscreen = false;
    int64_t noticeUntil = 0, surrenderUntil = 0;
    string notice;
    int prevRoom = 0, oldTick = 0, oldHp = 3, oldStars = 0;
    void warn(string s) {
        notice = s;
        noticeUntil = nowMs() + 3800;
        tone(160);
    }
    void login() {
        if (link)
            return;
        if (fields[1].find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
            string::npos) {
            warn("Для ника используйте латиницу, цифры и _");
            return;
        }
        if (fields[1].size() < 3 || fields[2].size() < 6) {
            warn("Ник от 3 символов, пароль от 6");
            return;
        }
        link = std::make_unique<Session>();
        try {
            link->join(fields[0], port,
                       string(registering ? "REG " : "LOGIN ") + fields[1] + " " + fields[2]);
        } catch (...) {
            link.reset();
            warn("Проверьте IPv4 и запустите сервер");
        }
    }
    void chatSend() {
        if (!fields[3].empty()) {
            link->sendText("SAY " + fields[3]);
            fields[3].clear();
        }
        focus = -1;
    }
    void input(int i, int x, int y, int w, int h, string hint) {
        bool active = focus == i;
        if (hot(x, y, w, h) && click) {
            focus = i;
            click = false;
            active = true;
        }
        box(x, y, w, h, ink);
        frame(x, y, w, h, active ? mint : line);
        string s = i == 2 ? string(fields[i].size(), '*') : fields[i];
        if (active && int(time * 2) % 2)
            s += "|";
        if (s.empty())
            txt(hint, x + 14, y + (h - 16) / 2, 16, muted, 0, w - 20);
        else {
            while (measure(s, 17) > w - 28) {
                size_t k = 0;
                decode(s, k);
                s.erase(0, k);
            }
            txt(s, x + 14, y + (h - 17) / 2, 17, white);
        }
    }
    void logo() {
        ship(57, 42, 1.05f, mint);
        txt("ORBIT", 86, 27, 28);
        txt("/   МЕТЕОРИТНЫЙ ДОЖДЬ", 202, 35, 13, muted);
        if (button(audible ? "Звук: вкл" : "Звук: выкл", 920, 24, 128, 36, 0, 14))
            audible = !audible;
        if (button(fullscreen ? "Окно" : "На экран", 1060, 24, 104, 36, 0, 14))
            toggle();
    }
    void toggle() {
        const bool requested = !fullscreen;
        if (SDL_SetWindowFullscreen(win, requested ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0) != 0) {
            warn("Не удалось переключить режим окна");
            return;
        }
        fullscreen = requested;
    }
    void landing() {
        meteor(565, 155 + std::sin(time) * 9, 28, 2, true);
        meteor(162, 122, 12, 1, true);
        meteor(630, 484, 52, 4, true);
        meteor(240, 653 + std::cos(time) * 9, 33, 3, true);
        meteor(354, 622, 13, 10, true);
        ship(456, 478 + std::sin(time * 2) * 8, 3, mint);
        ship(314, 471 + std::cos(time * 2) * 8, 2.1, pink);
        txt("01    /    КОСМИЧЕСКАЯ ДУЭЛЬ", 62, 189, 16, mint);
        txt("МЕТЕОРИТНЫЙ", 57, 227, 63, white);
        txt("ДОЖДЬ", 57, 298, 63, mint);
        txt("Обойди соперника. Продержись 60 секунд.", 61, 383, 18, white);
        txt("2 ПИЛОТА      /      3 ЖИЗНИ      /      1 ПОБЕДИТЕЛЬ", 61, 705, 14, muted);
        box(711, 111, 450, 547, panel, 249);
        frame(711, 111, 450, 547);
        txt(registering ? "Новый пилот" : "Вход в игру", 746, 147, 31);
        txt("АДРЕС СЕРВЕРА  /  IPv4", 746, 213, 13, muted);
        input(0, 746, 237, 380, 46, "127.0.0.1");
        txt("НИК  /  A–Z, 0–9, _", 746, 307, 13, muted);
        input(1, 746, 331, 380, 46, "Ваш позывной");
        txt("ПАРОЛЬ", 746, 401, 13, muted);
        input(2, 746, 425, 380, 46, "От 6 символов");
        if (button(link          ? "Подключение..."
                   : registering ? "Зарегистрироваться"
                                 : "Войти",
                   746, 499, 380, 54, mint, 19))
            login();
        if (button(registering ? "Уже есть аккаунт?   Войти" : "Создать аккаунт", 746, 569, 380, 45, 0, 15)) {
            registering = !registering;
            link.reset();
            focus = 1;
        }
        txt("Tab / Shift+Tab: выбор поля", 936, 628, 13, muted, 2);
        txt("Для игры на этом ПК сначала запустите сервер.", 938, 680, 14, muted, 2);
    }
    void chat(int x, int y, int w, int h) {
        auto &s = *link;
        box(x, y, w, h, panel);
        frame(x, y, w, h);
        txt(s.room ? "Чат комнаты" : "Общий чат", x + 19, y + 18, 20);
        stroke(x, y + 58, x + w - 1, y + 58, line);
        std::vector<std::pair<string, Color>> rows;
        for (auto &it : s.chat) {
            rows.emplace_back(it.first, it.first == s.me.name ? mint : gold);
            string row;
            for (size_t i = 0; i < it.second.size();) {
                size_t begin = i;
                decode(it.second, i);
                auto ch = it.second.substr(begin, i - begin);
                if (measure(row + ch, 15) > w - 38) {
                    rows.emplace_back(row, white);
                    row.clear();
                }
                row += ch;
            }
            rows.emplace_back(row, white);
            rows.emplace_back("", white);
        }
        if (rows.empty())
            txt("Напишите первым", x + 20, y + 83, 15, muted);
        int nr = (h - 142) / 20;
        for (int i = std::max(0, int(rows.size()) - nr), j = 0; i < int(rows.size()); i++, j++)
            txt(rows[i].first, x + 19, y + 77 + j * 20, 15, rows[i].second);
        input(3, x + 14, y + h - 62, w - 84, 45, "Enter: чат");
        if (button(">", x + w - 61, y + h - 62, 46, 45, mint, 20))
            chatSend();
    }
    void lobby() {
        auto &s = *link;
        txt("Центр полётов", 37, 101, 32);
        txt(s.me.name + "    /    " + to_string(s.me.wins) + " побед    /    " + to_string(s.me.best) +
                " рекорд",
            1148, 112, 17, mint, 1);
        for (int i = 0; i < 3; i++) {
            string names[] = {"Комнаты", "Рекорды", "Достижения"};
            if (button(names[i], 38 + i * 184, 161, 174, 44, tab == i ? mint : 0)) {
                tab = i;
                page = 0;
            }
        }
        if (button("Выйти из аккаунта", 608, 161, 184, 44, 0, 14)) {
            link.reset();
            focus = 1;
            fields[2].clear();
            fields[3].clear();
            registering = false;
            return;
        }
        box(38, 221, 754, 475, panel);
        frame(38, 221, 754, 475);
        if (tab == 0) {
            if (button("+   Создать PvP", 59, 242, 338, 59, mint, 19))
                s.sendText("CREATE");
            if (button("Играть против бота", 416, 242, 354, 59, gold, 19))
                s.sendText("BOT");
            txt("ОТКРЫТЫЕ МАТЧИ   /   " + to_string(s.rooms.size()), 61, 328, 14, muted);
            int pages = std::max(1, (int(s.rooms.size()) + 4) / 5);
            page = std::clamp(page, 0, pages - 1);
            if (button("<", 652, 317, 32, 33))
                page = std::max(0, page - 1);
            txt(to_string(page + 1) + "/" + to_string(pages), 710, 326, 14, white, 2);
            if (button(">", 738, 317, 32, 33))
                page = std::min(pages - 1, page + 1);
            if (s.rooms.empty()) {
                ship(414, 463, 1.85f, violet);
                txt("Сейчас нет открытых комнат", 415, 523, 21, white, 2);
                txt("Создайте дуэль или потренируйтесь с ION.", 415, 565, 16, muted, 2);
            }
            for (int i = 0; i < 5 && page * 5 + i < int(s.rooms.size()); i++) {
                auto &r = s.rooms[page * 5 + i];
                int y = 361 + 63 * i;
                box(59, y, 711, 55, ink);
                txt("#" + to_string(r.id), 70, y + 18, 15, violet);
                txt(r.a + (r.b == "-" ? "  /  ожидание" : "  vs  " + r.b), 135, y + 17, 16, white, 0, 333);
                txt("Зр.: " + to_string(r.watchers), 478, y + 20, 13, muted);
                if (r.b == "-") {
                    if (button("Войти", 539, y + 8, 95, 39, mint, 14))
                        s.sendText("JOIN " + to_string(r.id));
                } else
                    txt("В игре", 586, y + 19, 14, gold, 2);
                if (button("Смотреть", 644, y + 8, 114, 39, 0, 14))
                    s.sendText("WATCH " + to_string(r.id));
            }
        } else if (tab == 1) {
            txt("ТОП-10    /    ЛИЧНЫЙ РЕКОРД", 62, 246, 15, mint);
            txt("ИГРЫ", 459, 246, 14, muted);
            txt("ПОБЕДЫ", 548, 246, 14, muted);
            txt("ОЧКИ", 689, 246, 14, muted);
            if (s.scores.empty())
                txt("Завершите первый матч, чтобы попасть в рейтинг.", 416, 442, 16, muted, 2);
            for (int i = 0; i < int(s.scores.size()); i++) {
                auto &p = s.scores[i];
                int y = 287 + i * 39;
                bool mine = p.name == s.me.name;
                box(59, y - 6, 711, 34, i % 2 ? panel : ink);
                if (mine) {
                    box(59, y - 6, 711, 34, mint, 18);
                    box(59, y - 6, 3, 34, mint);
                }
                constexpr Color medals[] = {gold, 0xc9d2e3, 0xe6a681};
                if (i < 3) {
                    circle(89, y + 10, 13, medals[i]);
                    txt(to_string(i + 1), 89, y + 2, 15, ink, 2);
                } else
                    txt(to_string(i + 1), 89, y + 2, 15, muted, 2);
                txt(p.name, 145, y, 16, mine ? mint : white);
                txt(to_string(p.games), 462, y, 16);
                txt(to_string(p.wins), 549, y, 16);
                txt(to_string(p.best), 690, y, 16, mint);
            }
        } else {
            string titles[] = {"Первый полёт", "На орбите", "Сборщик", "Невредимый", "Ветеран"};
            string hints[] = {"Завершить матч", "Выиграть дуэль", "Собрать 3 кристалла за матч",
                              "60 секунд без урона", "Завершить 5 матчей"};
            int unlocked = 0;
            for (int i = 0; i < 5; ++i)
                unlocked += (s.me.badges >> i) & 1;
            txt("ОТКРЫТО " + to_string(unlocked) + "/5", 62, 237, 13, mint);
            for (int i = 0; i < 5; ++i)
                box(592 + i * 36, 241, 30, 5, i < unlocked ? mint : line);
            for (int i = 0; i < 5; i++) {
                bool yes = s.me.badges & (1 << i);
                int y = 267 + i * 82;
                box(59, y, 711, 79, ink);
                circle(103, y + 39, 22, yes ? mint : line);
                txt(to_string(i + 1), 103, y + 29, 20, yes ? ink : muted, 2);
                txt(titles[i], 151, y + 13, 20, yes ? mint : white);
                txt(hints[i], 151, y + 45, 15, muted);
                txt(yes ? "ОТКРЫТО" : "ЗАКРЫТО", 740, y + 31, 13, yes ? mint : muted, 1);
            }
        }
        chat(814, 161, 348, 535);
    }
    void lane(int i, int x, int y) {
        auto &s = *link;
        auto &m = s.game;
        auto &p = m.p[i];
        Color c = i ? gold : mint;
        box(x - 1, y - 66, 362, 611, panel);
        frame(x - 1, y - 66, 362, 611, c);
        txt(s.names[i] + (i == s.role ? "  /  ВЫ" : ""), x + 12, y - 49, 17, c, 0, 247);
        txt(to_string(p.score(m.tick)), x + 344, y - 49, 17, white, 1);
        const int hp = std::clamp(p.hp, 0, 3);
        txt("HP " + to_string(hp) + "/3", x + 12, y - 25, 13, hp <= 1 ? pink : white);
        for (int k = 0; k < 3; ++k) {
            int hx = x + 69 + 19 * k;
            frame(hx, y - 20, 15, 8, k < hp ? pink : line);
            if (k < hp)
                box(hx + 2, y - 18, 11, 4, pink);
        }
        const int percent = 100 * (420 - std::clamp(p.cool, 0, 420)) / 420;
        const Color charge = p.shield ? mint : (p.cool ? violet : c);
        txt("ЩИТ " + to_string(percent) + "%", x + 145, y - 25, 12, charge);
        frame(x + 230, y - 21, 115, 10, line);
        box(x + 232, y - 19, 111 * percent / 100, 6, charge);
        box(x, y, 360, 480, ink);
        SDL_Rect clip{x, y, 360, 480};
        SDL_RenderSetClipRect(g, &clip);
        stars(x, y, 360, 480, 3, 22);
        for (int a = 1; a < 6; a++)
            stroke(x + a * 60, y, x + a * 60, y + 480, line, 80);
        for (int a = 0; a < 8; a++) {
            int h = (a * 60 + int(time * 47)) % 480;
            stroke(x, y + h, x + 360, y + h, line, 80);
        }
        for (auto &r : m.field) {
            float xx = x + r.x, yy = y + r.y;
            if (!r.type)
                meteor(xx, yy, r.r, r.x * .07f);
            else if (!(r.taken & (1 << i))) {
                // Spin the facets; keep the outer glow centred on the pickup.
                float facet = 5.f + 4.f * std::abs(std::cos(time * 3.f + r.x));
                circle(int(xx), int(yy), 17, mint, 32);
                tri({xx - facet, yy}, {xx, yy - 12}, {xx, yy + 12}, white);
                tri({xx + facet, yy}, {xx, yy - 12}, {xx, yy + 12}, mint);
                stroke(int(xx - facet), int(yy), int(xx + facet), int(yy), violet, 170);
            }
        }
        float xx = x + p.x, yy = y + p.y;
        if (p.shield || p.inv) {
            circle(int(xx), int(yy), 24, p.shield ? mint : pink, 52);
            circle(int(xx), int(yy), 24, p.shield ? mint : pink, 220, false);
        }
        if (!p.inv || p.inv % 10 < 7)
            ship(xx, yy, 1, c);
        SDL_RenderSetClipRect(g, nullptr);
        if (p.inv && m.tick > 0) {
            // Fixed perimeter cue stays visible even when the hull is blinking.
            int alpha = 45 + std::clamp(p.inv, 0, 90);
            box(x, y, 360, 3, pink, alpha);
            box(x, y + 477, 360, 3, pink, alpha);
            box(x, y + 3, 3, 474, pink, alpha);
            box(x + 357, y + 3, 3, 474, pink, alpha);
        }
        if (m.tick < 0) {
            box(x, y, 360, 480, ink, 96);
            int beat = std::clamp((-m.tick + 59) / 60, 1, 3);
            circle(x + 180, y + 220, 57, c, 32);
            circle(x + 180, y + 220, 55, c, 165, false);
            txt("ДО СТАРТА", x + 180, y + 137, 16, white, 2);
            txt(to_string(beat), x + 180, y + 183, 70, c, 2);
            for (int j = 0; j < 3; ++j)
                box(x + 150 + j * 21, y + 295, 17, 5, j < beat ? c : line);
        }
        txt("Кристаллы: " + to_string(p.stars), x + 12, y + 501, 16, muted);
        txt(p.shield ? "БАРЬЕР"
            : p.cool ? "ЩИТ: " + to_string((p.cool + 59) / 60) + " с"
                     : "ЩИТ ГОТОВ",
            x + 344, y + 503, 14, c, 1);
    }
    void roomView() {
        auto &s = *link;
        if (!s.playing) {
            box(38, 135, 754, 496, panel, 245);
            frame(38, 135, 754, 496);
            ship(412, 261 + 8 * std::sin(time * 2), 2, mint);
            txt("Комната #" + to_string(s.room), 415, 345, 33, white, 2);
            txt("Ожидание второго пилота", 415, 402, 19, mint, 2);
            txt("Войдите с другого клиента и выберите эту комнату.", 415, 453, 16, muted, 2);
        } else {
            lane(0, 38, 151);
            lane(1, 422, 151);
        }
        chat(806, 85, 356, 411);
        box(806, 508, 356, 125, panel);
        txt(s.role == 2 ? "ЗРИТЕЛЬ" : "КОМНАТА #" + to_string(s.room), 822, 525, 15, mint);
        const int remaining = std::clamp(Game::limit - s.game.tick, 0, Game::limit);
        const int seconds = (remaining + 59) / 60;
        const Color timerColor = seconds <= 10 ? pink : gold;
        txt(s.playing ? to_string(seconds) + " с" : "Ожидание", 1141, 525, 17, timerColor, 1);
        if (s.playing) {
            box(822, 547, 319, 3, line);
            box(822, 547, 319 * remaining / Game::limit, 3, timerColor);
        }
        if (s.role == 2) {
            txt("Вы наблюдаете за дуэлью", 822, 555, 15, white);
            txt("Enter: написать в чат комнаты", 822, 582, 15, muted);
            txt("Выход зрителя не завершает матч.", 822, 605, 14, muted);
        } else {
            txt("WASD / стрелки   •   пробел: щит", 822, 555, 15, white);
            txt("Кристалл +75   •   жизнь +50", 822, 582, 15, muted);
            txt("Уклоняйтесь от метеоритов.", 822, 605, 14, muted);
        }
        const bool competing = s.role != 2 && s.playing;
        const bool confirming = competing && nowMs() < surrenderUntil;
        if (button(!competing ? "В лобби" : confirming ? "Подтвердить сдачу" : "Сдаться и выйти",
                   806, 645, 356, 51, confirming ? pink : 0, 16)) {
            if (competing && !confirming)
                surrenderUntil = nowMs() + 3000;
            else {
                surrenderUntil = 0;
                s.sendText("LEAVE");
            }
        }
    }
    void result() {
        auto &s = *link;
        bool spect = s.role == 2;
        bool tie = s.winner == 2;
        string title = tie                  ? "Ничья"
                       : spect              ? "Победил " + s.names[s.winner]
                       : s.winner == s.role ? "Победа!"
                                            : "Поражение";
        Color winnerColor = tie ? white : (s.winner == 1 ? gold : mint);
        Color titleColor = !tie && !spect && s.winner != s.role ? pink : winnerColor;
        box(239, 131, 722, 497, panel);
        frame(239, 131, 722, 497);
        txt("РЕЗУЛЬТАТ ДУЭЛИ", 600, 174, 15, muted, 2);
        txt(title, 600, 219, 43, titleColor, 2, 650);
        for (int i = 0; i < 2; ++i) {
            int x = 430 + i * 340;
            Color c = i ? gold : mint;
            bool won = s.winner == i;
            box(x - 151, 287, 302, 170, ink);
            if (won) {
                box(x - 151, 287, 302, 170, c, 24);
                box(x - 151, 287, 302, 3, c);
                txt("ПОБЕДИТЕЛЬ", x, 301, 14, c, 2);
            }
            frame(x - 151, 287, 302, 170, won ? c : line);
            ship(x, 350, 1.3, c);
            txt(s.names[i], x, 392, 20, won ? c : white, 2, 278);
            txt(to_string(s.points[i]) + " очк.", x, 421, 22, won ? c : white, 2);
        }
        txt(s.reason == 2 ? "Ранний выход: без записи в рейтинг"
            : s.reason    ? "Соперник покинул матч"
                          : "Матч завершён",
            600, 473, 16, muted, 2);
        if (button("Вернуться в лобби", 429, 521, 342, 58, mint, 18))
            s.ended = false;
    }
    void keyDown(SDL_KeyboardEvent e) {
        auto k = e.keysym.sym;
        if (k == SDLK_F11) {
            if (!e.repeat)
                toggle();
            return;
        }
        if (k == SDLK_ESCAPE) {
            surrenderUntil = 0;
            if (focus >= 0)
                focus = -1;
            else if (link && link->ended)
                link->ended = false;
            return;
        }
        if (k == SDLK_TAB && (!link || !link->logged)) {
            const bool backwards = (e.keysym.mod & KMOD_SHIFT) != 0;
            focus = focus < 0 ? (backwards ? 2 : 0) : (focus + (backwards ? 2 : 1)) % 3;
            return;
        }
        if (k == SDLK_BACKSPACE && focus >= 0)
            popUtf(fields[focus]);
        if (k == SDLK_RETURN || k == SDLK_KP_ENTER) {
            if (!link || !link->logged) {
                if (focus == 1)
                    focus = 2;
                else
                    login();
            } else if (link->ended)
                link->ended = false;
            else if (focus == 3)
                chatSend();
            else
                focus = 3;
        }
    }
    void network() {
        if (!link)
            return;
        auto &s = *link;
        auto kb = SDL_GetKeyboardState(nullptr);
        int m = 0;
        if (focus != 3 && SDL_GetKeyboardFocus() == win) {
            if (kb[SDL_SCANCODE_A] || kb[SDL_SCANCODE_LEFT])
                m |= 1;
            if (kb[SDL_SCANCODE_D] || kb[SDL_SCANCODE_RIGHT])
                m |= 2;
            if (kb[SDL_SCANCODE_W] || kb[SDL_SCANCODE_UP])
                m |= 4;
            if (kb[SDL_SCANCODE_S] || kb[SDL_SCANCODE_DOWN])
                m |= 8;
            if (kb[SDL_SCANCODE_SPACE])
                m |= 16;
        }
        bool logged = s.logged, ended = s.ended;
        s.poll(m);
        if (s.dead()) {
            link.reset();
            focus = 1;
            warn("Нет связи. Проверьте адрес и запустите сервер.");
            return;
        }
        if (!s.error.empty()) {
            warn(s.error);
            s.error.clear();
            if (!s.logged) {
                link.reset();
                return;
            }
        }
        if (s.logged && !logged) {
            tone(880);
            focus = -1;
            fields[2].clear();
        }
        if (s.room != prevRoom) {
            prevRoom = s.room;
            surrenderUntil = 0;
            fields[3].clear();
            focus = -1;
            oldTick = -181;
            oldHp = 3;
            oldStars = 0;
        }
        if (!ended && s.ended)
            tone(s.role == s.winner ? 990 : 215, .32f);
        if (s.playing && s.role < 2) {
            auto &p = s.game.p[s.role];
            if (p.hp < oldHp)
                tone(120, .23f);
            if (p.stars > oldStars)
                tone(1170);
            if ((s.game.tick / 60 != oldTick / 60 && s.game.tick < 0) || (oldTick < 0 && s.game.tick >= 0))
                tone(s.game.tick >= 0 ? 850 : 480);
            oldTick = s.game.tick;
            oldHp = p.hp;
            oldStars = p.stars;
        }
    }
    void snapshot(string name) {
        int w, h;
        SDL_GetRendererOutputSize(g, &w, &h);
        auto surface = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
        SDL_RenderReadPixels(g, nullptr, SDL_PIXELFORMAT_ARGB8888, surface->pixels, surface->pitch);
        SDL_SaveBMP(surface, (name + ".bmp").c_str());
        SDL_FreeSurface(surface);
    }

  public:
    int run(int argc, char **argv) {
        if (argc > 1)
            fields[0] = argv[1];
        if (argc > 2)
            port = std::stoi(argv[2]);
        bool demo = argc > 3 && string(argv[3]) == "--smoke";
        int stage = 0;
        auto t0 = nowMs();
        for (;;) {
            click = false;
            SDL_Event e;
            while (SDL_PollEvent(&e)) {
                if (e.type == SDL_QUIT)
                    return 0;
                if (e.type == SDL_MOUSEMOTION) {
                    mx = e.motion.x;
                    my = e.motion.y;
                }
                if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT) {
                    mx = e.button.x;
                    my = e.button.y;
                    click = true;
                    focus = -1;
                }
                if (e.type == SDL_KEYDOWN)
                    keyDown(e.key);
                if (e.type == SDL_TEXTINPUT && focus != -1) {
                    string extra = e.text.text;
                    auto &dest = fields[focus];
                    int max[] = {15, 14, 72, 180};
                    if (dest.size() + extra.size() <= size_t(max[focus]) && printable(extra))
                        dest += extra;
                }
            }
            network();
            start();
            logo();
            if (!link || !link->logged)
                landing();
            else if (link->ended)
                result();
            else if (link->room)
                roomView();
            else
                lobby();
            if (link && link->logged) {
                circle(46, 728, 4, link->viaUdp() ? mint : gold);
                txt(link->viaUdp() ? "TCP + UDP" : "TCP", 60, 721, 13, muted);
                txt("Enter: чат    /    Esc: закрыть ввод    /    F11: экран", 1160, 721, 13, muted, 1);
            }
            if (nowMs() < noticeUntil) {
                box(208, 658, 784, 52, 0x50283a);
                txt(notice, 600, 673, 18, white, 2);
            }
            if (demo) {
                if (nowMs() - t0 > 20000)
                    return 2;
                if (!stage) {
                    snapshot("access");
                    fields[1] = "Nova" + to_string(randombytes_uniform(100000));
                    fields[2] = "Demo_78";
                    login();
                    stage = 1;
                } else if (stage == 1 && link && link->logged && link->viaUdp()) {
                    snapshot("lobby");
                    link->sendText("BOT");
                    stage = 2;
                } else if (stage == 2 && link && link->playing && link->game.tick > 245) {
                    snapshot("flight");
                    return 0;
                }
            }
            SDL_RenderPresent(g);
            SDL_Delay(6);
        }
    }
};
int main(int argc, char **argv) {
    try {
        initialize();
        App app;
        return app.run(argc, argv);
    } catch (const std::exception &e) {
        std::cerr << e.what() << std::endl;
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "ORBIT", e.what(), nullptr);
        return 1;
    }
}
