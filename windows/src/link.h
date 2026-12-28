// The line to the server: a WebSocket on its own thread, which sleeps until something happens.
// Reconnects by itself. Understands nothing of what goes over it.
#pragma once
#include "courier.h"
#include "win.h"
#include <memory>
#include <string>

class Link {
public:
    enum Event : WPARAM { connected = 1, disconnected, wrongKey, text };
    ~Link() { stop(); }
    /// Posts `message` to `receiver`: wParam is an Event + 16 * ticket, lParam a std::string* to delete.
    void start(HWND receiver, UINT message, const Pairing &, const std::string &device, unsigned ticket);
    void stop();
    void send(const std::string &);                    // dropped if there is no connection
    void check();                                      // the computer woke up: is the line still alive?
private:
    struct Worker;
    std::shared_ptr<Worker> worker;
    HANDLE thread = nullptr;
};
