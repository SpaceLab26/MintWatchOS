import Foundation
import CoreBluetooth

/// Finds the watch, keeps a pending connection so iOS reconnects whenever it
/// comes back in range (also in the background), and syncs on every connect.
final class WatchLink: NSObject, ObservableObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    static let service = CBUUID(string: "4D494E54-0001-4A8B-9C3E-574154434831")
    static let rxUUID = CBUUID(string: "4D494E54-0002-4A8B-9C3E-574154434831")
    static let txUUID = CBUUID(string: "4D494E54-0003-4A8B-9C3E-574154434831")
    private static let savedKey = "mint.peripheral"

    @Published var status = "Starting…"
    @Published var connected = false
    @Published var watchName: String?
    @Published var battery: Int?
    @Published var charging = false
    @Published var lastSync: Date?
    @Published var weather: WeatherService.Summary?
    @Published var lastError: String?

    let weatherService = WeatherService()
    private var central: CBCentralManager!
    private var peripheral: CBPeripheral?
    private var rx: CBCharacteristic?
    private var timer: Timer?

    override init() {
        super.init()
        central = CBCentralManager(delegate: self, queue: .main,
                                   options: [CBCentralManagerOptionRestoreIdentifierKey: "mintwatch.central"])
        weatherService.requestPermission()
        // Periodic refresh while the app is running
        timer = Timer.scheduledTimer(withTimeInterval: 30 * 60, repeats: true) { [weak self] _ in
            guard let self, self.connected else { return }
            Task { await self.sync() }
        }
    }

    // MARK: Public actions

    func syncNow() { Task { await sync() } }

    func findWatch() { send(["find": 1]) }

    func forget() {
        UserDefaults.standard.removeObject(forKey: Self.savedKey)
        if let p = peripheral { central.cancelPeripheralConnection(p) }
        peripheral = nil
        rx = nil
        connected = false
        watchName = nil
        scan()
    }

    // MARK: Central

    func centralManagerDidUpdateState(_ c: CBCentralManager) {
        guard c.state == .poweredOn else {
            status = c.state == .unauthorized ? "Bluetooth permission needed" : "Bluetooth is off"
            return
        }
        if let p = peripheral {
            connect(p)
        } else if let s = UserDefaults.standard.string(forKey: Self.savedKey), let id = UUID(uuidString: s),
                  let p = c.retrievePeripherals(withIdentifiers: [id]).first {
            connect(p)
        } else {
            scan()
        }
    }

    func centralManager(_ c: CBCentralManager, willRestoreState dict: [String: Any]) {
        if let p = (dict[CBCentralManagerRestoredStatePeripheralsKey] as? [CBPeripheral])?.first {
            peripheral = p
            p.delegate = self
        }
    }

    private func scan() {
        status = "Looking for your watch…"
        central.scanForPeripherals(withServices: [Self.service])
    }

    private func connect(_ p: CBPeripheral) {
        peripheral = p
        p.delegate = self
        if p.state == .connected {
            centralManager(central, didConnect: p)
        } else {
            status = "Waiting for watch…"
            central.connect(p)   // never times out: iOS connects when the watch is in range
        }
    }

    func centralManager(_ c: CBCentralManager, didDiscover p: CBPeripheral,
                        advertisementData: [String: Any], rssi: NSNumber) {
        c.stopScan()
        connect(p)
    }

    func centralManager(_ c: CBCentralManager, didConnect p: CBPeripheral) {
        UserDefaults.standard.set(p.identifier.uuidString, forKey: Self.savedKey)
        connected = true
        watchName = p.name
        status = "Connected"
        p.discoverServices([Self.service])
    }

    func centralManager(_ c: CBCentralManager, didDisconnectPeripheral p: CBPeripheral, error: Error?) {
        connected = false
        rx = nil
        status = "Waiting for watch…"
        c.connect(p)
    }

    func centralManager(_ c: CBCentralManager, didFailToConnect p: CBPeripheral, error: Error?) {
        c.connect(p)
    }

    // MARK: Peripheral

    func peripheral(_ p: CBPeripheral, didDiscoverServices error: Error?) {
        guard let svc = p.services?.first(where: { $0.uuid == Self.service }) else { return }
        p.discoverCharacteristics([Self.rxUUID, Self.txUUID], for: svc)
    }

    func peripheral(_ p: CBPeripheral, didDiscoverCharacteristicsFor svc: CBService, error: Error?) {
        for ch in svc.characteristics ?? [] {
            if ch.uuid == Self.rxUUID { rx = ch }
            if ch.uuid == Self.txUUID {
                p.setNotifyValue(true, for: ch)
                p.readValue(for: ch)
            }
        }
        if rx != nil { Task { await sync() } }
    }

    private struct WatchStatus: Decodable { let bat: Int; let chg: Bool }

    func peripheral(_ p: CBPeripheral, didUpdateValueFor ch: CBCharacteristic, error: Error?) {
        guard ch.uuid == Self.txUUID, let data = ch.value,
              let s = try? JSONDecoder().decode(WatchStatus.self, from: data) else { return }
        battery = s.bat >= 0 ? s.bat : nil
        charging = s.chg
    }

    // MARK: Sync

    private func send(_ obj: [String: Any]) {
        guard let p = peripheral, let rx, let data = try? JSONSerialization.data(withJSONObject: obj) else { return }
        p.writeValue(data, for: rx, type: .withResponse)   // long writes up to 512 bytes
    }

    @MainActor
    func sync() async {
        guard rx != nil else { return }
        let now = Date()
        send(["t": Int(now.timeIntervalSince1970), "tz": TimeZone.current.secondsFromGMT(for: now)])
        do {
            let (payload, summary) = try await weatherService.fetch()
            send(payload)
            weather = summary
            lastError = nil
        } catch {
            lastError = "Weather: \(error.localizedDescription)"
        }
        lastSync = Date()
    }
}
