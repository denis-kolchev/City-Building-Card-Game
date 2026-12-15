import Foundation
import Network

/// One TCP connection that carries lines of text (see NetMessages), on
/// Network.framework. It notices a peer that went silent: both sides send
/// "ping" every few seconds, and a connection that hears nothing for longer
/// closes. Everything happens on the main queue.
final class LineConnection {
    /// How often to ping and how long a silence closes the connection.
    static var pingInterval: Duration = .seconds(2)
    static var silenceLimit: Duration = .seconds(8)
    /// A line longer than this is not one of ours: the connection closes.
    private static let maxLine = 64 * 1024

    /// The connection is up; only for connections this Mac opened.
    var onReady: (() -> Void)?
    /// The connection could not be opened: why.
    var onFailed: ((String) -> Void)?
    var onLine: ((String) -> Void)?
    /// The peer closed the connection or went silent, or the network failed.
    var onClose: (() -> Void)?

    private let connection: NWConnection
    private var buffer = Data()
    private var isReady = false
    private(set) var isClosed = false
    private var heard = ContinuousClock.now
    private var pingTask: Task<Void, Never>?

    static func parameters() -> NWParameters {
        let tcp = NWProtocolTCP.Options()
        tcp.noDelay = true
        tcp.enableKeepalive = true
        let parameters = NWParameters(tls: nil, tcp: tcp)
        parameters.allowLocalEndpointReuse = true
        return parameters
    }

    /// Opens a connection to the host.
    convenience init(host: String, port: UInt16) {
        let endpoint = NWEndpoint.hostPort(host: NWEndpoint.Host(host),
                                           port: NWEndpoint.Port(rawValue: port) ?? .any)
        self.init(NWConnection(to: endpoint, using: Self.parameters()))
    }

    /// Takes a connection, as the listener hands it over.
    init(_ connection: NWConnection) {
        self.connection = connection
    }

    isolated deinit {
        connection.stateUpdateHandler = nil
        connection.cancel()
        pingTask?.cancel()
    }

    func start(connectTimeout: Duration = .seconds(8)) {
        connection.stateUpdateHandler = { [weak self] state in
            MainActor.assumeIsolated { self?.changed(state) }
        }
        connection.start(queue: .main)
        Task { [weak self] in
            try? await Task.sleep(for: connectTimeout)
            guard let self, !self.isReady, !self.isClosed else { return }
            self.fail(AppLanguage.localized("The host does not answer."))
        }
    }

    /// Sends one line; a newline is added.
    func send(_ line: String) {
        guard !isClosed else { return }
        connection.send(content: Data((line + "\n").utf8), completion: .contentProcessed { _ in })
    }

    /// Sends what is still queued, then closes; onClose does not come.
    func close() {
        guard !isClosed else { return }
        isClosed = true
        pingTask?.cancel()
        let connection = connection
        // This object lives until the last lines are out: cancelling the
        // connection when it goes would drop "refused" or "bye" on the way.
        connection.send(content: nil, contentContext: .finalMessage, isComplete: true,
                        completion: .contentProcessed { [self] _ in
                            withExtendedLifetime(self) { connection.cancel() }
                        })
        // A peer that never reads must not keep it open.
        DispatchQueue.main.asyncAfter(deadline: .now() + 5) { connection.cancel() }
    }

    /// Breaks the connection at once, as a failing network would: onClose comes.
    func abort() {
        guard !isClosed else { return }
        connection.forceCancel()
        finish()
    }

    private func changed(_ state: NWConnection.State) {
        switch state {
        case .ready:
            guard !isReady, !isClosed else { return }
            isReady = true
            heard = .now
            receive()
            startPinging()
            onReady?()
        case .waiting(let error):
            // Connection refused, no route: Network.framework would wait for a
            // better network, the player would rather know.
            if !isReady {
                fail(error.localizedDescription)
            }
        case .failed(let error):
            if isReady {
                finish()
            } else {
                fail(error.localizedDescription)
            }
        case .cancelled:
            if isReady {
                finish()
            }
        default:
            break
        }
    }

    private func fail(_ reason: String) {
        guard !isClosed else { return }
        isClosed = true
        connection.forceCancel()
        onFailed?(reason)
    }

    private func receive() {
        connection.receive(minimumIncompleteLength: 1, maximumLength: 65536) { [weak self] data, _, isComplete, error in
            MainActor.assumeIsolated {
                guard let self, !self.isClosed else { return }
                if let data, !data.isEmpty {
                    self.read(data)
                }
                if self.isClosed {
                    return
                }
                if isComplete || error != nil {
                    self.finish()
                } else {
                    self.receive()
                }
            }
        }
    }

    private func read(_ data: Data) {
        heard = .now
        buffer.append(data)
        while !isClosed, let end = buffer.firstIndex(of: UInt8(ascii: "\n")) {
            var line = buffer[buffer.startIndex..<end]
            buffer.removeSubrange(buffer.startIndex...end)
            if line.last == UInt8(ascii: "\r") {
                line = line.dropLast()
            }
            let text = String(decoding: line, as: UTF8.self)
            if !text.isEmpty, text != "ping" {
                onLine?(text)
            }
        }
        if buffer.count > Self.maxLine {
            abort()
        }
    }

    private func startPinging() {
        pingTask = Task { [weak self] in
            var ticked = ContinuousClock.now
            while !Task.isCancelled {
                try? await Task.sleep(for: Self.pingInterval)
                guard let self, !self.isClosed, !Task.isCancelled else { return }
                // This Mac itself stood still (App Nap, a busy main thread):
                // what the peer sent meanwhile is still unread, so the peer
                // gets a fresh chance.
                let now = ContinuousClock.now
                if now - ticked > Self.pingInterval * 2 {
                    self.heard = now
                }
                ticked = now
                if now - self.heard > Self.silenceLimit {
                    self.abort()
                    return
                }
                self.send("ping")
            }
        }
    }

    private func finish() {
        guard !isClosed else { return }
        isClosed = true
        pingTask?.cancel()
        connection.cancel()
        onClose?()
    }
}
