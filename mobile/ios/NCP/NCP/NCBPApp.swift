import SwiftUI

@main
struct NCBPApp: App {
    @StateObject private var client = NcbpClient()

    var body: some Scene {
        WindowGroup {
            ContentView()
                .environmentObject(client)
                .preferredColorScheme(.dark)
        }
    }
}
