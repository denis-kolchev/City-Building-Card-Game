import Foundation

/// The network game around the model, for the screens: the host's open table
/// or the form to join one, the tables found in the local network, and what
/// to tell the player when the connection ends during a game.
@Observable
final class NetPlay {
    enum Screen: Equatable {
        case none
        /// The host's table waits for players.
        case hosting
        /// The form to join a table.
        case joining
    }

    private(set) var screen: Screen = .none
    private(set) var host: NetHost?
    private(set) var client: NetClient?
    let finder = LanFinder()
    /// Why the game at the host ended for this Mac; shown once.
    var alert: String?

    @ObservationIgnored private let model: GameModel
    @ObservationIgnored private var beacon: LanBeacon?
    /// Keeps App Nap from slowing the connection down while the window is hidden.
    @ObservationIgnored private var activity: NSObjectProtocol?

    private static let portKey = "network.port"
    static let nameKey = "network.name"
    static let addressKey = "network.address"

    /// The port a host opens its table on; kept between runs, as in the Qt app.
    static var hostPort: UInt16 {
        let saved = UserDefaults.standard.integer(forKey: portKey)
        return (1...65535).contains(saved) ? UInt16(saved) : NetMessages.defaultPort
    }

    init(model: GameModel) {
        self.model = model
    }

    /// Opens the table for the seats; the error to show, or nil.
    func host(seats: [GameModel.Seat]) async -> String? {
        close()
        let host = NetHost(model: model)
        do {
            try await host.open(seats: seats, port: Self.hostPort)
        } catch {
            return AppLanguage.localized("Could not open the table on port \(Int(Self.hostPort)): \(error.localizedDescription)")
        }
        self.host = host
        // The others find the table without typing its address.
        let own = seats.first { !$0.remote && $0.bot == nil }?.name.trimmingCharacters(in: .whitespaces)
        let beacon = LanBeacon(host: host, name: own?.isEmpty == false ? own! : Host.current().localizedName ?? "Mac")
        beacon.listen()
        self.beacon = beacon
        model.onLeave = { [weak self] in self?.close() }
        keepAwake()
        screen = .hosting
        return nil
    }

    /// The form to join a table, with the tables found in the local network.
    func showJoin() {
        close()
        let client = NetClient(model: model)
        self.client = client
        model.onLeave = { [weak self] in self?.close() }
        keepAwake()
        screen = .joining
    }

    func join(address: String, port: UInt16, name: String) {
        let defaults = UserDefaults.standard
        defaults.set(name.trimmingCharacters(in: .whitespaces), forKey: Self.nameKey)
        defaults.set(address.trimmingCharacters(in: .whitespaces), forKey: Self.addressKey)
        client?.join(address: address, port: port, name: name)
    }

    /// The client's connection closed during the game.
    func clientChanged() {
        guard let client, client.status == .closed, model.isPlaying, model.role == .client else { return }
        alert = client.message
    }

    /// Closes the table or leaves it, and drops the network.
    func close() {
        beacon?.close()
        beacon = nil
        host?.close()
        host = nil
        client?.leave()
        client = nil
        finder.stop()
        if let activity {
            ProcessInfo.processInfo.endActivity(activity)
            self.activity = nil
        }
        screen = .none
    }

    private func keepAwake() {
        guard activity == nil else { return }
        activity = ProcessInfo.processInfo.beginActivity(options: [.userInitiatedAllowingIdleSystemSleep, .latencyCritical],
                                                         reason: "A network game")
    }
}
