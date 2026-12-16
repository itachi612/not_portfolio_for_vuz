#pragma once
#include "net.hpp"
#include <sqlite3.h>
#ifndef _WIN32
#include <sys/stat.h>
#endif

struct Profile {
    string name, hash;
    int games = 0, wins = 0, best = 0, badges = 0;
    string stats() const {
        return name + " " + to_string(games) + " " + to_string(wins) + " " + to_string(best) + " " +
               to_string(badges);
    }
};

struct Store {
    sqlite3 *db = nullptr;
    Byte key[32]{};
    std::map<string, Profile> people;
    void exec(const char *sql) {
        if (sqlite3_exec(db, sql, nullptr, nullptr, nullptr) != SQLITE_OK)
            throw std::runtime_error(sqlite3_errmsg(db));
    }
    Store() {
#ifndef _WIN32
        umask(0077);
#endif
        std::ifstream f("orbit.key", std::ios::binary);
        if (f) {
            if (!f.read((char *)key, 32))
                throw std::runtime_error("Bad orbit.key");
        } else {
            if (std::ifstream("orbit.db").good())
                throw std::runtime_error("Missing orbit.key; restore it first");
            randombytes_buf(key, 32);
            std::ofstream k("orbit.key", std::ios::binary);
            if (!k.write((char *)key, 32).flush())
                throw std::runtime_error("Cannot save orbit.key");
        }
        if (sqlite3_open("orbit.db", &db) != SQLITE_OK)
            throw std::runtime_error("Cannot open orbit.db");
        exec("CREATE TABLE IF NOT EXISTS profiles (lookup TEXT PRIMARY KEY, payload BLOB NOT NULL)");
        sqlite3_stmt *s = nullptr;
        if (sqlite3_prepare_v2(db, "SELECT payload FROM profiles", -1, &s, nullptr) != SQLITE_OK)
            throw std::runtime_error("Schema");
        int rc;
        while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
            auto data = (const Byte *)sqlite3_column_blob(s, 0);
            int n = sqlite3_column_bytes(s, 0);
            if (n <= 40 || n > 1024)
                throw std::runtime_error("Bad row");
            string plain(n - 40, 0);
            if (crypto_secretbox_open_easy((Byte *)plain.data(), data + 24, n - 24, data, key))
                throw std::runtime_error("Wrong key or modified database");
            std::istringstream in(plain);
            Profile p;
            if (!(in >> p.name >> p.games >> p.wins >> p.best >> p.badges >> p.hash))
                throw std::runtime_error("Invalid profile");
            people[p.name] = p;
        }
        sqlite3_finalize(s);
        if (rc != SQLITE_DONE)
            throw std::runtime_error("Read error");
    }
    ~Store() {
        sqlite3_close(db);
        sodium_memzero(key, 32);
    }
    void save(const Profile &p) {
        Byte lookup[32];
        crypto_generichash(lookup, 32, (const Byte *)p.name.data(), p.name.size(), key, 32);
        string txt = p.stats() + " " + p.hash;
        vector<Byte> blob(40 + txt.size());
        randombytes_buf(blob.data(), 24);
        crypto_secretbox_easy(blob.data() + 24, (const Byte *)txt.data(), txt.size(), blob.data(), key);
        sqlite3_stmt *s = nullptr;
        if (sqlite3_prepare_v2(db, "INSERT OR REPLACE INTO profiles VALUES(?,?)", -1, &s, nullptr) !=
            SQLITE_OK)
            throw std::runtime_error("DB prepare");
        sqlite3_bind_text(s, 1, hex(lookup, 32).c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_blob(s, 2, blob.data(), int(blob.size()), SQLITE_TRANSIENT);
        int rc = sqlite3_step(s);
        sqlite3_finalize(s);
        if (rc != SQLITE_DONE)
            throw std::runtime_error("DB write");
    }
    string auth(string name, const string &pass, bool create) {
        if (name.size() < 3 || name.size() > 14 || name == "ION" ||
            name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
                string::npos)
            return "Ник: 3–14 латинских букв, цифр или _";
        if (pass.size() < 6 || pass.size() > 72)
            return "Пароль: 6–72 байта";
        if (create) {
            if (people.count(name))
                return "Этот ник уже занят";
            char h[crypto_pwhash_STRBYTES];
            if (crypto_pwhash_str(h, pass.data(), pass.size(), crypto_pwhash_OPSLIMIT_INTERACTIVE,
                                  crypto_pwhash_MEMLIMIT_INTERACTIVE))
                return "Недостаточно памяти";
            Profile p{name, h};
            save(p);
            people[name] = p;
        } else if (!people.count(name) ||
                   crypto_pwhash_str_verify(people.at(name).hash.c_str(), pass.data(), pass.size()))
            return "Неверный ник или пароль";
        return {};
    }
    string top() {
        vector<const Profile *> v;
        for (auto &[name, p] : people)
            if (p.games)
                v.push_back(&p);
        std::stable_sort(v.begin(), v.end(), [](auto a, auto b) {
            return a->best == b->best ? a->wins > b->wins : a->best > b->best;
        });
        string s = "TOP";
        for (size_t i = 0; i < v.size() && i < 10; i++)
            s += " " + v[i]->stats();
        return s;
    }
};
