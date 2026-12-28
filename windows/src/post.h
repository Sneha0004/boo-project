// The courier and the line to the server, tied to Windows: ids, the clock and an encrypted file.
#pragma once
#include "courier.h"
#include "link.h"

std::string utf8(const std::wstring &);
std::wstring wide(const std::string &);

class Post {
public:
    Courier courier;

    void start(HWND receiver, UINT message);
    void stop() { link.stop(); }
    /// An empty code means nobody. False if it isn't a pairing code.
    bool pair(const std::string &code);
    void send(const std::wstring &text) { courier.box.send(newId(), utf8(text)); }
    void handle(WPARAM, LPARAM);                       // what `message` carries
    void check() { link.check(); }

private:
    Link link;
    HWND receiver = nullptr;
    UINT message = 0;
    unsigned ticket = 0;
    void connect();
    void save() const;
    void load();
    static std::string newId();
};
