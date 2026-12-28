import SwiftUI

/// The small window with one field and one button, for pairing. Messages are written in `Writer`.
final class Prompt: ObservableObject {
    let title: String, note: String, button: String
    let mayBeEmpty: Bool
    let describe: () -> String
    /// Says what's wrong, or nothing when it's done and the window can close.
    let done: (String) -> String?
    @Published var text: String
    @Published var status: String
    @Published var problem: String?
    var isFinished = false                      // Return may reach both the field and the button

    init(title: String, note: String = "", button: String, start: String = "", mayBeEmpty: Bool = false,
         describe: @escaping () -> String, done: @escaping (String) -> String?) {
        self.title = title
        self.note = note
        self.button = button
        self.mayBeEmpty = mayBeEmpty
        self.describe = describe
        self.done = done
        text = start
        status = describe()
    }

    func refresh() { status = describe() }
}

struct PromptView: View {
    @ObservedObject var prompt: Prompt
    let close: () -> Void
    @FocusState private var isWriting: Bool

    init(prompt: Prompt, close: @escaping () -> Void) {
        self.prompt = prompt
        self.close = close
    }

    private var words: String { prompt.text.trimmingCharacters(in: .whitespacesAndNewlines) }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            if !prompt.note.isEmpty {
                Text(prompt.note).font(.caption).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
            }
            TextField("", text: $prompt.text)
                .textFieldStyle(.roundedBorder)
                .labelsHidden()
                .focused($isWriting)
                .onSubmit(submit)
                .onChange(of: prompt.text) { new in
                    prompt.problem = nil
                    if new.unicodeScalars.count > 500 { prompt.text = String(String.UnicodeScalarView(new.unicodeScalars.prefix(500))) }
                }
            HStack {
                Text(prompt.problem ?? prompt.status).font(.caption).foregroundStyle(prompt.problem == nil ? Color.secondary : Color.red)
                Spacer()
                Button(prompt.button, action: submit).keyboardShortcut(.defaultAction).disabled(words.isEmpty && !prompt.mayBeEmpty)
            }
        }
        .padding(16)
        .frame(width: 380)
        .fixedSize(horizontal: false, vertical: true)
        .onAppear { isWriting = true }
        .onExitCommand(perform: close)
    }

    private func submit() {
        guard !prompt.isFinished, !words.isEmpty || prompt.mayBeEmpty else { return }
        prompt.problem = prompt.done(words)
        guard prompt.problem == nil else { return }
        prompt.isFinished = true
        close()
    }
}
