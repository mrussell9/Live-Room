// Prints every MIDI message arriving from every connected device, for N seconds (default 600).
// It only listens (other apps keep receiving the same messages). Build: swiftc -O Tests/midi_listen.swift -o /tmp/midi_listen
import CoreMIDI
import Foundation

setvbuf(stdout, nil, _IOLBF, 0)
let seconds = CommandLine.arguments.count > 1 ? Double(CommandLine.arguments[1]) ?? 600 : 600
var client = MIDIClientRef(), port = MIDIPortRef()
MIDIClientCreateWithBlock("Live Room listen" as CFString, &client, nil)
let start = Date()

func name(_ source: MIDIEndpointRef) -> String {
    var text: Unmanaged<CFString>?
    MIDIObjectGetStringProperty(source, kMIDIPropertyDisplayName, &text)
    return (text?.takeRetainedValue() as String?) ?? "?"
}

MIDIInputPortCreateWithBlock(client, "in" as CFString, &port) { list, ref in
    let from = ref.map { Unmanaged<NSString>.fromOpaque($0).takeUnretainedValue() as String } ?? "?"
    var packet = list.pointee.packet
    for _ in 0 ..< list.pointee.numPackets {
        let bytes = withUnsafeBytes(of: packet.data) { Array($0.prefix(Int(packet.length))) }
        var i = 0
        while i < bytes.count {
            let s = bytes[i]
            if s >= 0xF8 { i += 1; continue }                       // clock, active sensing
            let n = (s & 0xF0) == 0xC0 || (s & 0xF0) == 0xD0 ? 2 : 3
            guard i + n <= bytes.count else { break }
            let d1 = Int(bytes[i + 1]), d2 = n > 2 ? Int(bytes[i + 2]) : 0, ch = Int(s & 0x0F) + 1
            let kind: String
            switch s & 0xF0 {
            case 0x90: kind = d2 > 0 ? "note on   \(d1) vel \(d2)" : "note off  \(d1) (on, vel 0)"
            case 0x80: kind = "note off  \(d1) vel \(d2)"
            case 0xA0: kind = "POLY AFTERTOUCH note \(d1) value \(d2)"
            case 0xB0: kind = "controller \(d1) value \(d2)"
            case 0xD0: kind = "CHANNEL PRESSURE \(d1)"
            case 0xE0: kind = "pitch bend \(d1 | (d2 << 7))"
            case 0xC0: kind = "program \(d1)"
            default: kind = String(format: "status %02X %d %d", s, d1, d2)
            }
            print(String(format: "%7.3f  %@  ch%d  %@", Date().timeIntervalSince(start), from, ch, kind))
            i += n
        }
        packet = MIDIPacketNext(&packet).pointee
    }
}

for k in 0 ..< MIDIGetNumberOfSources() {
    let source = MIDIGetSource(k)
    let label = name(source) as NSString
    MIDIPortConnectSource(port, source, Unmanaged.passRetained(label).toOpaque())
    print("listening to \(label)")
}
RunLoop.current.run(until: Date().addingTimeInterval(seconds))
