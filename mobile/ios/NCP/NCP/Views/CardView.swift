import SwiftUI

struct CardView<Content: View>: View {
    var tight: Bool = false
    @ViewBuilder let content: () -> Content

    var body: some View {
        VStack(spacing: 0) {
            content()
        }
        .ncbpCard(tight: tight)
    }
}

struct StatCard: View {
    let label: String
    let value: String
    var valueColor: Color = NcbpTheme.textPrimary

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            Text(label)
                .font(.system(size: 11, weight: .semibold))
                .foregroundColor(NcbpTheme.textDim)
                .tracking(0.5)

            Text(value)
                .font(.system(size: 24, weight: .heavy))
                .foregroundColor(valueColor)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .ncbpCard()
    }
}
