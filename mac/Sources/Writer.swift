import AppKit

/// Writing a message or the pairing code in Boo's own box. The box is drawn by the shared code; this is the text field behind it,
/// which nobody sees. It does the typing, undo, copying, Hindi and emoji. Counterpart of writer.cpp.
final class Writer: NSTextView {
    var onChange: () -> Void = {}
    var onSend: (String) -> Void = { _ in }
    var onClose: () -> Void = {}
    var isPairing = false
    private(set) var anchor = 0, caret = 0
    private var isBlinkedOut = false
    private var blink: Timer?
    private var store: NSTextStorage?               // nothing else keeps it alive
    private static let most = 500

    static func make() -> Writer {
        // The older kind of layout: this field's own lines are never looked at.
        let storage = NSTextStorage(), layout = NSLayoutManager()
        let container = NSTextContainer(size: CGSize(width: CGFloat.greatestFiniteMagnitude, height: .greatestFiniteMagnitude))
        storage.addLayoutManager(layout)
        layout.addTextContainer(container)
        let field = Writer(frame: CGRect(x: 0, y: 0, width: 10, height: 18), textContainer: container)
        field.store = storage
        field.isRichText = false
        field.allowsUndo = true
        field.drawsBackground = false
        field.alphaValue = 0
        field.isAutomaticTextCompletionEnabled = false
        field.isAutomaticSpellingCorrectionEnabled = false
        field.isAutomaticTextReplacementEnabled = false
        field.isContinuousSpellCheckingEnabled = false
        field.isVerticallyResizable = false
        field.isHorizontallyResizable = false
        return field
    }

    /// The mouse goes to the box.
    override func hitTest(_ point: NSPoint) -> NSView? { nil }
    /// Nor does it scroll the box to where it thinks the text is.
    override func scrollRangeToVisible(_ range: NSRange) {}
    override func scrollToVisible(_ rect: NSRect) -> Bool { false }

    // MARK: What the box should show

    func tell() {
        string.withCString { boo_write_draft($0, Int32(anchor), Int32(caret), !isBlinkedOut && window?.isKeyWindow == true) }
    }

    /// The text cursor shows at once after every key, and then blinks.
    func awaken() {
        isBlinkedOut = false
        blink?.invalidate()
        let timer = Timer(timeInterval: 0.53, repeats: true) { [weak self] _ in
            guard let self else { return }
            isBlinkedOut.toggle()
            tell()
            onChange()
        }
        timer.tolerance = 0.05
        RunLoop.main.add(timer, forMode: .common)
        blink = timer
        tell()
        onChange()
    }

    func rest() {
        blink?.invalidate()
        blink = nil
    }

    override func didChangeText() {
        super.didChangeText()
        awaken()
    }

    /// AppKit doesn't say which end of a selection moved, but it's the one that isn't where it was.
    override func setSelectedRanges(_ ranges: [NSValue], affinity: NSSelectionAffinity, stillSelecting: Bool) {
        let old = selectedRange()
        super.setSelectedRanges(ranges, affinity: affinity, stillSelecting: stillSelecting)
        let new = selectedRange()
        if new.length > 0, new.upperBound == old.upperBound, new.location != old.location { anchor = new.upperBound; caret = new.location }
        else if new != old || new.length == 0 { anchor = new.location; caret = new.upperBound }
        if blink != nil { awaken() }
    }

    func select(_ from: Int, _ to: Int) {
        breakUndoCoalescing()
        setSelectedRange(NSRange(location: min(from, to), length: abs(from - to)))
        anchor = from
        caret = to
        if blink != nil { awaken() }
    }

    // MARK: Keys

    override func shouldChangeText(in range: NSRange, replacementString: String?) -> Bool {
        let length = (string as NSString).length - range.length + ((replacementString ?? "") as NSString).length
        return length <= max(Writer.most, (string as NSString).length) && super.shouldChangeText(in: range, replacementString: replacementString)
    }

    /// Pictures and styles have no place here.
    override func paste(_ sender: Any?) { pasteAsPlainText(sender) }

    override func insertText(_ text: Any, replacementRange: NSRange) {
        super.insertText(text, replacementRange: replacementRange)
        if text as? String == " " { breakUndoCoalescing() }         // undo goes back a word, not the whole message
    }

    override func keyDown(with event: NSEvent) {
        // Return sends. With Shift or Option it starts a new line. While a Hindi word is being put together it's the keyboard's.
        if !hasMarkedText(), event.keyCode == 36 || event.keyCode == 76 {
            let flags = event.modifierFlags
            return !isPairing && (flags.contains(.shift) || flags.contains(.option)) ? insertText("\n", replacementRange: selectedRange()) : submit()
        }
        super.keyDown(with: event)
    }

    /// Boo's panel doesn't make his app the active one, so his hidden Edit menu may not hear these.
    override func performKeyEquivalent(with event: NSEvent) -> Bool {
        let flags = event.modifierFlags.intersection([.command, .shift, .option, .control])
        switch (flags, event.charactersIgnoringModifiers?.lowercased() ?? "") {
        case ([.command], "v"): paste(nil)
        case ([.command], "c"): copy(nil)
        case ([.command], "x"): cut(nil)
        case ([.command], "a"): selectAll(nil)
        case ([.command], "z"): undoManager?.undo()
        case ([.command, .shift], "z"): undoManager?.redo()
        case ([.command], "w"): onClose()
        case ([.command, .control], " "): NSApp.orderFrontCharacterPalette(nil)
        default: return super.performKeyEquivalent(with: event)
        }
        return true
    }

    func submit() {
        let words = string.trimmingCharacters(in: .whitespacesAndNewlines)
        if !words.isEmpty || isPairing { onSend(words) }
    }

    override func cancelOperation(_ sender: Any?) { onClose() }

    // The keys that depend on where the lines end. The field does all others.
    private func go(_ place: Int32, selecting: Bool) { select(selecting ? anchor : Int(place), Int(place)) }
    override func moveUp(_ sender: Any?) { go(boo_write_beyond(Int32(caret), -1), selecting: false) }
    override func moveDown(_ sender: Any?) { go(boo_write_beyond(Int32(caret), 1), selecting: false) }
    override func moveUpAndModifySelection(_ sender: Any?) { go(boo_write_beyond(Int32(caret), -1), selecting: true) }
    override func moveDownAndModifySelection(_ sender: Any?) { go(boo_write_beyond(Int32(caret), 1), selecting: true) }
    override func moveToLeftEndOfLine(_ sender: Any?) { go(boo_write_edge(Int32(caret), false), selecting: false) }
    override func moveToRightEndOfLine(_ sender: Any?) { go(boo_write_edge(Int32(caret), true), selecting: false) }
    override func moveToLeftEndOfLineAndModifySelection(_ sender: Any?) { go(boo_write_edge(Int32(caret), false), selecting: true) }
    override func moveToRightEndOfLineAndModifySelection(_ sender: Any?) { go(boo_write_edge(Int32(caret), true), selecting: true) }

    /// Where the emoji panel and the keyboard's suggestions go: at the text cursor in the box.
    override func firstRect(forCharacterRange range: NSRange, actualRange: NSRangePointer?) -> NSRect {
        window?.convertToScreen(convert(bounds, to: nil)) ?? .zero
    }
}
