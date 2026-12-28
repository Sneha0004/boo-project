import AppKit

/// The line to the server: a WebSocket that comes back by itself. Counterpart of link.cpp and post.cpp.
/// Understands nothing of what goes over it. Everything here happens on the main thread.
final class Mail: NSObject, URLSessionWebSocketDelegate {
    static let shared = Mail()
    /// Something arrived, or the connection changed.
    var onNews: () -> Void = {}

    private lazy var session: URLSession = {
        let setup = URLSessionConfiguration.ephemeral
        setup.timeoutIntervalForRequest = 7 * 24 * 3600       // silence on an open line is normal; see `ask`
        return URLSession(configuration: setup, delegate: self, delegateQueue: .main)
    }()
    private var line: URLSessionWebSocketTask?
    private var isOpen = false, isAsking = false, wasReplaced = false
    private var delay = 0.0
    private var alarm: Timer?                                 // whatever is due next: asking, giving up or trying again

    // MARK: Keeping it

    // Only this user can read the file. The Keychain would ask for permission again after every update.
    private var file: URL? {
        guard let support = FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask).first else { return nil }
        return support.appendingPathComponent("Boo", isDirectory: true).appendingPathComponent("messages.json")
    }

    func save() {
        guard let file, let json = String(cString: boo_mail_saved()).data(using: .utf8) else { return }
        let files = FileManager.default, fresh = file.appendingPathExtension("new")
        try? files.createDirectory(at: file.deletingLastPathComponent(), withIntermediateDirectories: true, attributes: [.posixPermissions: 0o700])
        try? files.removeItem(at: fresh)
        guard files.createFile(atPath: fresh.path, contents: json, attributes: [.posixPermissions: 0o600]) else { return }
        if rename(fresh.path, file.path) != 0 { try? files.removeItem(at: fresh) }
    }

    /// Call once, after boo_start.
    func start() {
        if let file, let json = try? String(contentsOf: file, encoding: .utf8) { boo_mail_restore(json) }
        if String(cString: boo_mail_device()).isEmpty { boo_mail_set_device(Mail.newId()) }
        connect()
    }

    static func newId() -> String { UUID().uuidString.replacingOccurrences(of: "-", with: "").lowercased() }

    // MARK: What the app asks for

    func send(_ text: String) { boo_mail_send(Mail.newId(), text) }

    /// An empty code means nobody. False if it isn't a pairing code.
    func pair(_ code: String) -> Bool {
        let before = String(cString: boo_mail_code())
        guard boo_mail_pair(code) else { return false }
        if String(cString: boo_mail_code()) != before { delay = 0; connect() }
        return true
    }

    func transmit(_ json: String) {
        guard isOpen, let line else { return }
        line.send(.string(json)) { [weak self] error in
            if error != nil { DispatchQueue.main.async { self?.ended(line) } }
        }
    }

    /// The computer woke up: is the line still alive?
    func check() {
        if isOpen { ask() } else if boo_mail_pairing().valid { connect() }
    }

    // MARK: The line

    private func connect() {
        alarm?.invalidate()
        let old = line
        line = nil                                            // first, so its end is no news
        old?.cancel(with: .goingAway, reason: nil)
        isOpen = false
        isAsking = false
        wasReplaced = false

        let pairing = boo_mail_pairing()
        guard pairing.valid, let host = pairing.host, let key = pairing.key else { return tell(booAlone) }
        var address = URLComponents()
        address.scheme = pairing.secure ? "wss" : "ws"
        address.host = String(cString: host)
        if pairing.port != (pairing.secure ? 443 : 80) { address.port = Int(pairing.port) }
        address.path = "/v1/connect"
        guard let url = address.url else { return tell(booAlone) }
        var request = URLRequest(url: url)
        request.setValue("Bearer " + String(cString: key), forHTTPHeaderField: "Authorization")
        request.setValue(String(cString: boo_mail_device()), forHTTPHeaderField: "X-Boo-Device")
        let new = session.webSocketTask(with: request)
        new.maximumMessageSize = 4 << 20
        line = new
        tell(booConnecting)
        new.resume()
        wake(after: 40) { [weak self] in self?.ended(new) }
    }

    private func tell(_ state: Int) {
        boo_mail_state(Int32(state))
        onNews()
    }

    private func wake(after seconds: Double, _ what: @escaping () -> Void) {
        alarm?.invalidate()
        let timer = Timer(timeInterval: seconds, repeats: false) { _ in what() }
        timer.tolerance = seconds / 10
        RunLoop.main.add(timer, forMode: .common)
        alarm = timer
    }

    private func listen(to task: URLSessionWebSocketTask) {
        task.receive { [weak self] result in
            DispatchQueue.main.async {
                guard let self, self.line === task else { return }
                guard case .success(let message) = result else { return self.ended(task) }
                self.heard()
                if case .string(let text) = message, text != "pong" {
                    boo_mail_received(text)
                    self.onNews()
                }
                self.listen(to: task)
            }
        }
    }

    private func heard() {
        isAsking = false
        wake(after: 50) { [weak self] in self?.ask() }
    }

    /// Still there? The server answers "pong" without waking up.
    private func ask() {
        guard isOpen, !isAsking, let line else { return }
        isAsking = true
        transmit("ping")
        wake(after: 20) { [weak self] in self?.ended(line) }
    }

    /// Lost, refused or never made. Tries again by itself, ever less often.
    private func ended(_ task: URLSessionWebSocketTask) {
        guard line === task else { return }
        let worked = isOpen, refused = (task.response as? HTTPURLResponse)?.statusCode == 401
        line = nil
        isOpen = false
        isAsking = false
        task.cancel()
        delay = refused || wasReplaced ? 300 : worked || delay == 0 ? 2 : min(delay * 2, 300)
        tell(refused ? booRefused : booConnecting)
        wake(after: delay * Double.random(in: 1 ... 1.25)) { [weak self] in self?.connect() }     // so two computers don't retry in step
    }

    // MARK: What the system tells us

    func urlSession(_ session: URLSession, webSocketTask: URLSessionWebSocketTask, didOpenWithProtocol protocol: String?) {
        guard line === webSocketTask else { return }
        isOpen = true
        delay = 0
        tell(booOnline)
        heard()
        listen(to: webSocketTask)
    }

    func urlSession(_ session: URLSession, webSocketTask: URLSessionWebSocketTask, didCloseWith closeCode: URLSessionWebSocketTask.CloseCode, reason: Data?) {
        if line === webSocketTask { wasReplaced = closeCode.rawValue == 4000 }
        ended(webSocketTask)
    }

    func urlSession(_ session: URLSession, task: URLSessionTask, didCompleteWithError error: Error?) {
        if let task = task as? URLSessionWebSocketTask { ended(task) }
    }

    /// The key must not follow a redirect to somewhere else.
    func urlSession(_ session: URLSession, task: URLSessionTask, willPerformHTTPRedirection response: HTTPURLResponse,
                    newRequest request: URLRequest, completionHandler: @escaping (URLRequest?) -> Void) {
        completionHandler(nil)
    }
}
