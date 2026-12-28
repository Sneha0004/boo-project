import ServiceManagement

/// Names of the saved settings. The menu and the settings box are drawn by the shared code, which also makes the
/// changes; the app then saves them here.
enum Setting {
    static let scale = "scale", follows = "follows", wanders = "wanders"
    static let sleepAfter = "sleepAfterMinutes"      // 0 = never
    static let nap = "napMinutes"                    // naps last between this and twice this; 0 = until woken
    static let seeThrough = "sleepSeeThrough"        // 0...0.8
    static let sideArea = "sideArea"                 // share of the screen width, each side
    static let weight = "weight"                     // 1 = as light as it first was
    static let hidesInFullScreen = "hidesInFullScreen"
    static let cobwebs = "cobwebs", nudges = "nudges"
    static let dialogStyle = "dialogStyle"           // "bubble" or "bat"
    static let outfit = ["neck", "eyes", "head"]     // the accessory worn there

    static let defaults: [String: Any] = [
        scale: 3, follows: false, wanders: true, sideArea: 0.15, weight: 1.25, hidesInFullScreen: true,
        sleepAfter: 5, nap: 5, seeThrough: 0.3, cobwebs: true, nudges: true,
        dialogStyle: "bubble",
    ]
}

enum OpenAtLogin {
    static var isOn: Bool { SMAppService.mainApp.status == .enabled }
    /// Says what went wrong, if anything.
    static func set(_ on: Bool) -> String? {
        do {
            if on { try SMAppService.mainApp.register() } else { try SMAppService.mainApp.unregister() }
            return nil
        } catch {
            return error.localizedDescription
        }
    }
}
