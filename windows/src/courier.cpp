#include "courier.h"
#include <algorithm>
#include <utility>

static bool isLetter(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

bool Pairing::read(const std::string &code, Pairing &out) {
    size_t hash = code.find('#');
    if (hash == std::string::npos) return false;
    std::string key = code.substr(hash + 1), host = code.substr(0, hash);
    if (key.size() < 20 || key.size() > 200) return false;
    if (!std::all_of(key.begin(), key.end(), [](char c) { return isLetter(c) || c == '-' || c == '_'; })) return false;
    bool secure = !host.starts_with("http://");
    if (size_t at = host.find("://"); at != std::string::npos) {
        if (secure && !host.starts_with("https://")) return false;
        host.erase(0, at + 3);
    }
    if (host.ends_with('/')) host.pop_back();
    int port = secure ? 443 : 80;
    if (size_t colon = host.find(':'); colon != std::string::npos) {
        std::string digits = host.substr(colon + 1);
        if (digits.empty() || digits.size() > 5) return false;
        port = 0;
        for (char c : digits) { if (c < '0' || c > '9') return false; port = port * 10 + c - '0'; }
        if (port < 1 || port > 65535) return false;
        host.resize(colon);
    }
    if (host.empty() || host.size() > 250) return false;
    if (!std::all_of(host.begin(), host.end(), [](char c) { return isLetter(c) || c == '.' || c == '-'; })) return false;
    out = {host, port, secure, key};
    // Without encryption the key could be read on the way, so only on this very computer.
    return secure || host == "127.0.0.1" || host == "localhost";
}

Courier::Courier() {
    box.wasRead = [this](int count) {
        notices.push_back(count == 1 ? "Your message was read" : "Your messages were read");
        glad = true;
    };
    box.refused = [this](const std::string &why) { notices.push_back("Your message didn't go through: " + why); };
}

bool Courier::pair(std::string code) {
    auto blank = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
    while (!code.empty() && blank(code.back())) code.pop_back();
    while (!code.empty() && blank(code.front())) code.erase(0, 1);
    Pairing p;
    if (!code.empty() && !Pairing::read(code, p)) return false;
    if (code == box.code) return true;
    box.code = code;
    lastRead.reset();
    notices.clear();
    box.forget();                              // and saves
    return true;
}

const char *Courier::describe() const {
    switch (state) {
    case State::alone: return "Not paired yet";
    case State::connecting: return "Offline. It\u2019ll go as soon as Boo connects.";
    case State::online: return "Connected";
    case State::refused: break;
    }
    return "The pairing code isn\u2019t accepted";
}

std::string Courier::note() const {
    if (!urgent.empty()) return urgent;
    if (!box.inbox.empty()) return "A message is waiting for you";
    return state == State::online ? "" : describe();
}

std::string Courier::pairingNote() const { return state == State::connecting ? "Not connected right now" : describe(); }

bool Courier::isWaiting(const std::string &id) const {
    return std::any_of(box.inbox.begin(), box.inbox.end(), [&](auto &m) { return m.id == id; });
}

std::string Courier::footer() const {
    std::string s = showing->at > 0 ? clock(showing->at) : "";
    if (!s.empty()) s += " | ";
    s += "click to close";
    size_t more = box.inbox.size() - isWaiting(showing->id);
    if (more) s += " | " + std::to_string(more) + " more";
    return s;
}

void Courier::repeat() { if (canRepeat()) { showing = lastRead; setsOut = true; } }

void Courier::tick(Ghost &ghost, const Rect &area, double now) {
    // Read on another computer in the meantime, or paired with someone else.
    if (showing && !isWaiting(showing->id) && !(lastRead && lastRead->id == showing->id)) {
        showing.reset();
        up = setsOut = false;
        ghost.delivered();
    }
    if (!showing && !box.inbox.empty()) { showing = box.inbox.front(); setsOut = true; }
    if (setsOut) {
        setsOut = up = false;                  // a notice can wait
        started = now;
        // Out from his side of the screen, far enough to be noticed, short of the middle.
        double side = ghost.position.x < area.midX() ? -0.25 : 0.25;
        ghost.deliver({area.midX() + side * area.w, area.minY() + 0.55 * area.h});
    }
    if (showing) {
        if (!up && (ghost.hasArrived() || now - started > 6)) { up = true; shownAt = now; }
        if (up) said = {showing->text.empty() ? "(an animation this Boo doesn't know yet)" : showing->text, footer(), false};
        return;
    }
    if (glad) {
        glad = false;
        ghost.feel(Emote::heart);
        noticeAt = now + 1.5;                  // the heart first: they'd be in each other's way
    }
    if (!urgent.empty()) {
        said = {std::exchange(urgent, {}), "", true};
        up = true;
        shownAt = now;
    }
    if (up && now - shownAt > 5) up = false;
    if (!up && !notices.empty() && now > noticeAt) {
        said = {notices.front(), "", true};
        notices.pop_front();
        up = true;
        shownAt = now;
    }
}

void Courier::click(Ghost &ghost, double now) {
    // It may have popped up right under a click that was meant for something else.
    if (!up || now - shownAt < 0.7) return;
    up = false;
    if (!showing) return;
    lastRead = std::move(showing);
    showing.reset();
    if (isWaiting(lastRead->id)) box.markRead(lastRead->id);
    if (box.inbox.empty()) ghost.delivered();  // or stay for the next one
}
