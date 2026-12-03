import SwiftUI

struct StatusBadge: View {
    let connected: Bool

    var body: some View {
        HStack(spacing: 6) {
            Circle()
                .fill(connected ? NcbpTheme.green : NcbpTheme.red)
                .frame(width: 8, height: 8)

            Text(connected ? "CONNECTED" : "DISCONNECTED")
                .font(.system(size: 11, weight: .bold))
                .foregroundColor(connected ? NcbpTheme.green : NcbpTheme.red)
                .tracking(0.5)
        }
        .padding(.horizontal, 12)
        .padding(.vertical, 6)
        .background(
            (connected ? NcbpTheme.green : NcbpTheme.red).opacity(0.1)
        )
        .cornerRadius(20)
        .overlay(
            RoundedRectangle(cornerRadius: 20)
                .stroke((connected ? NcbpTheme.green : NcbpTheme.red).opacity(0.3), lineWidth: 1)
        )
    }
}
