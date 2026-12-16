#pragma once
#include <cerrno>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <winsock2.h>
#include <ws2tcpip.h>
using Socket = SOCKET;
using AddrLen = int;
constexpr Socket bad = INVALID_SOCKET;
inline void shut(Socket s) { closesocket(s); }
inline bool busy() { return WSAGetLastError() == WSAEWOULDBLOCK; }
inline void nonblock(Socket s) {
    u_long one = 1;
    ioctlsocket(s, FIONBIO, &one);
}
#else
#include <arpa/inet.h>
#include <csignal>
#include <fcntl.h>
#include <netinet/tcp.h>
#include <sys/socket.h>
#include <unistd.h>
using Socket = int;
using AddrLen = socklen_t;
constexpr Socket bad = -1;
inline void shut(Socket s) { close(s); }
inline bool busy() { return errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR; }
inline void nonblock(Socket s) { fcntl(s, F_SETFL, fcntl(s, F_GETFL) | O_NONBLOCK); }
#endif
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstring>
#include <fstream>
#include <iostream>
#include <map>
#include <sodium.h>
#include <sstream>
#include <stdexcept>
#include <thread>
#include <vector>

using std::string;
using std::to_string;
using std::vector;
using Byte = unsigned char;
using u64 = uint64_t;
inline int64_t nowMs() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(
               std::chrono::steady_clock::now().time_since_epoch())
        .count();
}
inline void initialize() {
#ifdef _WIN32
    WSADATA w;
    if (WSAStartup(MAKEWORD(2, 2), &w))
        throw std::runtime_error("Winsock");
#else
    signal(SIGPIPE, SIG_IGN);
#endif
    if (sodium_init() < 0)
        throw std::runtime_error("sodium");
}
inline sockaddr_in address(const string &ip, int port) {
    sockaddr_in a{};
    a.sin_family = AF_INET;
    a.sin_port = htons(port);
    if (port < 1 || port > 65535 || inet_pton(AF_INET, ip.c_str(), &a.sin_addr) != 1)
        throw std::runtime_error("IPv4 / port");
    return a;
}
inline void fast(Socket s) {
    int one = 1;
    setsockopt(s, IPPROTO_TCP, TCP_NODELAY, (char *)&one, sizeof(one));
    nonblock(s);
}
inline string hex(const Byte *b, size_t n) {
    string h(2 * n + 1, ' ');
    sodium_bin2hex(h.data(), h.size(), b, n);
    h.pop_back();
    return h;
}
inline bool unhex(const string &s, Byte *b, size_t n) {
    return s.size() == 2 * n && sodium_hex2bin(b, n, s.data(), s.size(), nullptr, nullptr, nullptr) == 0;
}
inline string tail(std::istream &in) {
    string r;
    if (in.peek() == ' ')
        in.get();
    std::getline(in, r);
    return r;
}
inline bool printable(const string &s) {
    for (unsigned char c : s)
        if (c < 32 || c == 127)
            return false;
    return true;
}

// Each connection has independent keys per direction; each channel has a separate nonce space.
struct Cipher {
    Byte pub[32]{}, secret[32]{}, rx[32]{}, tx[32]{};
    u64 sent[2]{}, got[2]{};
    bool ready = false;
    Cipher() { crypto_kx_keypair(pub, secret); }
    ~Cipher() {
        sodium_memzero(secret, 32);
        sodium_memzero(rx, 32);
        sodium_memzero(tx, 32);
    }
    bool negotiate(string peer, bool server) {
        Byte k[32];
        if (!unhex(peer, k, 32))
            return false;
        ready = !(server ? crypto_kx_server_session_keys(rx, tx, pub, secret, k)
                         : crypto_kx_client_session_keys(rx, tx, pub, secret, k));
        return ready;
    }
    static void nonce(Byte *n, int ch, u64 seq) {
        n[0] = Byte(ch);
        for (int i = 0; i < 8; i++)
            n[1 + i] = Byte(seq >> (8 * i));
    }
    string seal(const string &value, int ch = 0) {
        Byte n[24]{};
        nonce(n, ch, ++sent[ch]);
        vector<Byte> c(value.size() + 16);
        crypto_secretbox_easy(c.data(), (const Byte *)value.data(), value.size(), n, tx);
        return to_string(sent[ch]) + " " + hex(c.data(), c.size());
    }
    string open(const string &packet, int ch = 0) {
        std::istringstream in(packet);
        u64 seq;
        string h;
        if (!ready || !(in >> seq >> h) || seq <= got[ch] || (!ch && seq != got[ch] + 1) || h.size() <= 32 ||
            h.size() > 32768)
            return {};
        vector<Byte> c(h.size() / 2);
        if (!unhex(h, c.data(), c.size()))
            return {};
        Byte n[24]{};
        nonce(n, ch, seq);
        string value(c.size() - 16, 0);
        if (crypto_secretbox_open_easy((Byte *)value.data(), c.data(), c.size(), n, rx))
            return {};
        got[ch] = seq;
        return value;
    }
};
struct Wire {
    Socket fd = bad;
    Cipher cipher;
    string input, output;
    int64_t last = nowMs();
    bool dead = false;
    ~Wire() {
        if (fd != bad)
            shut(fd);
    }
    void queue(string msg) {
        if (cipher.ready && !dead) {
            output += cipher.seal(msg) + "\n";
            if (output.size() > 256 * 1024)
                dead = true;
        }
    }
    void flush() {
        if (output.empty() || dead)
            return;
        int n = send(fd, output.data(), int(output.size()), 0);
        if (n > 0)
            output.erase(0, n);
        else if (!busy())
            dead = true;
    }
    template <typename F> void readFrames(F cb) {
        char buf[8192];
        int n = recv(fd, buf, sizeof buf, 0);
        if (n == 0 || (n < 0 && !busy())) {
            dead = true;
            return;
        }
        if (n > 0)
            input.append(buf, n);
        size_t i;
        while (!dead && (i = input.find('\n')) != string::npos) {
            string row = input.substr(0, i);
            input.erase(0, i + 1);
            if (i > 33000 || row.empty()) {
                dead = true;
                return;
            }
            if (cipher.ready)
                row = cipher.open(row);
            if (row.empty() || !printable(row)) {
                dead = true;
                return;
            }
            last = nowMs();
            cb(row);
        }
        if (input.size() > 33000 || nowMs() - last > 20000)
            dead = true;
    }
};
