# Boo for the Mac

Get `Boo-mac.zip` from the newest release, unpack it and move Boo to Applications. After that,
right-click him and choose **Update Boo** whenever there's a new version.

To build him yourself: install Apple's free command line tools with `xcode-select --install`, then run `./build.sh` here.

Right-click Boo, or click his head in the menu bar, for everything. For nudging buttons,
click **Allow…** in Settings. macOS may ask again after an update.

`Core/` joins the code shared with Windows (`../windows/src`) to Swift. `Sources/` is what only a Mac needs:
panels, mouse, settings and the connection for messages.

To test the shared part, from the main folder, after making `mac/build/test`:

    python -m ziglang c++ -std=c++20 -O1 -Wall mac/Core/boo.cpp windows/src/{ghost,renderer,sprites,wardrobe,box,courier,mailbox,json,update}.cpp mac/test/test.cpp -o mac/build/test/boo-mac-test.exe
