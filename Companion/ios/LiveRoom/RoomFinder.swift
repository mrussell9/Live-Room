import Foundation

struct FoundRoom: Identifiable {
    let id: String
    let name: String
    let locked: Bool
    let service: NetService
}

/// Finds Live Room on the local network and turns a found room into the address of its page.
final class RoomFinder: NSObject, ObservableObject, NetServiceBrowserDelegate, NetServiceDelegate {
    @Published var rooms: [FoundRoom] = []
    private let browser = NetServiceBrowser()
    private var services: [NetService] = []
    private var whenResolved: [ObjectIdentifier: (URL) -> Void] = [:]

    func start() {
        browser.delegate = self
        browser.searchForServices(ofType: "_liveroom._tcp.", inDomain: "local.")
    }

    func stop() { browser.stop(); services = []; rooms = [] }

    func open(_ room: FoundRoom, then: @escaping (URL) -> Void) {
        whenResolved[ObjectIdentifier(room.service)] = then
        room.service.delegate = self
        room.service.resolve(withTimeout: 5)
    }

    /// "192.168.1.20:8750", "mac.local" or a whole http address, as someone would type it.
    static func url(typed: String) -> URL? {
        var text = typed.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !text.isEmpty else { return nil }
        if !text.lowercased().hasPrefix("http://") && !text.lowercased().hasPrefix("https://") { text = "http://" + text }
        guard var parts = URLComponents(string: text), let host = parts.host, !host.isEmpty else { return nil }
        if parts.port == nil { parts.port = 8750 }
        if parts.path.isEmpty { parts.path = "/" }
        return parts.url
    }

    private func publish() {
        rooms = services.map { service in
            let text = service.txtRecordData().map { NetService.dictionary(fromTXTRecord: $0) } ?? [:]
            let locked = text["locked"].flatMap { String(data: $0, encoding: .utf8) } == "1"
            return FoundRoom(id: service.name, name: service.name, locked: locked, service: service)
        }
    }

    func netServiceBrowser(_ browser: NetServiceBrowser, didFind service: NetService, moreComing: Bool) {
        services.append(service)
        service.delegate = self
        service.startMonitoring()
        if !moreComing { publish() }
    }

    func netServiceBrowser(_ browser: NetServiceBrowser, didRemove service: NetService, moreComing: Bool) {
        services.removeAll { $0 == service }
        if !moreComing { publish() }
    }

    func netService(_ sender: NetService, didUpdateTXTRecord data: Data) { publish() }

    func netServiceDidResolveAddress(_ sender: NetService) {
        guard let host = sender.hostName, sender.port > 0,
              let then = whenResolved.removeValue(forKey: ObjectIdentifier(sender)) else { return }
        let name = host.hasSuffix(".") ? String(host.dropLast()) : host
        if let url = URL(string: "http://\(name):\(sender.port)/") { then(url) }
    }

    func netService(_ sender: NetService, didNotResolve errorDict: [String: NSNumber]) {
        whenResolved.removeValue(forKey: ObjectIdentifier(sender))
    }
}
