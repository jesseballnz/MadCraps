// Draws the blackjack print: the felt layout and one atlas of card faces, card back and chip faces.
//   swift blackjack_art.swift <outdir>
// Felt units are centimetres on a 230 x 100 half-oval: u = 115 - x, v = 40 - y (see Blackjack.cpp).
import Foundation
import CoreGraphics
import CoreText
import ImageIO
import UniformTypeIdentifiers

let out = URL(fileURLWithPath: CommandLine.arguments.count > 1 ? CommandLine.arguments[1] : ".")
let space = CGColorSpace(name: CGColorSpace.sRGB)!
func rgb(_ h: Int, _ a: CGFloat = 1) -> CGColor {
    CGColor(colorSpace: space, components: [CGFloat((h >> 16) & 255) / 255, CGFloat((h >> 8) & 255) / 255, CGFloat(h & 255) / 255, a])!
}
func canvas(_ w: Int, _ h: Int) -> CGContext {
    let c = CGContext(data: nil, width: w, height: h, bitsPerComponent: 8, bytesPerRow: 0, space: space,
                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
    c.translateBy(x: 0, y: CGFloat(h)); c.scaleBy(x: 1, y: -1)
    c.setAllowsAntialiasing(true); c.interpolationQuality = .high
    return c
}
func save(_ c: CGContext, _ name: String) {
    let url = out.appendingPathComponent(name)
    let d = CGImageDestinationCreateWithURL(url as CFURL, UTType.png.identifier as CFString, 1, nil)!
    CGImageDestinationAddImage(d, c.makeImage()!, nil)
    precondition(CGImageDestinationFinalize(d))
    print("wrote", url.path)
}
func line(_ s: String, _ font: String, _ size: CGFloat, _ color: CGColor, _ kern: CGFloat = 0) -> (CTLine, CGFloat) {
    let f = CTFontCreateWithName(font as CFString, size, nil)
    let a: [NSAttributedString.Key: Any] = [
        NSAttributedString.Key(kCTFontAttributeName as String): f,
        NSAttributedString.Key(kCTForegroundColorAttributeName as String): color,
        NSAttributedString.Key(kCTKernAttributeName as String): kern]
    let l = CTLineCreateWithAttributedString(NSAttributedString(string: s, attributes: a))
    return (l, CGFloat(CTLineGetTypographicBounds(l, nil, nil, nil)) - kern)
}
// Centred on (x, y), y being the optical middle of capitals.
func text(_ c: CGContext, _ s: String, _ x: CGFloat, _ y: CGFloat, _ size: CGFloat, _ color: CGColor,
          _ font: String = "Georgia-Bold", _ kern: CGFloat = 0, _ turn: CGFloat = 0) {
    let (l, w) = line(s, font, size, color, kern)
    c.saveGState(); c.translateBy(x: x, y: y); c.rotate(by: turn)
    c.textMatrix = CGAffineTransform(scaleX: 1, y: -1)
    c.textPosition = CGPoint(x: -w / 2, y: size * 0.35)
    CTLineDraw(l, c); c.restoreGState()
}
// Lettering on a smile-shaped arc whose lowest point is (cx, low).
func arc(_ c: CGContext, _ s: String, _ cx: CGFloat, _ low: CGFloat, _ radius: CGFloat, _ size: CGFloat,
         _ color: CGColor, _ kern: CGFloat = 0.25, _ font: String = "Georgia-Bold") {
    let widths = s.map { line(String($0), font, size, color).1 + kern }
    let total = widths.reduce(0, +)
    var run: CGFloat = -total / 2
    for (i, ch) in s.enumerated() {
        let a = (run + widths[i] / 2) / radius
        text(c, String(ch), cx + radius * sin(a), low - radius + radius * cos(a), size, color, font, 0, -a)
        run += widths[i]
    }
}
func ellipse(_ c: CGContext, _ x: CGFloat, _ y: CGFloat, _ rx: CGFloat, _ ry: CGFloat) -> CGRect {
    CGRect(x: x - rx, y: y - ry, width: rx * 2, height: ry * 2)
}
struct Rng { var s: UInt64
    mutating func next() -> CGFloat { s &+= 0x9E3779B97F4A7C15; var z = s; z = (z ^ (z >> 30)) &* 0xBF58476D1CE4E5B9
        z = (z ^ (z >> 27)) &* 0x94D049BB133111EB; return CGFloat((z ^ (z >> 31)) % 100000) / 100000 } }
var rng = Rng(s: 21)

// ---------------------------------------------------------------- felt
func felt() {
    let W = 2048, H = 1024
    let c = canvas(W, H)
    c.scaleBy(x: CGFloat(W) / 230, y: CGFloat(H) / 100)
    let cream = rgb(0xF5E7C0), gold = rgb(0xE2B65C), red = rgb(0x8E1423)
    c.setFillColor(rgb(0x0B5B45)); c.fill(CGRect(x: 0, y: 0, width: 230, height: 100))
    // Pooled lamp light toward the middle of the layout.
    let g = CGGradient(colorsSpace: space, colors: [rgb(0x2A8A6A, 0.55), rgb(0x0B5B45, 0), rgb(0x03281F, 0.7)] as CFArray, locations: [0, 0.55, 1])!
    c.drawRadialGradient(g, startCenter: CGPoint(x: 115, y: 45), startRadius: 0, endCenter: CGPoint(x: 115, y: 30), endRadius: 122, options: [.drawsAfterEndLocation])
    // Woven nap.
    for _ in 0..<42000 {
        let x = rng.next() * 230, y = rng.next() * 100
        c.setFillColor(rng.next() > 0.5 ? rgb(0xFFFFFF, 0.035) : rgb(0x000000, 0.06))
        c.fill(CGRect(x: x, y: y, width: 0.22, height: 0.5))
    }
    func halfOval(_ inset: CGFloat) {
        let p = CGMutablePath()
        for i in 0...180 {
            let t = CGFloat(i) / 180 * .pi
            let q = CGPoint(x: 115 - (115 - inset) * cos(t), y: (100 - inset) * sin(t))
            if i == 0 { p.move(to: q) } else { p.addLine(to: q) }
        }
        c.addPath(p); c.strokePath()
    }
    c.setStrokeColor(gold); c.setLineWidth(0.6); halfOval(10)
    c.setStrokeColor(cream); c.setLineWidth(0.22); halfOval(11.4)
    // Payout banner.
    arc(c, "BLACKJACK PAYS 3 TO 2", 115, 45.5, 150, 5.6, cream, 0.55)
    arc(c, "Dealer must stand on all 17s and draw to 16", 115, 50.6, 150, 2.7, gold, 0.12, "Georgia-Italic")
    // Insurance band between two ruled arcs.
    func ruled(_ low: CGFloat, _ half: CGFloat, _ color: CGColor, _ width: CGFloat) {
        let r: CGFloat = 150, a = half / r
        let p = CGMutablePath()
        for i in 0...80 {
            let t = -a + 2 * a * CGFloat(i) / 80
            let q = CGPoint(x: 115 + r * sin(t), y: low - r + r * cos(t))
            if i == 0 { p.move(to: q) } else { p.addLine(to: q) }
        }
        c.setStrokeColor(color); c.setLineWidth(width); c.addPath(p); c.strokePath()
    }
    ruled(58, 52, red, 7.4)
    ruled(54.3, 52, cream, 0.35); ruled(61.7, 52, cream, 0.35)
    arc(c, "INSURANCE  PAYS  2  TO  1", 115, 58.1, 150, 3.7, cream, 0.5)
    // Dealer card boxes.
    c.setStrokeColor(rgb(0xF5E7C0, 0.45)); c.setLineWidth(0.25)
    let box = CGPath(roundedRect: CGRect(x: 115 - 14, y: 18.5, width: 28, height: 15), cornerWidth: 1.6, cornerHeight: 1.6, transform: nil)
    c.addPath(box); c.strokePath()
    text(c, "DEALER", 115, 36, 2.2, rgb(0xF5E7C0, 0.6), "Georgia-Bold", 0.7)
    // Betting circles: first base on the right of the player's view, then us, then third base.
    for (i, p) in [CGPoint(x: 115 + 60, y: 62), CGPoint(x: 115, y: 79.5), CGPoint(x: 115 - 60, y: 62)].enumerated() {
        let mine = i == 1
        c.setFillColor(rgb(0x000000, 0.14)); c.fillEllipse(in: ellipse(c, p.x, p.y, 6.6, 6.6))
        c.setStrokeColor(gold); c.setLineWidth(mine ? 0.65 : 0.4); c.strokeEllipse(in: ellipse(c, p.x, p.y, 6.6, 6.6))
        c.setStrokeColor(cream); c.setLineWidth(0.18); c.strokeEllipse(in: ellipse(c, p.x, p.y, 5.6, 5.6))
        for k in 0..<24 {
            let a = CGFloat(k) / 24 * 2 * .pi
            c.setFillColor(gold); c.fillEllipse(in: ellipse(c, p.x + 7.6 * cos(a), p.y + 7.6 * sin(a), 0.28, 0.28))
        }
        if mine { text(c, "BET", p.x, p.y, 2.5, rgb(0xF5E7C0, 0.55), "Georgia-Bold", 0.4) }
    }
    // House crest either side of the dealer.
    for s: CGFloat in [-1, 1] {
        let x = 115 + s * 40
        c.saveGState(); c.translateBy(x: x, y: 24); c.rotate(by: .pi / 4)
        c.setStrokeColor(gold); c.setLineWidth(0.4); c.stroke(CGRect(x: -4.6, y: -4.6, width: 9.2, height: 9.2))
        c.setStrokeColor(rgb(0xE2B65C, 0.6)); c.setLineWidth(0.2); c.stroke(CGRect(x: -3.6, y: -3.6, width: 7.2, height: 7.2))
        c.restoreGState()
        text(c, "21", x, 24, 4.2, gold)
    }
    arc(c, "THE  MAD  ROOM", 115, 68.2, 110, 3.0, rgb(0xE2B65C, 0.75), 0.9)
    text(c, "$5 MIN  \u{2022}  $500 MAX", 115, 94.2, 1.9, cream, "Georgia-Bold", 0.3)
    save(c, "BlackjackFelt.png")
}

// ---------------------------------------------------------------- cards and chips
func suitPath(_ s: Int, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat) -> CGPath {
    // 0 spade, 1 heart, 2 diamond, 3 club; fits a 2r box.
    let p = CGMutablePath()
    func P(_ a: CGFloat, _ b: CGFloat) -> CGPoint { CGPoint(x: x + a * r, y: y + b * r) }
    switch s {
    case 1:
        p.move(to: P(0, 1))
        p.addCurve(to: P(-1, -0.33), control1: P(-0.22, 0.62), control2: P(-1, 0.22))
        p.addCurve(to: P(0, -0.54), control1: P(-1, -1.1), control2: P(-0.14, -1.12))
        p.addCurve(to: P(1, -0.33), control1: P(0.14, -1.12), control2: P(1, -1.1))
        p.addCurve(to: P(0, 1), control1: P(1, 0.22), control2: P(0.22, 0.62))
    case 2:
        p.move(to: P(0, -1.08))
        p.addQuadCurve(to: P(0.8, 0), control: P(0.32, -0.45))
        p.addQuadCurve(to: P(0, 1.08), control: P(0.32, 0.45))
        p.addQuadCurve(to: P(-0.8, 0), control: P(-0.32, 0.45))
        p.addQuadCurve(to: P(0, -1.08), control: P(-0.32, -0.45))
    case 0:
        p.move(to: P(0, -1.05))
        p.addCurve(to: P(1, 0.27), control1: P(0.22, -0.66), control2: P(1, -0.28))
        p.addCurve(to: P(0.1, 0.45), control1: P(1, 0.93), control2: P(0.3, 0.92))
        p.addQuadCurve(to: P(0.38, 1.02), control: P(0.14, 0.9))
        p.addLine(to: P(-0.38, 1.02))
        p.addQuadCurve(to: P(-0.1, 0.45), control: P(-0.14, 0.9))
        p.addCurve(to: P(-1, 0.27), control1: P(-0.3, 0.92), control2: P(-1, 0.93))
        p.addCurve(to: P(0, -1.05), control1: P(-1, -0.28), control2: P(-0.22, -0.66))
    default:
        for (a, b) in [(CGFloat(0), CGFloat(-0.5)), (-0.54, 0.24), (0.54, 0.24)] {
            p.addEllipse(in: CGRect(x: x + (a - 0.49) * r, y: y + (b - 0.49) * r, width: 0.98 * r, height: 0.98 * r))
        }
        p.move(to: P(-0.14, 0))
        p.addLine(to: P(0.14, 0))
        p.addQuadCurve(to: P(0.4, 1.02), control: P(0.1, 0.85))
        p.addLine(to: P(-0.4, 1.02))
        p.addQuadCurve(to: P(-0.14, 0), control: P(-0.1, 0.85))
    }
    p.closeSubpath()
    return p
}
func pip(_ c: CGContext, _ s: Int, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ color: CGColor, _ flipped: Bool = false) {
    c.saveGState(); c.translateBy(x: x, y: y); if flipped { c.rotate(by: .pi) }
    c.setFillColor(color); c.addPath(suitPath(s, 0, 0, r)); c.fillPath(); c.restoreGState()
}
let CW: CGFloat = 400, CH: CGFloat = 560
// Atlas suit order matches Cards::Card::Suit (1 and 2 are the red suits).
func court(_ c: CGContext, _ rank: Int, _ suit: Int, _ ink: CGColor) {
    let red = rgb(0xB3162B), blue = rgb(0x17346E), gold = rgb(0xE8B33D), skin = rgb(0xF0CBA4), dark = rgb(0x151018)
    let frame = CGRect(x: 78, y: 52, width: 244, height: 456)
    c.setFillColor(rgb(0xF6E3AE)); c.fill(frame)
    for half in 0..<2 {
        c.saveGState()
        if half == 1 { c.translateBy(x: CW, y: CH); c.rotate(by: .pi) }
        c.clip(to: CGRect(x: frame.minX, y: frame.minY, width: frame.width, height: frame.height / 2))
        let robe = rank == 12 ? red : rank == 13 ? blue : rgb(0x1E6B48)
        func poly(_ pts: [(CGFloat, CGFloat)], _ col: CGColor) {
            c.beginPath(); c.move(to: CGPoint(x: pts[0].0, y: pts[0].1))
            for q in pts.dropFirst() { c.addLine(to: CGPoint(x: q.0, y: q.1)) }
            c.closePath(); c.setFillColor(col); c.fillPath()
            c.beginPath(); c.move(to: CGPoint(x: pts[0].0, y: pts[0].1))
            for q in pts.dropFirst() { c.addLine(to: CGPoint(x: q.0, y: q.1)) }
            c.closePath(); c.setStrokeColor(dark); c.setLineWidth(3); c.strokePath()
        }
        // Shoulders, sash and collar.
        poly([(80, 282), (96, 214), (150, 184), (250, 184), (304, 214), (320, 282)], robe)
        poly([(96, 282), (170, 190), (196, 190), (130, 282)], gold)
        poly([(304, 282), (230, 190), (204, 190), (270, 282)], rank == 12 ? blue : red)
        poly([(160, 186), (200, 236), (240, 186), (222, 176), (178, 176)], rgb(0xFFFFFF))
        for y in stride(from: CGFloat(244), to: 282, by: 18) { c.setFillColor(gold); c.fillEllipse(in: ellipse(c, 200, y, 6, 6)) }
        // Hair, face and features.
        let hair = rank == 12 ? rgb(0x6B2F14) : rank == 13 ? rgb(0x8C8378) : rgb(0xC08A2E)
        c.setFillColor(hair); c.fillEllipse(in: ellipse(c, 200, 146, 50, rank == 12 ? 52 : 44))
        c.setFillColor(skin); c.fillEllipse(in: ellipse(c, 200, 146, 32, 40))
        c.setFillColor(dark); c.fillEllipse(in: ellipse(c, 188, 139, 4, 3)); c.fillEllipse(in: ellipse(c, 212, 139, 4, 3))
        c.setStrokeColor(dark); c.setLineWidth(2.5)
        c.move(to: CGPoint(x: 201, y: 140)); c.addLine(to: CGPoint(x: 196, y: 158)); c.addLine(to: CGPoint(x: 204, y: 159)); c.strokePath()
        c.setFillColor(red); c.fillEllipse(in: ellipse(c, 200, 170, 9, 3.5))
        if rank == 13 { poly([(172, 160), (188, 196), (200, 208), (212, 196), (228, 160), (214, 176), (200, 171), (186, 176)], hair) }
        // Headdress.
        if rank == 13 { poly([(158, 118), (152, 66), (176, 92), (200, 58), (224, 92), (248, 66), (242, 118)], gold) }
        else if rank == 12 { poly([(166, 114), (160, 80), (182, 94), (200, 70), (218, 94), (240, 80), (234, 114)], gold) }
        else {
            poly([(156, 122), (164, 84), (206, 68), (248, 92), (244, 122)], red)
            poly([(228, 86), (272, 56), (252, 100)], rgb(0xFFFFFF))
        }
        c.setFillColor(red); for x in [CGFloat(178), 200, 222] { c.fillEllipse(in: ellipse(c, x, 108, 5, 5)) }
        // What they hold.
        if rank == 13 {
            poly([(280, 66), (292, 66), (292, 250), (280, 250)], rgb(0xD9DDE3)); poly([(264, 214), (308, 214), (308, 226), (264, 226)], gold)
        } else if rank == 12 {
            c.setStrokeColor(rgb(0x2E6B2A)); c.setLineWidth(5); c.move(to: CGPoint(x: 118, y: 250)); c.addLine(to: CGPoint(x: 112, y: 134)); c.strokePath()
            for k in 0..<6 { let a = CGFloat(k) / 6 * 2 * .pi; c.setFillColor(red); c.fillEllipse(in: ellipse(c, 112 + 11 * cos(a), 126 + 11 * sin(a), 10, 10)) }
            c.setFillColor(gold); c.fillEllipse(in: ellipse(c, 112, 126, 8, 8))
        } else {
            poly([(112, 80), (120, 80), (122, 252), (114, 252)], rgb(0x6B4518)); poly([(116, 62), (136, 100), (116, 122), (96, 100)], rgb(0xD9DDE3))
        }
        pip(c, suit, suit == 1 || suit == 2 ? 112 : 110, 74, 17, ink)
        c.restoreGState()
    }
    c.setStrokeColor(dark); c.setLineWidth(3); c.stroke(frame)
    c.setStrokeColor(gold); c.setLineWidth(5); c.stroke(frame.insetBy(dx: 6, dy: 6))
    c.setStrokeColor(ink); c.setLineWidth(2); c.move(to: CGPoint(x: 78, y: 280)); c.addLine(to: CGPoint(x: 322, y: 280)); c.strokePath()
}
func face(_ c: CGContext, _ rank: Int, _ suit: Int) {
    let ink = suit == 1 || suit == 2 ? rgb(0xC0102A) : rgb(0x0E1018)
    c.setFillColor(rgb(0xF7F3E8)); c.addPath(CGPath(roundedRect: CGRect(x: 4, y: 4, width: CW - 8, height: CH - 8), cornerWidth: 26, cornerHeight: 26, transform: nil)); c.fillPath()
    c.setStrokeColor(rgb(0x8C8678)); c.setLineWidth(3); c.addPath(CGPath(roundedRect: CGRect(x: 5, y: 5, width: CW - 10, height: CH - 10), cornerWidth: 25, cornerHeight: 25, transform: nil)); c.strokePath()
    let name = rank == 14 ? "A" : rank == 13 ? "K" : rank == 12 ? "Q" : rank == 11 ? "J" : String(rank)
    for half in 0..<2 {
        c.saveGState()
        if half == 1 { c.translateBy(x: CW, y: CH); c.rotate(by: .pi) }
        // Oversized casino index so the total can be read from the chair.
        text(c, name, 46, 62, rank == 10 ? 62 : 80, ink, "Georgia-Bold", rank == 10 ? -8 : 0)
        pip(c, suit, 46, 134, 27, ink)
        c.restoreGState()
    }
    if rank >= 11 && rank <= 13 { court(c, rank, suit, ink); return }
    if rank == 14 {
        if suit == 0 {
            c.setStrokeColor(rgb(0xB98E35)); c.setLineWidth(4); c.strokeEllipse(in: ellipse(c, 200, 280, 128, 128)); c.strokeEllipse(in: ellipse(c, 200, 280, 114, 114))
            pip(c, suit, 200, 270, 86, ink); text(c, "MAD CRAPS", 200, 436, 26, ink, "Georgia-Bold", 3)
        } else { pip(c, suit, 200, 280, 88, ink) }
        return
    }
    let L: CGFloat = 132, M: CGFloat = 200, R: CGFloat = 268, T: CGFloat = 112, B: CGFloat = 448, mid: CGFloat = 280
    let q = (B - T) / 3
    var spots: [(CGFloat, CGFloat)] = []
    switch rank {
    case 2: spots = [(M, T), (M, B)]
    case 3: spots = [(M, T), (M, mid), (M, B)]
    case 4: spots = [(L, T), (R, T), (L, B), (R, B)]
    case 5: spots = [(L, T), (R, T), (M, mid), (L, B), (R, B)]
    case 6: spots = [(L, T), (R, T), (L, mid), (R, mid), (L, B), (R, B)]
    case 7: spots = [(L, T), (R, T), (L, mid), (R, mid), (L, B), (R, B), (M, (T + mid) / 2)]
    case 8: spots = [(L, T), (R, T), (L, mid), (R, mid), (L, B), (R, B), (M, (T + mid) / 2), (M, (B + mid) / 2)]
    case 9: spots = [(L, T), (R, T), (L, T + q), (R, T + q), (L, T + 2 * q), (R, T + 2 * q), (L, B), (R, B), (M, mid)]
    default: spots = [(L, T), (R, T), (L, T + q), (R, T + q), (L, T + 2 * q), (R, T + 2 * q), (L, B), (R, B), (M, T + q / 2), (M, B - q / 2)]
    }
    for (x, y) in spots { pip(c, suit, x, y, rank > 8 ? 29 : rank > 6 ? 33 : 39, ink, y > mid + 1) }
}
func back(_ c: CGContext) {
    let wine = rgb(0x6A0F22), gold = rgb(0xD9AE52)
    c.setFillColor(rgb(0xF7F3E8)); c.addPath(CGPath(roundedRect: CGRect(x: 4, y: 4, width: CW - 8, height: CH - 8), cornerWidth: 26, cornerHeight: 26, transform: nil)); c.fillPath()
    let inner = CGRect(x: 26, y: 26, width: CW - 52, height: CH - 52)
    c.setFillColor(wine); c.fill(inner)
    c.saveGState(); c.clip(to: inner)
    c.setStrokeColor(rgb(0xD9AE52, 0.55)); c.setLineWidth(2.5)
    for k in stride(from: CGFloat(-600), through: 900, by: 34) {
        c.move(to: CGPoint(x: k, y: 0)); c.addLine(to: CGPoint(x: k + 560, y: 560)); c.strokePath()
        c.move(to: CGPoint(x: k, y: 560)); c.addLine(to: CGPoint(x: k + 560, y: 0)); c.strokePath()
    }
    c.restoreGState()
    c.setStrokeColor(gold); c.setLineWidth(8); c.stroke(inner.insetBy(dx: 8, dy: 8))
    c.setFillColor(wine); c.fillEllipse(in: ellipse(c, 200, 280, 96, 96))
    c.setStrokeColor(gold); c.setLineWidth(7); c.strokeEllipse(in: ellipse(c, 200, 280, 96, 96))
    c.setLineWidth(3); c.strokeEllipse(in: ellipse(c, 200, 280, 80, 80))
    text(c, "M", 200, 280, 104, gold)
}
// Chip face: coloured body, six inlaid edge spots, moulded ring and a printed value.
func chip(_ c: CGContext, _ value: String, _ body: Int, _ spot: Int) {
    let m: CGFloat = 256
    c.setFillColor(rgb(body)); c.fillEllipse(in: ellipse(c, m, m, 252, 252))
    for k in 0..<6 {
        let a = CGFloat(k) / 6 * 2 * .pi
        c.setFillColor(rgb(spot)); c.beginPath()
        c.addArc(center: CGPoint(x: m, y: m), radius: 252, startAngle: a - 0.17, endAngle: a + 0.17, clockwise: false)
        c.addArc(center: CGPoint(x: m, y: m), radius: 186, startAngle: a + 0.17, endAngle: a - 0.17, clockwise: true)
        c.closePath(); c.fillPath()
    }
    c.setStrokeColor(rgb(0xF4ECD4)); c.setLineWidth(5); c.setLineDash(phase: 0, lengths: [16, 13]); c.strokeEllipse(in: ellipse(c, m, m, 172, 172)); c.setLineDash(phase: 0, lengths: [])
    c.setFillColor(rgb(0xF4ECD4)); c.fillEllipse(in: ellipse(c, m, m, 146, 146))
    c.setStrokeColor(rgb(0xC49A3C)); c.setLineWidth(10); c.strokeEllipse(in: ellipse(c, m, m, 136, 136))
    text(c, value, m, m - 8, value.count > 3 ? 92 : 112, rgb(body == 0xE9E4D6 ? 0x222222 : body), "Georgia-Bold", -3)
    text(c, "MAD CRAPS", m, m + 72, 22, rgb(0x3A2A18), "Georgia-Bold", 3)
}
func atlas() {
    let c = canvas(4096, 4096)
    for suit in 0..<4 {
        for rank in 2...14 {
            let i = suit * 13 + rank - 2
            c.saveGState(); c.translateBy(x: CGFloat(i % 10) * CW, y: CGFloat(i / 10) * CH); face(c, rank, suit); c.restoreGState()
        }
    }
    c.saveGState(); c.translateBy(x: CGFloat(52 % 10) * CW, y: CGFloat(52 / 10) * CH); back(c); c.restoreGState()
    let chips: [(String, Int, Int)] = [("50\u{00A2}", 0xC0567E, 0xF4ECD4), ("$1", 0xE9E4D6, 0x2F5FA8), ("$5", 0xB81727, 0xF4ECD4), ("$10", 0x17408C, 0xF4ECD4),
                                        ("$25", 0x136B3A, 0xF4ECD4), ("$100", 0x17131A, 0xF4ECD4), ("$500", 0x552281, 0xF0C75A)]
    for (i, k) in chips.enumerated() {
        c.saveGState(); c.translateBy(x: CGFloat(i) * 512, y: 3500); chip(c, k.0, k.1, k.2); c.restoreGState()
    }
    save(c, "BlackjackAtlas.png")
}
felt()
atlas()
