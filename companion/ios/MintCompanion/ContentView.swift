import SwiftUI

extension Color {
    static let mint0 = Color(red: 0x5F / 255, green: 0xF5 / 255, blue: 0xB4 / 255)
    static let mintLight = Color(red: 0xD2 / 255, green: 0xFC / 255, blue: 0xEA / 255)
    static let mintDim = Color(red: 0x5E / 255, green: 0x9C / 255, blue: 0x84 / 255)
    static let mintSurface = Color(red: 0x0A / 255, green: 0x1F / 255, blue: 0x18 / 255)
}

struct ContentView: View {
    @EnvironmentObject var link: WatchLink
    @State private var unitF = UserDefaults.standard.object(forKey: "mint.unitF") as? Bool
        ?? (Locale.current.measurementSystem == .us)

    var body: some View {
        ScrollView {
            VStack(alignment: .leading, spacing: 14) {
                Text("MintWatch").font(.system(size: 36, weight: .light)).foregroundStyle(Color.mint0)
                    .padding(.top, 24)
                Text("Time & weather sync").foregroundStyle(Color.mintDim).padding(.bottom, 8)

                card {
                    HStack {
                        Circle().fill(link.connected ? Color.mint0 : Color.mintDim.opacity(0.4))
                            .frame(width: 10, height: 10)
                        Text(link.connected ? (link.watchName ?? "Connected") : link.status)
                            .foregroundStyle(Color.mintLight)
                        Spacer()
                        if let b = link.battery {
                            Text("\(b)%\(link.charging ? " ⚡︎" : "")").foregroundStyle(Color.mintDim)
                        }
                    }
                    if let d = link.lastSync {
                        Text("Last sync \(d.formatted(date: .omitted, time: .shortened))")
                            .font(.footnote).foregroundStyle(Color.mintDim)
                    }
                    HStack(spacing: 10) {
                        Button("Sync now") { link.syncNow() }.buttonStyle(MintButton(primary: true))
                        Button("Find watch") { link.findWatch() }.buttonStyle(MintButton(primary: false))
                    }
                    .disabled(!link.connected)
                    .opacity(link.connected ? 1 : 0.4)
                }

                card {
                    if let w = link.weather {
                        Text(w.city).foregroundStyle(Color.mintDim)
                        Text("\(w.temp)°").font(.system(size: 54, weight: .light)).foregroundStyle(Color.mintLight)
                        Text("H \(w.high)°  L \(w.low)°").foregroundStyle(Color.mintDim)
                    } else {
                        Text("Weather appears here after the first sync.").foregroundStyle(Color.mintDim)
                    }
                    if let e = link.lastError { Text(e).font(.footnote).foregroundStyle(.orange) }
                    Toggle("Fahrenheit", isOn: $unitF)
                        .tint(Color.mint0).foregroundStyle(Color.mintLight)
                        .onChange(of: unitF) { _, v in
                            link.weatherService.useFahrenheit = v
                            link.syncNow()
                        }
                }

                Button("Forget this watch") { link.forget() }
                    .foregroundStyle(Color.mintDim).frame(maxWidth: .infinity).padding(.top, 8)
                Text("Weather data by Open-Meteo.com").font(.caption).foregroundStyle(Color.mintDim)
                    .frame(maxWidth: .infinity)
            }
            .padding(.horizontal, 20)
        }
        .background(Color.black.ignoresSafeArea())
    }

    @ViewBuilder
    private func card<Content: View>(@ViewBuilder _ content: () -> Content) -> some View {
        VStack(alignment: .leading, spacing: 10, content: content)
            .padding(18)
            .frame(maxWidth: .infinity, alignment: .leading)
            .background(Color.mintSurface, in: RoundedRectangle(cornerRadius: 22))
    }
}

struct MintButton: ButtonStyle {
    let primary: Bool
    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.headline)
            .frame(maxWidth: .infinity)
            .padding(.vertical, 14)
            .foregroundStyle(primary ? Color.black : Color.mint0)
            .background(primary ? Color.mint0 : Color.clear, in: Capsule())
            .overlay(Capsule().stroke(Color.mint0.opacity(primary ? 0 : 0.35), lineWidth: 2))
            .opacity(configuration.isPressed ? 0.7 : 1)
    }
}
