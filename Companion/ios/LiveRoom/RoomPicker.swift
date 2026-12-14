import SwiftUI

/// Rooms on this Wi-Fi (Live Room announces itself by Bonjour as _liveroom._tcp), and a way to type an address.
struct RoomPicker: View {
    @ObservedObject var session: Session
    @StateObject private var finder = RoomFinder()
    @State private var address = ""

    var body: some View {
        VStack(alignment: .leading, spacing: 18) {
            Text("LIVE ROOM").font(.system(size: 13, weight: .bold)).kerning(2.2).foregroundColor(.white)
            Text("Choose your room").font(.system(size: 28, weight: .bold)).foregroundColor(.white)

            if let trouble = session.trouble {
                Text(trouble).font(.callout).foregroundColor(Color(red: 0.90, green: 0.33, blue: 0.24))
            }

            if finder.rooms.isEmpty {
                HStack(spacing: 10) {
                    ProgressView()
                    Text("Looking for Live Room on this Wi-Fi…").foregroundColor(.gray)
                }
            }

            ForEach(finder.rooms) { room in
                Button { finder.open(room) { session.trouble = nil; session.room = $0 } } label: {
                    HStack {
                        VStack(alignment: .leading, spacing: 2) {
                            Text(room.name).font(.headline).foregroundColor(.white)
                            if room.locked { Text("Asks for a password").font(.footnote).foregroundColor(.gray) }
                        }
                        Spacer()
                        Image(systemName: "chevron.right").foregroundColor(.gray)
                    }
                    .padding(16)
                    .background(Color.white.opacity(0.07))
                    .clipShape(RoundedRectangle(cornerRadius: 14))
                }
            }

            Spacer()

            Text("Or type the address shown in Live Room's settings").font(.footnote).foregroundColor(.gray)
            HStack {
                TextField("192.168.1.20:8750", text: $address)
                    .keyboardType(.URL).textInputAutocapitalization(.never).autocorrectionDisabled()
                    .padding(12).background(Color.white.opacity(0.07)).clipShape(RoundedRectangle(cornerRadius: 10))
                    .foregroundColor(.white)
                    .submitLabel(.join).onSubmit { join() }
                Button("Join") { join() }.disabled(RoomFinder.url(typed: address) == nil)
            }
        }
        .padding(20)
        .onAppear { finder.start() }
        .onDisappear { finder.stop() }
    }

    private func join() {
        if let url = RoomFinder.url(typed: address) { session.trouble = nil; session.room = url }
    }
}
