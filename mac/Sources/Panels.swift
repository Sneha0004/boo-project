import AppKit

/// Goes exactly where it is put. macOS would otherwise check it against the menu bar on every move.
final class FreePanel: NSPanel {
    /// Only the menu does, for the arrow keys, and the box to write in. Even then the app you were in stays the active one.
    var takesKeys = false
    override var canBecomeKey: Bool { takesKeys }
    override func constrainFrameRect(_ frame: NSRect, to screen: NSScreen?) -> NSRect { frame }

    init(showing content: NSView, level: NSWindow.Level = .floating) {
        super.init(contentRect: .zero, styleMask: [.borderless, .nonactivatingPanel], backing: .buffered, defer: false)
        isOpaque = false
        backgroundColor = .clear
        hasShadow = false
        self.level = level
        hidesOnDeactivate = false
        animationBehavior = .none
        isReleasedWhenClosed = false
        contentView = content
    }

    func place(_ new: CGRect) {
        if frame.size != new.size {
            setFrame(new, display: true)
        } else if frame.origin != new.origin {
            setFrameOrigin(new.origin)
        }
    }
}

/// Shows pixels from the shared code and leaves the scaling to the GPU.
class PixelView: NSView {
    override init(frame: NSRect) {
        super.init(frame: frame)
        wantsLayer = true
        layerContentsRedrawPolicy = .never
        layer?.magnificationFilter = .nearest
        layer?.contentsGravity = .resize
    }

    required init?(coder: NSCoder) { fatalError("not used") }

    func show(_ pixels: UnsafePointer<UInt32>, width: Int, height: Int) {
        CATransaction.begin()
        CATransaction.setDisableActions(true)
        layer?.contents = picture(pixels, width: width, height: height)
        CATransaction.commit()
    }
}

/// Premultiplied BGRA, top row first.
func picture(_ pixels: UnsafePointer<UInt32>, width: Int, height: Int) -> CGImage? {
    guard let provider = CGDataProvider(data: Data(bytes: pixels, count: width * height * 4) as CFData) else { return nil }
    return CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width * 4,
                   space: CGColorSpace(name: CGColorSpace.sRGB)!,
                   bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedFirst.rawValue | CGBitmapInfo.byteOrder32Little.rawValue),
                   provider: provider, decode: nil, shouldInterpolate: false, intent: .defaultIntent)
}

/// One of the menu's boxes.
final class BoxView: PixelView {
    var onMove: (CGPoint) -> Void = { _ in }        // points from the top left
    var onClick: (CGPoint) -> Void = { _ in }
    var onKey: (Int) -> Void = { _ in }
    var onPress: (CGPoint, NSEvent) -> Void = { _, _ in }
    var onDrag: (CGPoint) -> Void = { _ in }
    var isText: (CGPoint) -> Bool = { _ in false }  // for the pointer's shape

    override init(frame: NSRect) {
        super.init(frame: frame)
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.activeAlways, .mouseEnteredAndExited, .mouseMoved, .cursorUpdate, .inVisibleRect],
                                       owner: self))
    }

    required init?(coder: NSCoder) { fatalError("not used") }

    private func spot(_ event: NSEvent) -> CGPoint {
        let p = convert(event.locationInWindow, from: nil)
        return CGPoint(x: p.x, y: bounds.height - p.y)
    }

    override var acceptsFirstResponder: Bool { true }
    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }
    override func cursorUpdate(with event: NSEvent) { (isText(spot(event)) ? NSCursor.iBeam : NSCursor.pointingHand).set() }
    override func mouseMoved(with event: NSEvent) { cursorUpdate(with: event); onMove(spot(event)) }
    override func mouseExited(with event: NSEvent) { onMove(CGPoint(x: -1, y: -1)) }
    override func mouseDragged(with event: NSEvent) { onMove(spot(event)); onDrag(spot(event)) }
    override func mouseDown(with event: NSEvent) { onPress(spot(event), event) }
    override func mouseUp(with event: NSEvent) { onClick(spot(event)) }
    override func rightMouseDown(with event: NSEvent) {}
    override func rightMouseUp(with event: NSEvent) { onClick(spot(event)) }

    override func keyDown(with event: NSEvent) {
        switch event.keyCode {
        case 53: onKey(booKeyEscape)
        case 126: onKey(booKeyUp)
        case 125: onKey(booKeyDown)
        case 123: onKey(booKeyLeft)
        case 124: onKey(booKeyRight)
        case 36, 49, 76: onKey(booKeyEnter)         // return, space, enter
        case 48: onKey(booKeyTab)
        default: break
        }
    }
}

/// Sits exactly over the ghost's body and takes the mouse. Everywhere else the clicks go to
/// whatever is underneath, and macOS says when the pointer arrives, so nobody has to check.
final class TouchView: NSView {
    /// Called after anything the ghost should react to straight away.
    var onTouch: () -> Void = {}
    var onDrop: () -> Void = {}
    var onMenu: () -> Void = {}
    private var pressed: CGPoint?
    private var asksForMenu = false                 // control-click

    override init(frame: NSRect) {
        super.init(frame: frame)
        addTrackingArea(NSTrackingArea(rect: .zero, options: [.activeAlways, .mouseEnteredAndExited, .mouseMoved, .inVisibleRect],
                                       owner: self))
    }

    required init?(coder: NSCoder) { fatalError("not used") }

    override func acceptsFirstMouse(for event: NSEvent?) -> Bool { true }

    override func mouseEntered(with event: NSEvent) { onTouch() }
    override func mouseMoved(with event: NSEvent) { onTouch() }
    override func mouseExited(with event: NSEvent) { onTouch() }

    override func mouseDown(with event: NSEvent) {
        asksForMenu = event.modifierFlags.contains(.control)
        pressed = asksForMenu ? nil : NSEvent.mouseLocation
    }

    override func mouseDragged(with event: NSEvent) {
        guard let start = pressed, !boo_is_held() else { return }
        let now = NSEvent.mouseLocation
        if hypot(now.x - start.x, now.y - start.y) > 4 {
            boo_grab(start.x, start.y)
            onTouch()
        }
    }

    override func mouseUp(with event: NSEvent) {
        if asksForMenu { asksForMenu = false; return onMenu() }
        guard pressed != nil else { return }
        pressed = nil
        if boo_is_held() {
            boo_let_go()
            onDrop()
        } else {
            boo_click(Int32(event.clickCount))
        }
        onTouch()
    }

    override func rightMouseDown(with event: NSEvent) {}
    override func rightMouseUp(with event: NSEvent) { if pressed == nil { onMenu() } }
}
