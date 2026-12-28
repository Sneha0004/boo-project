// Fetches a newer Boo and puts it in the place of this one.
#pragma once
#include "update.h"
#include "win.h"

class Updater {
public:
    std::string page = updatePage;             // the tests have their own
    /// Looks, and fetches if there is something newer. Posts `message` with an UpdateNews in wParam.
    /// `done` means the new one lies ready: then `swap`.
    void start(HWND receiver, UINT message);
    bool isBusy() const { return busy; }
    void heard(UpdateNews n) { if (n != UpdateNews::getting) busy = false; }
    /// Puts the new one in place and starts it. It waits for this one to quit, which is up to the caller.
    static bool swap();
    /// In the new one: waits for the old one, and clears it away.
    static void arrive(DWORD oldProcess);
private:
    bool busy = false;
};
