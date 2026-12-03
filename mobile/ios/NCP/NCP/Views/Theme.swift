import SwiftUI

extension Color {
    init(hex: String) {
        let hex = hex.trimmingCharacters(in: CharacterSet(charactersIn: "#"))
        var int: UInt64 = 0
        Scanner(string: hex).scanHexInt64(&int)
        let r = Double((int >> 16) & 0xFF) / 255
        let g = Double((int >> 8) & 0xFF) / 255
        let b = Double(int & 0xFF) / 255
        self.init(red: r, green: g, blue: b)
    }
}

struct NcbpTheme {
    static let bgDeep       = Color(hex: "#0c111b")
    static let bgCard       = Color(hex: "#141b2d")
    static let bgInput      = Color(hex: "#0c111b")
    static let border       = Color(hex: "#1e2a42")
    static let borderFocus  = Color(hex: "#8b5cf6")

    static let textPrimary  = Color(hex: "#f1f5f9")
    static let textSecondary = Color(hex: "#94a3b8")
    static let textMuted    = Color(hex: "#64748b")
    static let textDim      = Color(hex: "#475569")

    static let accent       = Color(hex: "#8b5cf6")
    static let accentLight  = Color(hex: "#a78bfa")
    static let accentDark   = Color(hex: "#7c3aed")
    static let cyan         = Color(hex: "#22d3ee")
    static let green        = Color(hex: "#34d399")
    static let red          = Color(hex: "#f87171")
    static let redDark      = Color(hex: "#ef4444")

    static let logGreen     = Color(hex: "#34d399")
    static let histPurple   = Color(hex: "#c4b5fd")

    static let gradientPrimary = LinearGradient(
        colors: [Color(hex: "#8b5cf6"), Color(hex: "#7c3aed")],
        startPoint: .top, endPoint: .bottom
    )
    static let gradientDanger = LinearGradient(
        colors: [Color(hex: "#ef4444"), Color(hex: "#dc2626")],
        startPoint: .top, endPoint: .bottom
    )
}

struct CardModifier: ViewModifier {
    var tight: Bool = false

    func body(content: Content) -> some View {
        content
            .padding(tight ? 0 : 20)
            .background(NcbpTheme.bgCard)
            .cornerRadius(16)
            .overlay(
                RoundedRectangle(cornerRadius: 16)
                    .stroke(NcbpTheme.border, lineWidth: 1)
            )
    }
}

extension View {
    func ncbpCard(tight: Bool = false) -> some View {
        modifier(CardModifier(tight: tight))
    }
}

struct PrimaryButtonStyle: ButtonStyle {
    var disabled: Bool = false

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.system(size: 13, weight: .bold))
            .foregroundColor(disabled ? NcbpTheme.textDim : .white)
            .padding(.horizontal, 24)
            .padding(.vertical, 12)
            .background(
                disabled
                    ? AnyView(NcbpTheme.border)
                    : AnyView(configuration.isPressed
                        ? LinearGradient(colors: [NcbpTheme.accentLight, NcbpTheme.accent],
                                         startPoint: .top, endPoint: .bottom)
                        : NcbpTheme.gradientPrimary)
            )
            .cornerRadius(10)
    }
}

struct DangerButtonStyle: ButtonStyle {
    var disabled: Bool = false

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .font(.system(size: 13, weight: .bold))
            .foregroundColor(disabled ? NcbpTheme.textDim : .white)
            .padding(.horizontal, 24)
            .padding(.vertical, 12)
            .background(
                disabled
                    ? AnyView(NcbpTheme.border)
                    : AnyView(configuration.isPressed
                        ? LinearGradient(colors: [NcbpTheme.red, NcbpTheme.redDark],
                                         startPoint: .top, endPoint: .bottom)
                        : NcbpTheme.gradientDanger)
            )
            .cornerRadius(10)
    }
}

struct SectionTitle: View {
    let text: String

    var body: some View {
        Text(text)
            .font(.system(size: 11, weight: .bold))
            .foregroundColor(NcbpTheme.textMuted)
            .tracking(1.2)
    }
}

struct FieldLabel: View {
    let text: String

    var body: some View {
        Text(text)
            .font(.system(size: 12, weight: .semibold))
            .foregroundColor(NcbpTheme.textMuted)
    }
}

struct NcbpTextField: View {
    let placeholder: String
    @Binding var text: String
    var isSecure: Bool = false

    var body: some View {
        Group {
            if isSecure {
                SecureField(placeholder, text: $text)
            } else {
                TextField(placeholder, text: $text)
            }
        }
        .font(.system(size: 13, design: .monospaced))
        .foregroundColor(NcbpTheme.textPrimary)
        .padding(12)
        .background(NcbpTheme.bgInput)
        .cornerRadius(10)
        .overlay(
            RoundedRectangle(cornerRadius: 10)
                .stroke(NcbpTheme.border, lineWidth: 1)
        )
        .accentColor(NcbpTheme.accent)
    }
}
