import Darwin
import Foundation

/// Finding the tables in the local network, as the Qt app does it
/// (net/landiscovery.h there), so a Mac finds a Windows or Linux table and
/// the other way round.
///
/// A computer that looks for tables sends a UDP datagram to the broadcast
/// address of each of its networks, on NetMessages.discoveryPort:
///
///     cbcg-find <version>
///
/// and every host whose table waits for players answers it directly:
///
///     cbcg-table <version> <port> <open> <seats> <name>
///
/// Network.framework sends no broadcasts, so this is plain BSD sockets.
enum LanDiscovery {
    /// A table one of the hosts told about.
    struct Table: Equatable, Identifiable {
        var address: String
        var port: UInt16
        var name: String
        var open: Int
        var seats: Int
        /// The host runs the same version; only then can one join.
        var compatible: Bool

        var id: String { "\(address):\(port)" }
        var joinable: Bool { compatible && open > 0 }
    }

    static var query: String { "cbcg-find \(NetMessages.version)" }

    /// The version a query asks for, or nil for another datagram.
    static func decodeQuery(_ text: String) -> Int? {
        let words = NetMessages.words(text.trimmingCharacters(in: .whitespacesAndNewlines))
        guard words.count == 2, words[0] == "cbcg-find" else { return nil }
        return NetMessages.decodeNumber(words[1], 0, 1 << 30)
    }

    static func encodeTable(port: UInt16, open: Int, seats: Int, name: String) -> String {
        "cbcg-table \(NetMessages.version) \(port) \(open) \(seats) \(NetMessages.encodeName(name))"
    }

    /// A table from an answer; the address is the sender's.
    static func decodeTable(_ text: String, from address: String) -> Table? {
        let words = NetMessages.words(text.trimmingCharacters(in: .whitespacesAndNewlines))
        guard words.count == 6, words[0] == "cbcg-table",
              let version = NetMessages.decodeNumber(words[1], 0, 1 << 30),
              let port = NetMessages.decodeNumber(words[2], 1, 65535),
              let seats = NetMessages.decodeNumber(words[4], 0, 64),
              let open = NetMessages.decodeNumber(words[3], 0, seats) else { return nil }
        return Table(address: address, port: UInt16(port), name: NetMessages.decodeName(words[5]),
                     open: open, seats: seats, compatible: version == NetMessages.version)
    }

    /// The broadcast addresses of this Mac's networks, then the address for
    /// all networks and this Mac itself.
    static func broadcastAddresses() -> [String] {
        var addresses: [String] = []
        var list: UnsafeMutablePointer<ifaddrs>?
        if getifaddrs(&list) == 0, let first = list {
            defer { freeifaddrs(list) }
            for pointer in sequence(first: first, next: { $0.pointee.ifa_next }) {
                let entry = pointer.pointee
                let flags = Int32(entry.ifa_flags)
                guard let address = entry.ifa_addr, address.pointee.sa_family == UInt8(AF_INET),
                      flags & IFF_UP != 0, flags & IFF_RUNNING != 0, flags & IFF_BROADCAST != 0,
                      flags & IFF_LOOPBACK == 0, let broadcast = entry.ifa_dstaddr else { continue }
                let ipv4 = broadcast.withMemoryRebound(to: sockaddr_in.self, capacity: 1) { $0.pointee.sin_addr }
                let text = NetHost.text(of: ipv4)
                if !addresses.contains(text) {
                    addresses.append(text)
                }
            }
        }
        return addresses + ["255.255.255.255", "127.0.0.1"]
    }
}

/// A UDP socket on the main queue.
final class UDPSocket {
    /// A datagram and the address and port it came from.
    var onDatagram: ((String, String, UInt16) -> Void)?

    private let descriptor: Int32
    private var source: DispatchSourceRead?

    /// Binds to the port on every address; 0 takes any free port. `shared`
    /// lets several hosts on one computer answer on the same port.
    init?(port: UInt16, broadcast: Bool = false, shared: Bool = false) {
        descriptor = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP)
        guard descriptor >= 0 else { return nil }
        var on: Int32 = 1
        let size = socklen_t(MemoryLayout<Int32>.size)
        if broadcast {
            setsockopt(descriptor, SOL_SOCKET, SO_BROADCAST, &on, size)
        }
        if shared {
            setsockopt(descriptor, SOL_SOCKET, SO_REUSEADDR, &on, size)
            setsockopt(descriptor, SOL_SOCKET, SO_REUSEPORT, &on, size)
        }
        _ = fcntl(descriptor, F_SETFL, fcntl(descriptor, F_GETFL) | O_NONBLOCK)

