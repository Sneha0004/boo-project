// Carries messages between two paired Boos: when he comes out with one, and what the bubble says.
// Shared by Windows and the Mac. Each app brings its own line to the server and its own window for the bubble.
#pragma once
#include "box.h"
#include "ghost.h"
#include "mailbox.h"

inline const char notACode[] = "That isn't a pairing code";
/// A pairing code is the server's address and the shared key: https://boo.example.workers.dev#key
struct Pairing {
    std::string host;
    int port = 0;
    bool secure = true;
    std::string key;
    static bool read(const std::string &code, Pairing &out);
};

class Courier {
public:
    enum class State { alone, connecting, online, refused };
    Mailbox box;
    State state = State::alone;
    /// How this computer writes the time of a message, given in milliseconds since 1970.
    std::function<std::string(double)> clock = [](double) { return std::string(); };

    Courier();
    Courier(const Courier &) = delete;
    /// An empty code means nobody. False if it isn't a pairing code. Connecting is up to the app.
    bool pair(std::string code);
    bool isPaired() const { return state != State::alone; }
    bool canRepeat() const { return lastRead && !showing; }
    const char *describe() const;
    /// What to know while writing, if anything. He keeps new messages until the writing is done.
    std::string note() const;
    std::string pairingNote() const;           // under the pairing code

    /// Decides what Boo says now, if anything. `area` is the screen being used, y up.
    void tick(Ghost &, const Rect &area, double now);
    bool isSpeaking() const { return up; }
    const Words &words() const { return said; }
    void click(Ghost &, double now);
    void announce(const std::string &text) { urgent = text; }   // Boo himself, at once
    void repeat();                             // the last message once more

private:
    std::optional<Message> showing;            // the message Boo is bringing
    std::optional<Message> lastRead;           // the server has forgotten it, so only until Boo quits
    std::deque<std::string> notices;
    std::string urgent;
    bool up = false, setsOut = false, glad = false;
    double started = 0, shownAt = 0, noticeAt = 0;
    Words said;
    bool isWaiting(const std::string &id) const;
    std::string footer() const;
};
