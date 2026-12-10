import SwiftUI

@main
struct MintCompanionApp: App {
    @StateObject private var link = WatchLink()

    var body: some Scene {
        WindowGroup {
            ContentView()
                .environmentObject(link)
                .preferredColorScheme(.dark)
        }
    }
}