        var address = sockaddr_in()
        address.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        address.sin_family = sa_family_t(AF_INET)
        address.sin_port = port.bigEndian
        address.sin_addr = in_addr(s_addr: INADDR_ANY)
        let bound = withUnsafePointer(to: &address) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                bind(descriptor, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
            }
        }
        guard bound == 0 else {
            Darwin.close(descriptor)
            return nil
        }

        let source = DispatchSource.makeReadSource(fileDescriptor: descriptor, queue: .main)
        let descriptor = descriptor
        source.setEventHandler { [weak self] in
            MainActor.assumeIsolated { self?.readAll() }
        }
        source.setCancelHandler {
            Darwin.close(descriptor)
        }
        source.resume()
        self.source = source
    }

    isolated deinit {
        close()
    }

    var port: UInt16 {
        var address = sockaddr_in()
        var length = socklen_t(MemoryLayout<sockaddr_in>.size)
        let found = withUnsafeMutablePointer(to: &address) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) { getsockname(descriptor, $0, &length) }
        }
        return found == 0 ? UInt16(bigEndian: address.sin_port) : 0
    }

    func send(_ text: String, to host: String, port: UInt16) {
        guard source != nil else { return }
        var address = sockaddr_in()
        address.sin_len = UInt8(MemoryLayout<sockaddr_in>.size)
        address.sin_family = sa_family_t(AF_INET)
        address.sin_port = port.bigEndian
        guard inet_pton(AF_INET, host, &address.sin_addr) == 1 else { return }
        let bytes = Array(text.utf8)
        _ = withUnsafePointer(to: &address) {
            $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                sendto(descriptor, bytes, bytes.count, 0, $0, socklen_t(MemoryLayout<sockaddr_in>.size))
            }
        }
    }

    func close() {
        source?.cancel()
        source = nil
    }

    private func readAll() {
        var buffer = [UInt8](repeating: 0, count: 512)
        while source != nil {
            var address = sockaddr_in()
            var length = socklen_t(MemoryLayout<sockaddr_in>.size)
            let count = withUnsafeMutablePointer(to: &address) {
                $0.withMemoryRebound(to: sockaddr.self, capacity: 1) {
                    recvfrom(descriptor, &buffer, buffer.count, 0, $0, &length)
                }
            }
            guard count > 0 else { return }
            let text = String(decoding: buffer[0..<count], as: UTF8.self)
            onDatagram?(text, NetHost.text(of: address.sin_addr), UInt16(bigEndian: address.sin_port))
        }
    }
}

/// Answers the finders for a host while its table waits for players.
final class LanBeacon {
    /// The name the finders see.
    var name: String

    private weak var host: NetHost?
    private var socket: UDPSocket?

    init(host: NetHost, name: String) {
        self.host = host
        self.name = name
    }

    /// Starts answering on the port; 0 takes any free port (for tests).
    @discardableResult
    func listen(port: UInt16 = NetMessages.discoveryPort) -> Bool {
        socket = UDPSocket(port: port, shared: true)
        socket?.onDatagram = { [weak self] text, address, port in
            self?.answer(text, address, port)
        }
        return socket != nil
    }

    var port: UInt16 { socket?.port ?? 0 }

    func close() {
        socket?.close()
        socket = nil
    }

    private func answer(_ text: String, _ address: String, _ port: UInt16) {
        guard LanDiscovery.decodeQuery(text) != nil, let host, host.isOpen, !host.isStarted else { return }
        let lobby = host.lobby
        let reply = LanDiscovery.encodeTable(port: host.port, open: lobby.filter(\.open).count,
                                             seats: lobby.count, name: name)
        socket?.send(reply, to: address, port: port)
    }
}

/// Looks for tables in the local network and keeps the list fresh.
@Observable
final class LanFinder {
    private(set) var tables: [LanDiscovery.Table] = []

    /// Where the queries go: the hosts' port, and the addresses instead of the
    /// broadcast addresses of this Mac's networks. For tests.
    @ObservationIgnored var discoveryPort = NetMessages.discoveryPort
    @ObservationIgnored var targets: [String] = []
    /// How often to ask, and how long a table that stopped answering stays.
    @ObservationIgnored var interval: Duration = .milliseconds(1500)
    @ObservationIgnored var keep: Duration = .seconds(5)

    @ObservationIgnored private var socket: UDPSocket?
    @ObservationIgnored private var task: Task<Void, Never>?
    @ObservationIgnored private var seen: [String: (table: LanDiscovery.Table, at: ContinuousClock.Instant)] = [:]

    var isRunning: Bool { task != nil }

    /// Asks now and then until stop(); the list empties on start.
    @discardableResult
    func start() -> Bool {
        stop()
        guard let socket = UDPSocket(port: 0, broadcast: true) else { return false }
        socket.onDatagram = { [weak self] text, address, _ in
            self?.heard(text, from: address)
        }
        self.socket = socket
        task = Task { [weak self] in
            while !Task.isCancelled {
                guard let interval = self?.tick() else { return }
                try? await Task.sleep(for: interval)
            }
        }
        return true
    }

    func stop() {
        task?.cancel()
        task = nil
        socket?.close()
        socket = nil
        seen = [:]
        if !tables.isEmpty {
            tables = []
        }
    }

    /// Asks again; how long until the next time.
    private func tick() -> Duration {
        forgetOld()
        ask()
        return interval
    }

    private func ask() {
        let targets = self.targets.isEmpty ? LanDiscovery.broadcastAddresses() : self.targets
        for target in targets {
            socket?.send(LanDiscovery.query, to: target, port: discoveryPort)
        }
    }

    private func heard(_ text: String, from address: String) {
        guard let table = LanDiscovery.decodeTable(text, from: address) else { return }
        let old = seen[table.id]?.table
        seen[table.id] = (table, .now)
        if old != table {
            publish()
        }
    }

    private func forgetOld() {
        let now = ContinuousClock.now
        let before = seen.count
        seen = seen.filter { now - $0.value.at <= keep }
        if seen.count != before {
            publish()
        }
    }

    private func publish() {
        let own = Set(NetHost.localAddresses())
        let all = seen.values.map(\.table)
        tables = all.filter { table in
            // A host on this Mac that also answered from a network address shows once.
            !(table.address.hasPrefix("127.")
              && all.contains { $0.port == table.port && own.contains($0.address) })
        }
        .sorted {
            if $0.joinable != $1.joinable {
                return $0.joinable
            }
            return $0.name.localizedStandardCompare($1.name) == .orderedAscending
        }
    }
}
