import AppKit
import CryptoKit

/// Fetches a newer Boo and puts it in the place of this one. Counterpart of updater.cpp.
final class Updater {
    static let shared = Updater()
    /// Boo has something to say about it.
    var onNews: () -> Void = {}
    private var isBusy = false

    func say(_ news: Int) {
        boo_say(Int32(news))
        onNews()
    }

    func start() {
        guard !isBusy else { return }
        isBusy = true
        say(booLooking)
        Task { @MainActor in
            let news = await look()
            isBusy = false
            if news == booUpdated { restart() } else { say(news) }
        }
    }

    @MainActor private func look() async -> Int {
        let page = String(cString: boo_update_page())
        guard let data = await fetch(page + String(cString: boo_update_offer())), let json = String(data: data, encoding: .utf8) else { return booUnreachable }
        let offer = boo_update_read(json)
        guard offer.valid, let path = offer.path, let sum = offer.sha256 else { return booBroken }
        guard offer.version > boo_version() else { return booNewest }
        let address = page + String(cString: path), wanted = String(cString: sum)
        // macOS runs an app fresh from Downloads somewhere hidden, where it can't be replaced.
        let here = Bundle.main.bundleURL
        guard !here.path.contains("/AppTranslocation/"), FileManager.default.isWritableFile(atPath: here.deletingLastPathComponent().path) else { return booStuck }
        say(booGetting)
        guard let zip = await fetch(address) else { return booUnreachable }
        guard SHA256.hash(data: zip).map({ String(format: "%02x", $0) }).joined() == wanted else { return booBroken }
        let id = Bundle.main.bundleIdentifier
        return await Task.detached { Updater.replace(here, with: zip, id: id) }.value
    }

    private func fetch(_ address: String) async -> Data? {
        guard let url = URL(string: address) else { return nil }
        let request = URLRequest(url: url, cachePolicy: .reloadIgnoringLocalCacheData, timeoutInterval: 30)
        guard let (data, response) = try? await URLSession.shared.data(for: request), (response as? HTTPURLResponse)?.statusCode == 200 else { return nil }
        return data
    }

    private static func replace(_ app: URL, with zip: Data, id: String?) -> Int {
        let files = FileManager.default
        guard let folder = try? files.url(for: .itemReplacementDirectory, in: .userDomainMask, appropriateFor: app, create: true) else { return booStuck }
        defer { try? files.removeItem(at: folder) }
        let packed = folder.appendingPathComponent("Boo.zip"), fresh = folder.appendingPathComponent("Boo.app")
        guard (try? zip.write(to: packed)) != nil else { return booStuck }
        guard run("/usr/bin/ditto", "-x", "-k", packed.path, folder.path), Bundle(url: fresh)?.bundleIdentifier == id,
              run("/usr/bin/codesign", "--verify", "--deep", fresh.path) else { return booBroken }
        return (try? files.replaceItemAt(app, withItemAt: fresh)) != nil ? booUpdated : booStuck
    }

    private static func run(_ tool: String, _ arguments: String...) -> Bool {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: tool)
        process.arguments = arguments
        guard (try? process.run()) != nil else { return false }
        process.waitUntilExit()
        return process.terminationStatus == 0
    }

    /// The new one opens as soon as this one is gone.
    private func restart() {
        let process = Process()
        process.executableURL = URL(fileURLWithPath: "/bin/sh")
        process.arguments = ["-c", "while kill -0 \"$1\" 2>/dev/null; do sleep 0.2; done; open \"$2\" --args --updated", "sh",
                             String(ProcessInfo.processInfo.processIdentifier), Bundle.main.bundlePath]
        guard (try? process.run()) != nil else { return say(booStuck) }
        NSApp.terminate(nil)
    }
}
