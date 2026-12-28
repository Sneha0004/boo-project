import AppKit

/// What the shared code asks the Mac for. See Core/boo.h.
enum Host {
    private static var ticket: Int32 = 0
    private static var targets: [NudgeTarget] = []
    private static var letters: UnsafeMutablePointer<UInt32>?
    private static var time: UnsafeMutablePointer<CChar>?

    static let calls = BooHost(
        screens: { out, room in
            let all = NSScreen.screens.prefix(Int(room))
            for (i, screen) in all.enumerated() { out?[i] = BooScreen(frame: Host.rect(screen.frame), visible: Host.rect(screen.visibleFrame)) }
            return Int32(all.count)
        },
        look: { ticket in
            Surroundings.look { found in
                Host.ticket = ticket
                Host.targets = found
                let spots = found.map { BooSpot(x: $0.contact.x, y: $0.contact.y, direction: $0.direction) }
                spots.withUnsafeBufferPointer { boo_found(ticket, $0.baseAddress, Int32($0.count)) }
            }
        },
        stillThere: { ticket, index in
            ticket == Host.ticket && Host.targets.indices.contains(Int(index)) && Host.targets[Int(index)].stillThere()
        },
        letters: { text, widest, tallest, k, colour, w, h in
            guard let text, let w, let h else { return nil }
            return Host.draw(String(cString: text), widest: CGFloat(widest), tallest: CGFloat(tallest), size: CGFloat(8 * k), colour, w, h)
        },
        clock: { milliseconds in
            let date = Date(timeIntervalSince1970: milliseconds / 1000), format = DateFormatter()
            format.setLocalizedDateFormatFromTemplate(Calendar.current.isDateInToday(date) ? "jmm" : "dMMMjmm")
            free(Host.time)
            Host.time = strdup(format.string(from: date))
            return UnsafePointer(Host.time)
        },
        transmit: { json in if let json { Mail.shared.transmit(String(cString: json)) } },
        keepMail: { Mail.shared.save() })

    static func rect(_ r: CGRect) -> BooRect { BooRect(x: r.minX, y: r.minY, w: r.width, h: r.height) }

    /// The Mac's own letters, with emoji in colour, for everything Boo's pixel font lacks.
    private static func draw(_ text: String, widest: CGFloat, tallest: CGFloat, size: CGFloat, _ colour: UInt32,
                             _ w: UnsafeMutablePointer<Int32>, _ h: UnsafeMutablePointer<Int32>) -> UnsafePointer<UInt32>? {
        func part(_ shift: UInt32) -> CGFloat { CGFloat((colour >> shift) & 255) / 255 }
        let ink = NSColor(srgbRed: part(16), green: part(8), blue: part(0), alpha: 1)
        let words = NSAttributedString(string: text, attributes: [.font: NSFont.systemFont(ofSize: size), .foregroundColor: ink])
        let how: NSString.DrawingOptions = [.usesLineFragmentOrigin, .usesFontLeading, .truncatesLastVisibleLine]
        let needed = words.boundingRect(with: CGSize(width: widest, height: tallest), options: how)
        let width = Int(min(max(needed.maxX.rounded(.up) + 1, 1), widest)), height = Int(min(max(needed.height.rounded(.up), 1), tallest))

        letters?.deallocate()
        let pixels = UnsafeMutablePointer<UInt32>.allocate(capacity: width * height)
        pixels.initialize(repeating: 0, count: width * height)
        letters = pixels
        guard let space = CGColorSpace(name: CGColorSpace.sRGB),
              let ctx = CGContext(data: pixels, width: width, height: height, bitsPerComponent: 8, bytesPerRow: width * 4, space: space,
                                  bitmapInfo: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue) else { return nil }
        NSGraphicsContext.saveGraphicsState()
        NSGraphicsContext.current = NSGraphicsContext(cgContext: ctx, flipped: false)
        words.draw(with: CGRect(x: 0, y: 0, width: width, height: height), options: how)
        NSGraphicsContext.restoreGraphicsState()
        w.pointee = Int32(width)
        h.pointee = Int32(height)
        return UnsafePointer(pixels)
    }
}
