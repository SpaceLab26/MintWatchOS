import Foundation
import CoreLocation

/// Current conditions + 4-day outlook from Open-Meteo (free, no API key),
/// packed into the compact JSON the watch expects.
final class WeatherService: NSObject, CLLocationManagerDelegate {
    private let manager = CLLocationManager()
    private var pending: CheckedContinuation<CLLocation, Error>?
    private let defaults = UserDefaults.standard

    override init() {
        super.init()
        manager.delegate = self
        manager.desiredAccuracy = kCLLocationAccuracyKilometer
    }

    func requestPermission() {
        if manager.authorizationStatus == .notDetermined {
            manager.requestWhenInUseAuthorization()
        }
    }

    var useFahrenheit: Bool {
        get { defaults.object(forKey: "mint.unitF") as? Bool ?? (Locale.current.measurementSystem == .us) }
        set { defaults.set(newValue, forKey: "mint.unitF") }
    }

    // MARK: Location (falls back to the last known spot, e.g. when syncing in the background)

    private var cachedLocation: CLLocation? {
        guard defaults.object(forKey: "mint.lat") != nil else { return nil }
        return CLLocation(latitude: defaults.double(forKey: "mint.lat"), longitude: defaults.double(forKey: "mint.lon"))
    }

    private func currentLocation() async throws -> CLLocation {
        let status = manager.authorizationStatus
        guard status == .authorizedWhenInUse || status == .authorizedAlways, pending == nil else {
            if let c = cachedLocation { return c }
            throw URLError(.cannotFindHost)
        }
        do {
            let loc = try await withCheckedThrowingContinuation { (c: CheckedContinuation<CLLocation, Error>) in
                pending = c
                manager.requestLocation()
            }
            defaults.set(loc.coordinate.latitude, forKey: "mint.lat")
            defaults.set(loc.coordinate.longitude, forKey: "mint.lon")
            return loc
        } catch {
            if let c = cachedLocation { return c }
            throw error
        }
    }

    func locationManager(_ manager: CLLocationManager, didUpdateLocations locations: [CLLocation]) {
        guard let loc = locations.last else { return }
        pending?.resume(returning: loc)
        pending = nil
    }

    func locationManager(_ manager: CLLocationManager, didFailWithError error: Error) {
        pending?.resume(throwing: error)
        pending = nil
    }

    private func cityName(for loc: CLLocation) async -> String {
        if let p = try? await CLGeocoder().reverseGeocodeLocation(loc).first,
           let name = p.locality ?? p.subAdministrativeArea ?? p.administrativeArea {
            defaults.set(name, forKey: "mint.city")
            return name
        }
        return defaults.string(forKey: "mint.city") ?? "Here"
    }

    // MARK: Open-Meteo

    private struct Response: Decodable {
        struct Current: Decodable {
            let temperature_2m: Double
            let relative_humidity_2m: Double
            let weather_code: Int
            let wind_speed_10m: Double
            let is_day: Int
        }
        struct Daily: Decodable {
            let weather_code: [Int]
            let temperature_2m_max: [Double]
            let temperature_2m_min: [Double]
        }
        let current: Current
        let daily: Daily
    }

    struct Summary {
        let city: String
        let temp: Int
        let code: Int
        let high: Int
        let low: Int
        let unit: String
    }

    /// Returns the watch payload ({"w": {...}}) and a summary for the UI.
    func fetch() async throws -> ([String: Any], Summary) {
        let loc = try await currentLocation()
        let f = useFahrenheit
        var c = URLComponents(string: "https://api.open-meteo.com/v1/forecast")!
        c.queryItems = [
            .init(name: "latitude", value: String(loc.coordinate.latitude)),
            .init(name: "longitude", value: String(loc.coordinate.longitude)),
            .init(name: "current", value: "temperature_2m,relative_humidity_2m,weather_code,wind_speed_10m,is_day"),
            .init(name: "daily", value: "weather_code,temperature_2m_max,temperature_2m_min"),
            .init(name: "forecast_days", value: "5"),
            .init(name: "timezone", value: "auto"),
            .init(name: "temperature_unit", value: f ? "fahrenheit" : "celsius"),
            .init(name: "wind_speed_unit", value: f ? "mph" : "kmh"),
        ]
        let (data, _) = try await URLSession.shared.data(from: c.url!)
        let r = try JSONDecoder().decode(Response.self, from: data)
        let city = await cityName(for: loc)
        let d = r.daily
        let days = min(d.weather_code.count, 5)
        let outlook: [[Int]] = (1..<max(days, 1)).map {
            [d.weather_code[$0], Int(d.temperature_2m_max[$0].rounded()), Int(d.temperature_2m_min[$0].rounded())]
        }
        let w: [String: Any] = [
            "c": String(city.prefix(30)),
            "t": Int(r.current.temperature_2m.rounded()),
            "h": Int((d.temperature_2m_max.first ?? r.current.temperature_2m).rounded()),
            "l": Int((d.temperature_2m_min.first ?? r.current.temperature_2m).rounded()),
            "k": r.current.weather_code,
            "d": r.current.is_day,
            "hu": Int(r.current.relative_humidity_2m.rounded()),
            "ws": Int(r.current.wind_speed_10m.rounded()),
            "u": f ? "F" : "C",
            "wu": f ? "mph" : "km/h",
            "f": outlook,
        ]
        let s = Summary(city: city, temp: w["t"] as! Int, code: r.current.weather_code,
                        high: w["h"] as! Int, low: w["l"] as! Int, unit: f ? "F" : "C")
        return (["w": w], s)
    }
}
