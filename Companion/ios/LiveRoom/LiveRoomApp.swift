import SwiftUI

/// The iPhone companion to Live Room: it finds the band's Mac on the Wi-Fi and shows the page that Mac serves.
/// Every screen the players use comes from the Mac, so the phone app never needs updating for new features.
@main
struct LiveRoomApp: App {
    @StateObject private var session = Session()

    var body: some Scene {
        WindowGroup {
            ZStack {
                Color(red: 0.082, green: 0.090, blue: 0.110).ignoresSafeArea()

                if let room = session.room {
                    RoomView(url: room, session: session).ignoresSafeArea(.container, edges: .bottom)
                } else {
                    RoomPicker(session: session)
                }
            }
            .preferredColorScheme(.dark)
            .onAppear { UIApplication.shared.isIdleTimerDisabled = true }   // it sits on a stand by the kit
        }
    }
}

/// Which room the phone is in. The last one is remembered and reopened.
final class Session: ObservableObject {
    @Published var room: URL? { didSet { UserDefaults.standard.set(room?.absoluteString, forKey: "room") } }
    @Published var trouble: String?

    init() {
        if let saved = UserDefaults.standard.string(forKey: "room") { room = URL(string: saved) }
    }

    func leave(because reason: String? = nil) {
        trouble = reason
        room = nil
    }
}
